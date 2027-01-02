/*
 * Replay Tests
 *
 * The script parser, and what the scene reports for scripted input on the
 * headless port. The same scripts run on every port by scripts/check-parity.py.
 */

#include "common.h"
#include "replay.h"

#define LOG_SIZE 16384

/* Run @text on the headless port in @format. Fills @log with the action log;
 * returns the result of replay_run().
 */
static bool run_text(const char *text,
                     iui_pixel_format_t format,
                     replay_result *res,
                     char *log)
{
    replay_script script;
    char err[128];
    if (!replay_script_parse(text, &script, err, sizeof(err))) {
        printf("  [FAIL] %s: %s\n", __func__, err);
        g_tests_failed++;
        return false;
    }
    FILE *f = tmpfile();
    *res = (replay_result) {.log = f};
    if (!f) {
        replay_script_free(&script);
        log[0] = '\0';
        return false;
    }
    const char *reason = "";
    bool ok =
        replay_run(replay_adapter_headless(format), &script, res, &reason);
    replay_script_free(&script);
    rewind(f);
    size_t n = fread(log, 1, LOG_SIZE - 1, f);
    log[n] = '\0';
    fclose(f);
    return ok;
}

/* Number of log lines that contain @what */
static int lines_with(const char *log, const char *what)
{
    int n = 0;
    for (const char *line = log; *line;) {
        const char *eol = strchr(line, '\n');
        size_t len = eol ? (size_t) (eol - line) : strlen(line);
        for (size_t i = 0; i + strlen(what) <= len; i++)
            if (!strncmp(line + i, what, strlen(what))) {
                n++;
                break;
            }
        line += len + (eol ? 1 : 0);
    }
    return n;
}

static bool parse_fails(const char *text, const char *message_part)
{
    replay_script script;
    char err[128] = "";
    if (replay_script_parse(text, &script, err, sizeof(err))) {
        replay_script_free(&script);
        return false;
    }
    return strstr(err, message_part) != NULL;
}

static void test_replay_parse(void)
{
    TEST(replay_parse);
    replay_script s;
    char err[128];
    ASSERT_TRUE(replay_script_parse(
        "# comment\n\nmove 3 -4   # trailing comment\npress\npress right\n"
        "release middle\nkey tab shift ctrl\nchar U+00E9\nchar 65\n"
        "text a b  with  blanks\nwheel 1 -2\nstep\nstep 33\r\n",
        &s, err, sizeof(err)));
    ASSERT_EQ((int) s.count, 11);
    ASSERT_EQ(s.events[0].type, REPLAY_MOVE);
    ASSERT_EQ((int) s.events[0].x, 3);
    ASSERT_EQ((int) s.events[0].y, -4);
    ASSERT_EQ(s.events[0].line, 3u);
    ASSERT_EQ(s.events[1].buttons, IUI_MOUSE_LEFT);
    ASSERT_EQ(s.events[2].buttons, IUI_MOUSE_RIGHT);
    ASSERT_EQ(s.events[3].type, REPLAY_RELEASE);
    ASSERT_EQ(s.events[3].buttons, IUI_MOUSE_MIDDLE);
    ASSERT_EQ(s.events[4].key, IUI_KEY_TAB);
    ASSERT_EQ(s.events[4].modifiers, IUI_MOD_SHIFT | IUI_MOD_CTRL);
    ASSERT_EQ(s.events[5].codepoint, 0xE9u);
    ASSERT_EQ(s.events[6].codepoint, 65u);
    ASSERT_STR_EQ(s.events[7].text, "a b  with  blanks");
    ASSERT_EQ((int) s.events[8].y, -2);
    ASSERT_EQ(s.events[9].step_ms, (unsigned) REPLAY_DEFAULT_STEP_MS);
    ASSERT_EQ(s.events[10].step_ms, 33u);
    replay_script_free(&s);

    /* CRLF lines, blank or not, and a decimal code point with a leading 0 */
    ASSERT_TRUE(
        replay_script_parse("\r\nchar 010\r\nstep \r\n", &s, err, sizeof(err)));
    ASSERT_EQ((int) s.count, 2);
    ASSERT_EQ(s.events[0].codepoint, 10u);
    ASSERT_EQ(s.events[1].step_ms, (unsigned) REPLAY_DEFAULT_STEP_MS);
    replay_script_free(&s);
    PASS();
}

