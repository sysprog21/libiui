/*
 * Text formatter tests
 *
 * The built-in formatter (iui_format and friends) must print what printf prints
 * for every format the library and its callers use, and the widgets must draw
 * the same text in both formatting modes.
 */

#include "common.h"

/* One format, one integer argument, against snprintf */
static bool same_int(const char *fmt, int v)
{
    char want[64], got[64];
    int n = snprintf(want, sizeof(want), fmt, v);
    size_t m = iui_format(got, sizeof(got), fmt, v);
    if (strcmp(want, got) || (size_t) n != m) {
        printf(
            "  [FAIL] \"%s\" with %d: printf \"%s\" (%d), got \"%s\" (%zu)\n",
            fmt, v, want, n, got, m);
        return false;
    }
    return true;
}

/* One format, one double argument: through varargs and as a single float */
static bool same_real(const char *fmt, double v)
{
    char want[128], got[128];
    int n = snprintf(want, sizeof(want), fmt, v);
    size_t m = iui_format(got, sizeof(got), fmt, v);
    if (strcmp(want, got) || (size_t) n != m) {
        printf("  [FAIL] \"%s\" with %.17g: printf \"%s\", got \"%s\"\n", fmt,
               v, want, got);
        return false;
    }
    float f = (float) v;
    n = snprintf(want, sizeof(want), fmt, (double) f);
    m = iui_format_float(got, sizeof(got), fmt, f);
    if (strcmp(want, got) || (size_t) n != m) {
        printf("  [FAIL] float \"%s\" with %.9g: printf \"%s\", got \"%s\"\n",
               fmt, (double) f, want, got);
        return false;
    }
    return true;
}

static void test_format_integers_match_printf(void)
{
    TEST(format_integers_match_printf);
    static const char *fmts[] = {"%d",  "%i",   "%5d",     "%-5d|", "%05d",
                                 "%+d", "% d",  "%.3d",    "%8.3d", "%u",
                                 "%x",  "%X",   "%#x",     "%o",    "%02d",
                                 "%d+", "%d%%", "Line %d", "%c"};
    static const int values[] = {0,     1,      -1,         7,          42,
                                 99,    100,    999,        -999,       12345,
                                 65535, 100000, 2147483647, INT_MIN + 1};
    for (size_t f = 0; f < sizeof(fmts) / sizeof(fmts[0]); f++) {
        for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
            int v = values[i];
            /* %c takes a character, the unsigned ones a non-negative value */
            if (!strcmp(fmts[f], "%c"))
                v = 'A' + (v & 15);
            if ((strchr(fmts[f], 'u') || strchr(fmts[f], 'x') ||
                 strchr(fmts[f], 'X') || strchr(fmts[f], 'o')) &&
                v < 0)
                continue;
            ASSERT_TRUE(same_int(fmts[f], v));
        }
    }
    PASS();
}

static void test_format_reals_match_printf(void)
{
    TEST(format_reals_match_printf);
    static const char *fmts[] = {
        "%.0f",    "%.1f",      "%.2f",  "%.3f",  "%f",     "%8.2f",
        "%-8.1f|", "%08.2f",    "%+.1f", "% .0f", "%.0f%%", "%.1f%%",
        "%.0f s",  "FPS: %.1f", "%.4f",  "%.6f",  "%.12f"};
    static const double values[] = {
        0.0,        -0.0,         0.5,    1.5,   2.5,       -0.5,
        -1.5,       0.05,         0.15,   0.25,  0.35,      0.45,
        0.95,       0.995,        0.9999, 9.99,  99.5,      100.0,
        75.0,       33.3333,      2.675,  1e-7,  1e-3,      123456.789,
        1e9,        4294967295.0, 1e15,   1e18,  -1e15,     3.14159265,
        16777216.0, 0.1,          0.7,    59.94, 1234.5678, 5e-324};
    for (size_t f = 0; f < sizeof(fmts) / sizeof(fmts[0]); f++) {
        for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
            ASSERT_TRUE(same_real(fmts[f], values[i]));
    }

    /* Infinity and NaN */
    char buf[32];
    iui_format(buf, sizeof(buf), "%.1f", (double) INFINITY);
    ASSERT_STR_EQ(buf, "inf");
    iui_format(buf, sizeof(buf), "%.1f", -(double) INFINITY);
    ASSERT_STR_EQ(buf, "-inf");
    iui_format(buf, sizeof(buf), "%.1f", (double) NAN);
    ASSERT_STR_EQ(buf, "nan");
    PASS();
}