static void test_replay_parse_errors(void)
{
    TEST(replay_parse_errors);
    ASSERT_TRUE(parse_fails("move 1\nstep\n", "line 1: move takes"));
    ASSERT_TRUE(parse_fails("move 1.5 2\nstep\n", "integer"));
    ASSERT_TRUE(parse_fails("step\nmove 1 x\nstep\n", "line 2"));
    ASSERT_TRUE(parse_fails("press up\nstep\n", "left, right or middle"));
    ASSERT_TRUE(parse_fails("key f1\nstep\n", "unknown key"));
    ASSERT_TRUE(parse_fails("key tab meta\nstep\n", "unknown modifier"));
    ASSERT_TRUE(parse_fails("char U+D800\nstep\n", "code point"));
    ASSERT_TRUE(parse_fails("char U+110000\nstep\n", "code point"));
    ASSERT_TRUE(parse_fails("char U+\nstep\n", "code point"));
    ASSERT_TRUE(parse_fails("char 0x\nstep\n", "code point"));
    ASSERT_TRUE(parse_fails("char 08x\nstep\n", "code point"));
    ASSERT_TRUE(parse_fails("text\nstep\n", "text takes"));
    ASSERT_TRUE(parse_fails("text \xc3\x28\nstep\n", "UTF-8"));
    ASSERT_TRUE(parse_fails("text \xed\xa0\x80\nstep\n", "UTF-8"));
    ASSERT_TRUE(parse_fails("text \xc0\x80\nstep\n", "UTF-8"));
    ASSERT_TRUE(parse_fails("wheel 1\nstep\n", "wheel takes"));
    ASSERT_TRUE(parse_fails("step 0\n", "step takes"));
    ASSERT_TRUE(parse_fails("step 1001\n", "step takes"));
    ASSERT_TRUE(parse_fails("jump\nstep\n", "unknown event 'jump'"));
    ASSERT_TRUE(parse_fails("move 1 2\n", "after the last step"));
    ASSERT_TRUE(parse_fails("step\npress\n", "after the last step"));
    PASS();
}

static void test_replay_utf8(void)
{
    TEST(replay_utf8);
    uint32_t cp;
    char buf[5] = {0};
    static const uint32_t ok[] = {0x24,   0xE9,    0x7FF,   0x800,   0x4E16,
                                  0xFFFF, 0x10000, 0x1F600, 0x10FFFF};
    for (size_t i = 0; i < sizeof(ok) / sizeof(ok[0]); i++) {
        size_t n = replay_utf8_encode(ok[i], buf);
        ASSERT_TRUE(n >= 1 && n <= 4);
        buf[n] = '\0';
        ASSERT_EQ(replay_utf8_decode(buf, &cp), n);
        ASSERT_EQ(cp, ok[i]);
    }
    ASSERT_EQ(replay_utf8_encode(0xD800, buf), 0u);
    ASSERT_EQ(replay_utf8_encode(0x110000, buf), 0u);
    ASSERT_EQ(replay_utf8_decode("", &cp), 0u);
    ASSERT_EQ(replay_utf8_decode("\xe4\xb8", &cp), 0u);         /* cut short */
    ASSERT_EQ(replay_utf8_decode("\xf4\x90\x80\x80", &cp), 0u); /* > 10FFFF */
    ASSERT_EQ(replay_utf8_decode("\x80", &cp), 0u);
    PASS();
}

static void test_replay_quick_click(void)
{
    TEST(replay_quick_click);
    static char log[LOG_SIZE];
    replay_result res;
    /* Press and release in one frame is one click; a slow click another */
    ASSERT_TRUE(
        run_text("move 45 58\nstep\nstep\npress\nrelease\nstep\nstep\n"
                 "press\nstep\nrelease\nstep\nstep\n",
                 IUI_PIXEL_ARGB8888, &res, log));
    ASSERT_EQ(res.frame_count, 7u);
    ASSERT_EQ(lines_with(log, " save=1 "), 2);
    ASSERT_EQ(lines_with(log, " saves=2 "), 3);
    ASSERT_TRUE(res.last_log[0] == 'F');
    PASS();
}

static void test_replay_drag_outside(void)
{
    TEST(replay_drag_outside);
    static char log[LOG_SIZE];
    replay_result res;
    /* Drag the slider far past the window, release there: it stops at max */
    ASSERT_TRUE(
        run_text("move 100 166\npress\nstep\nmove 5000 170\nstep\n"
                 "release\nstep\nmove 20 166\nstep\nstep\n",
                 IUI_PIXEL_ARGB8888, &res, log));
    ASSERT_EQ(lines_with(log, "slider=100.000"), 4);
    ASSERT_TRUE(strstr(res.last_log, "slider=100.000") != NULL);
    PASS();
}

static void test_replay_text_input(void)
{
    TEST(replay_text_input);
    static char log[LOG_SIZE];
    replay_result res;
    ASSERT_TRUE(
        run_text("move 160 208\nstep\npress\nrelease\nstep\n"
                 "text é世\nstep\nstep\nkey backspace\nstep\nstep\n",
                 IUI_PIXEL_ARGB8888, &res, log));

    /* é (two bytes) then 世 (three), one code point a frame; Backspace takes
     * the last whole code point back off
     */
    ASSERT_EQ(lines_with(log, "text=\"Hi\\xc3\\xa9\\xe4\\xb8\\x96\""), 1);
    ASSERT_TRUE(strstr(res.last_log, "text=\"Hi\\xc3\\xa9\"") != NULL);
    PASS();
}

static void test_replay_keys_spread(void)
{
    TEST(replay_keys_spread);
    static char log[LOG_SIZE];
    replay_result res;
    /* Three code points in one frame arrive one per frame, in order */
    ASSERT_TRUE(
        run_text("move 160 208\nstep\npress\nrelease\nstep\n"
                 "char 65\nchar 66\nchar 67\nstep\nstep\nstep\nstep\n",
                 IUI_PIXEL_ARGB8888, &res, log));
    ASSERT_EQ(lines_with(log, "text=\"HiA\""), 1);
    ASSERT_EQ(lines_with(log, "text=\"HiAB\""), 1);
    ASSERT_EQ(lines_with(log, "text=\"HiABC\""), 2);
    PASS();
}

static void test_replay_modal_blocks(void)
{
    TEST(replay_modal_blocks);
    static char log[LOG_SIZE];
    replay_result res;

    /* Open the modal, click Save through its window (no activation), click
     * outside it (dismissed), then Save works again
     */
    ASSERT_TRUE(
        run_text("move 45 85\nstep\npress\nrelease\nstep\nstep\n"
                 "move 45 58\npress\nrelease\nstep\nstep\n"
                 "move 300 340\npress\nrelease\nstep\nstep\n"
                 "move 45 58\npress\nrelease\nstep\nstep\n",
                 IUI_PIXEL_ARGB8888, &res, log));
    ASSERT_EQ(lines_with(log, " modal=1 "), 4);
    ASSERT_EQ(lines_with(log, " save=1 "), 1);
    ASSERT_TRUE(strstr(res.last_log, "saves=1") != NULL);
    PASS();
}

static void test_replay_wheel(void)
{
    TEST(replay_wheel);
    static char log[LOG_SIZE];
    replay_result res;

    /* A step is IUI_PORT_WHEEL_STEP units, and the offset stays in range; a
     * negative step scrolls toward the end of the list
     */
    ASSERT_TRUE(
        run_text("move 100 298\nstep\nstep\nwheel 0 -2\nwheel 0 -1\n"
                 "step\nstep\nwheel 0 1\nstep\nwheel 0 9\nstep\n",
                 IUI_PIXEL_ARGB8888, &res, log));
    ASSERT_EQ(lines_with(log, "scroll=60.000"), 2);
    ASSERT_EQ(lines_with(log, "scroll=40.000"), 1);
    ASSERT_TRUE(strstr(res.last_log, "scroll=0.000") != NULL);
    PASS();
}

static void test_replay_repeatable(void)
{
    TEST(replay_repeatable);
    static char log_a[LOG_SIZE], log_b[LOG_SIZE];
    replay_result a, b, c;
    const char *text =
        "move 160 208\nstep\npress\nstep 33\nrelease\n"
        "step 7\nwheel 0 -1\nstep\nstep\n";
    ASSERT_TRUE(run_text(text, IUI_PIXEL_ARGB8888, &a, log_a));
    ASSERT_TRUE(run_text(text, IUI_PIXEL_ARGB8888, &b, log_b));
    ASSERT_TRUE(a.pixel_digest == b.pixel_digest);
    ASSERT_TRUE(a.log_digest == b.log_digest);
    ASSERT_STR_EQ(log_a, log_b);

    /* The frame time is the script's: a long one moves the caret's blink */
    ASSERT_TRUE(
        run_text("move 160 208\nstep\npress\nrelease\nstep\n"
                 "step 16\nstep 16\nstep 16\n",
                 IUI_PIXEL_ARGB8888, &a, log_a));
    ASSERT_TRUE(
        run_text("move 160 208\nstep\npress\nrelease\nstep\n"
                 "step 400\nstep 400\nstep 400\n",
                 IUI_PIXEL_ARGB8888, &c, log_b));
    ASSERT_STR_EQ(log_a, log_b);
    ASSERT_TRUE(a.pixel_digest != c.pixel_digest);
    PASS();
}

/* Run the script in @path on the headless port with the scene's layout moved by
 * (@dx, @dy); @log gets its action log
 */