static void test_format_strings_and_chars(void)
{
    TEST(format_strings_and_chars);
    char got[64], want[64];
    const char *fmts[] = {"%s", "%8s|", "%-8s|", "%.3s", "%5.2s|", "[%s]"};
    for (size_t f = 0; f < sizeof(fmts) / sizeof(fmts[0]); f++) {
        snprintf(want, sizeof(want), fmts[f], "January");
        iui_format(got, sizeof(got), fmts[f], "January");
        ASSERT_STR_EQ(got, want);
    }
    iui_format(got, sizeof(got), "%s %d", "March", 2025);
    ASSERT_STR_EQ(got, "March 2025");
    iui_format(got, sizeof(got), "%c%c|%3c|%-3c|", 'o', 'k', 'x', 'y');
    ASSERT_STR_EQ(got, "ok|  x|y  |");
    iui_format(got, sizeof(got), "%ld %lld %zu %hd %hhd", -5L, 1LL << 40,
               (size_t) 77, (short) -3, (signed char) 4);
    ASSERT_STR_EQ(got, "-5 1099511627776 77 -3 4");
    iui_format(got, sizeof(got), "100%% %*d|%-*d|%.*f", 5, 42, 4, 7, 2, 1.005);
    snprintf(want, sizeof(want), "100%% %*d|%-*d|%.*f", 5, 42, 4, 7, 2, 1.005);
    ASSERT_STR_EQ(got, want);
    /* What it cannot format stays visible and does not swallow arguments */
    iui_format(got, sizeof(got), "%g %d", 1.5, 9);
    ASSERT_STR_EQ(got, "%g 9");
    iui_format(got, sizeof(got), "%p|%s", (void *) got, "ok");
    ASSERT_STR_EQ(got, "%p|ok");
    /* The precision bounds the read: no terminator past three bytes */
    const char three[3] = {'a', 'b', 'c'};
    iui_format(got, sizeof(got), "%.3s", three);
    ASSERT_STR_EQ(got, "abc");
    iui_format(got, sizeof(got), "%*d|", INT_MIN, 5);
    ASSERT_TRUE(got[0] == '5');
    iui_format(got, sizeof(got), "100%");
    ASSERT_STR_EQ(got, "100%");
    PASS();
}

/* Like snprintf: the length is that of the whole output, and the buffer always
 * ends in a NUL
 */
static void test_format_truncation(void)
{
    TEST(format_truncation);
    char buf[8];
    memset(buf, 'x', sizeof(buf));
    ASSERT_EQ(iui_format(buf, 4, "%d", 123456), 6);
    ASSERT_STR_EQ(buf, "123");
    ASSERT_EQ(iui_format(buf, 1, "abc"), 3);
    ASSERT_EQ(buf[0], '\0');
    memset(buf, 'x', sizeof(buf));
    ASSERT_EQ(iui_format(buf, 0, "%d", 5), 1);
    ASSERT_EQ(buf[0], 'x'); /* size 0 writes nothing */
    ASSERT_EQ(iui_format(NULL, 0, "%.2f", 3.14159), 4);
    ASSERT_EQ(iui_format(buf, sizeof(buf), "%s", ""), 0);
    ASSERT_STR_EQ(buf, "");
    PASS();
}

/* Strings the widgets format: the same text whichever formatter built them */
static void test_widget_strings(void)
{
    TEST(widget_strings);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    /* iui_text and iui_text_styled */
    g_text_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Format", 0, 0, 400, 300, 0);
    iui_text(ctx, IUI_ALIGN_LEFT, "Line %d", 7);
    iui_text(ctx, IUI_ALIGN_LEFT, "%.1f%%", 12.25);
    iui_text(ctx, IUI_ALIGN_LEFT, "%s@x", "name");
    iui_text(ctx, IUI_ALIGN_LEFT, "no conversion");
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_NOT_NULL(test_find_logged_text("Line 7"));
    ASSERT_NOT_NULL(test_find_logged_text("12.2%")); /* exact tie: to even */
    ASSERT_NOT_NULL(test_find_logged_text("name@x"));
    ASSERT_NOT_NULL(test_find_logged_text("no conversion"));

#ifdef CONFIG_MODULE_CONTAINER
    /* Badge counts and their cap (one window at a time: the table may be 2) */
    ctx->num_windows = 0;
    g_text_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Badges", 0, 0, 400, 300, 0);
    iui_badge_number(ctx, 40.f, 40.f, 5, 0);
    iui_badge_number(ctx, 100.f, 40.f, 120, 99);
    iui_badge_number(ctx, 160.f, 40.f, 5000, 0);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_NOT_NULL(test_find_logged_text("5"));
    ASSERT_NOT_NULL(test_find_logged_text("99+"));
    ASSERT_NOT_NULL(test_find_logged_text("999+"));

    /* Table cell */
    ctx->num_windows = 0;
    g_text_log_count = 0;
    iui_table_state table;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Table", 0, 0, 400, 300, 0);
    static const float widths[] = {100.f, 100.f};
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                                .table = &table,
                                                .cols = 2,
                                                .widths = widths});
    iui_layout_next(ctx, "row%d", 3);
    iui_layout_next(ctx, "%.1f", 2.55);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_NOT_NULL(test_find_logged_text("row3"));
    ASSERT_NOT_NULL(test_find_logged_text("2.5")); /* 2.55 is below the tie */
#endif

    free(buffer);
    PASS();
}

static void test_format_slider_and_a11y_values(void)
{
    TEST(format_slider_and_a11y_values);
    char buf[48];
    iui_format_float(buf, sizeof(buf), "%.0f", 42.f);
    ASSERT_STR_EQ(buf, "42");
    iui_format_float(buf, sizeof(buf), "%.0f%%", 99.5f);
    ASSERT_STR_EQ(buf, "100%");
    iui_format_float(buf, sizeof(buf), "%.1f%%", 75.f);
    ASSERT_STR_EQ(buf, "75.0%");
    iui_format_float(buf, sizeof(buf), "%.2f", -0.004f);
    ASSERT_STR_EQ(buf, "-0.00");

#ifdef CONFIG_FEATURE_ACCESSIBILITY
    iui_a11y_hint hint = {.label = "Volume",
                          .role = IUI_A11Y_ROLE_SLIDER,
                          .value_now = 50.f,
                          .value_max = 100.f};
    char description[96];
    iui_a11y_describe(&hint, description, sizeof(description));
    ASSERT_TRUE(strstr(description, ", 50 of 100") != NULL);
#endif
    PASS();
}

/* Progress phase: the indeterminate indicator repeats every period */
static void test_progress_clock_phase(void)
{
    TEST(progress_clock_phase);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    /* Just under 3 s of 1/64 s frames: exact in float and in ticks */
    for (int i = 0; i < 192; i++)
        iui_begin_frame(ctx, 1.f / 64.f);
    ASSERT_EQ(ctx->progress_clock, (uint64_t) 192 << 26);
    free(buffer);
    PASS();
}

void run_format_tests(void)
{
    SECTION_BEGIN("Text Formatter");
    test_format_integers_match_printf();
    test_format_reals_match_printf();
    test_format_strings_and_chars();
    test_format_truncation();
    test_widget_strings();
    test_format_slider_and_a11y_values();
    test_progress_clock_phase();
    SECTION_END();
}