static bool run_file_shifted(const char *path, float dx, float dy, char *log)
{
    replay_script script;
    char err[128];
    if (!replay_script_load(path, &script, err, sizeof(err))) {
        printf("  [FAIL] %s: %s\n", path, err);
        g_tests_failed++;
        return false;
    }
    FILE *f = tmpfile();
    replay_result res = {.log = f};
    const char *reason = "";
    replay_scene_shift(dx, dy);
    bool ok = replay_run(replay_adapter_headless(IUI_PIXEL_ARGB8888), &script,
                         &res, &reason);
    replay_scene_shift(0.f, 0.f);
    replay_script_free(&script);
    size_t n = 0;
    if (f) {
        rewind(f);
        n = fread(log, 1, LOG_SIZE - 1, f);
        fclose(f);
    }
    log[n] = '\0';
    if (n == LOG_SIZE - 1) {
        printf("  [FAIL] %s: the log does not fit\n", path);
        g_tests_failed++;
        ok = false;
    }
    if (!ok)
        printf("  [FAIL] %s shifted by %g,%g: %s\n", path, dx, dy, reason);
    return ok;
}

static void test_replay_scripts_follow_layout(void)
{
    TEST(replay_scripts_follow_layout);
    static char plain[LOG_SIZE], moved[LOG_SIZE];
    static const char *const scripts[] = {
        "tests/replay/clicks.rpl",
        "tests/replay/modal.rpl",
        "tests/replay/scroll.rpl",
        "tests/replay/text.rpl",
    };
    for (size_t i = 0; i < sizeof(scripts) / sizeof(scripts[0]); i++) {
        ASSERT_TRUE(run_file_shifted(scripts[i], 0.f, 0.f, plain));

        /* The windows move by whole pixels and the widgets down by a row
         * besides: no coordinate of the script is where it was
         */
        ASSERT_TRUE(run_file_shifted(scripts[i], 8.f, 6.f, moved));
        ASSERT_TRUE(lines_with(plain, "F") > 0);
        ASSERT_STR_EQ(plain, moved);
    }
    PASS();
}

static void test_replay_target_errors(void)
{
    TEST(replay_target_errors);
    static char log[LOG_SIZE];
    replay_result res;
    ASSERT_TRUE(parse_fails("move @nowhere 1 2\nstep\n", "unknown target"));
    ASSERT_TRUE(parse_fails("move @save\nstep\n", "two integer offsets"));
    ASSERT_TRUE(parse_fails("move @save 1\nstep\n", "two integer offsets"));

    /* No frame has drawn the layout yet; a modal that is not open has no
     * buttons to aim at
     */
    replay_script s;
    char err[128];
    const char *reason = "";
    ASSERT_TRUE(
        replay_script_parse("move @save 1 2\nstep\n", &s, err, sizeof(err)));
    res = (replay_result) {0};
    ASSERT_TRUE(!replay_run(replay_adapter_headless(IUI_PIXEL_ARGB8888), &s,
                            &res, &reason));
    ASSERT_TRUE(strstr(reason, "not drawn") != NULL);
    replay_script_free(&s);
    reason = "";
    ASSERT_TRUE(replay_script_parse("step\nmove @yes 1 2\nstep\n", &s, err,
                                    sizeof(err)));
    ASSERT_TRUE(!replay_run(replay_adapter_headless(IUI_PIXEL_ARGB8888), &s,
                            &res, &reason));
    ASSERT_TRUE(strstr(reason, "not drawn") != NULL);
    replay_script_free(&s);

    /* An offset is from the corner of the row the widget took */
    ASSERT_TRUE(run_text("step\nmove @save 25 13\npress\nrelease\nstep\nstep\n",
                         IUI_PIXEL_ARGB8888, &res, log));
    ASSERT_EQ(lines_with(log, " save=1 "), 1);
    PASS();
}

static void test_replay_formats_agree(void)
{
    TEST(replay_formats_agree);
    static char log_a[LOG_SIZE], log_b[LOG_SIZE];
    replay_result a, b;
    const char *text =
        "move 30 112\nstep\npress\nstep\nrelease\nstep\n"
        "move 272 139\npress\nrelease\nstep\nstep\n";
    ASSERT_TRUE(run_text(text, IUI_PIXEL_ARGB8888, &a, log_a));
    ASSERT_TRUE(run_text(text, IUI_PIXEL_RGB565, &b, log_b));

    /* The pixels differ by the rounding of RGB565; what the widgets report does
     * not
     */
    ASSERT_STR_EQ(log_a, log_b);
    ASSERT_TRUE(a.pixel_digest != b.pixel_digest);
    PASS();
}

void run_replay_tests(void)
{
    SECTION_BEGIN("Replay");
    test_replay_parse();
    test_replay_parse_errors();
    test_replay_utf8();
    test_replay_quick_click();
    test_replay_drag_outside();
    test_replay_text_input();
    test_replay_keys_spread();
    test_replay_modal_blocks();
    test_replay_wheel();
    test_replay_repeatable();
    test_replay_formats_agree();
    test_replay_scripts_follow_layout();
    test_replay_target_errors();
    SECTION_END();
}
