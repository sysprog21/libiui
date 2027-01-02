/*
 * Command buffer tests
 *
 * ports/port-cmd.h: a frame recorded once equals the frame drawn directly, for
 * every benchmark scene, in both pixel formats, whole or band by band. Built
 * with CONFIG_FEATURE_RENDER_BUFFERED and where the scenes are built.
 */

#include "common.h"
#include "bench-scenes.h"

#ifdef BENCH_SCENES_AVAILABLE
#include "headless.h"
#include "mcu-m4/fixture/settings.h"
#include "port-cmd.h"
#include "port-font.h"
#include "port-sw.h"
#include "port.h"
#include "vtext-bound.h"

/* The benchmark scenes, as deterministic frames for the equality tests */
#include "bench-scenes.c"

/* A renderer that folds every call into a hash, to compare two call streams */
typedef struct {
    uint64_t hash;
    uint32_t calls;
} call_log_t;

#define LOG_INIT {UINT64_C(14695981039346656037), 0}

static void log_bytes(call_log_t *log, const void *data, size_t size)
{
    const uint8_t *p = (const uint8_t *) data;
    for (size_t i = 0; i < size; i++)
        log->hash = (log->hash ^ p[i]) * UINT64_C(1099511628211);
}

static void log_call(call_log_t *log, int kind, const void *a, size_t size)
{
    log->calls++;
    log_bytes(log, &kind, sizeof(kind));
    log_bytes(log, a, size);
}

static void log_box(iui_rect_t r, float radius, uint32_t color, void *user)
{
    float v[5] = {r.x, r.y, r.width, r.height, radius};
    log_call(user, 1, v, sizeof(v));
    log_call(user, 1, &color, sizeof(color));
}

static void log_text(float x,
                     float y,
                     const char *text,
                     uint32_t color,
                     void *user)
{
    float v[2] = {x, y};
    log_call(user, 2, v, sizeof(v));
    log_call(user, 2, text, strlen(text) + 1);
    log_call(user, 2, &color, sizeof(color));
}

static void log_clip(uint16_t a, uint16_t b, uint16_t c, uint16_t d, void *user)
{
    uint16_t v[4] = {a, b, c, d};
    log_call(user, 3, v, sizeof(v));
}

static float log_text_width(const char *text, void *user)
{
    (void) user;
    return 7.f * (float) strlen(text);
}

static void log_line(float x0,
                     float y0,
                     float x1,
                     float y1,
                     float w,
                     uint32_t color,
                     void *user)
{
    float v[5] = {x0, y0, x1, y1, w};
    log_call(user, 4, v, sizeof(v));
    log_call(user, 4, &color, sizeof(color));
}

static void log_circle(float cx,
                       float cy,
                       float r,
                       uint32_t fill,
                       uint32_t stroke,
                       float sw,
                       void *user)
{
    float v[4] = {cx, cy, r, sw};
    uint32_t c[2] = {fill, stroke};
    log_call(user, 5, v, sizeof(v));
    log_call(user, 5, c, sizeof(c));
}

static void log_arc(float cx,
                    float cy,
                    float r,
                    float a0,
                    float a1,
                    float w,
                    uint32_t color,
                    void *user)
{
    float v[6] = {cx, cy, r, a0, a1, w};
    log_call(user, 6, v, sizeof(v));
    log_call(user, 6, &color, sizeof(color));
}

static void log_move(float x, float y, void *user)
{
    float v[2] = {x, y};
    log_call(user, 7, v, sizeof(v));
}

static void log_line_to(float x, float y, void *user)
{
    float v[2] = {x, y};
    log_call(user, 10, v, sizeof(v));
}

static void
log_curve(float a, float b, float c, float d, float e, float f, void *user)
{
    float v[6] = {a, b, c, d, e, f};
    log_call(user, 8, v, sizeof(v));
}

static void log_stroke(float w, uint32_t color, void *user)
{
    log_call(user, 9, &w, sizeof(w));
    log_call(user, 9, &color, sizeof(color));
}

static iui_renderer_t log_renderer(call_log_t *log, bool with_text)
{
    iui_renderer_t r = {.draw_box = log_box,
                        .set_clip_rect = log_clip,
                        .draw_line = log_line,
                        .draw_circle = log_circle,
                        .draw_arc = log_arc,
                        .user = log};
    if (with_text) {
        r.draw_text = log_text;
        r.text_width = log_text_width;
    }
    return r;
}

static const iui_vector_t g_log_vector = {.path_move = log_move,
                                          .path_line = log_line_to,
                                          .path_curve = log_curve,
                                          .path_stroke = log_stroke};

/* Roomy storage for whole scenes: vector text records every glyph point */
#define CB_TEST_COMMANDS (1u << 17)
#define CB_TEST_CLIPS 512u
#define CB_TEST_TEXT (1u << 16)

typedef struct {
    iui_cmdbuf_t buf;
    iui_cmd_t *cmds;
    iui_cmd_clip_t *clips;
    char *text;
    uint16_t (*rows)[2]; /* row extents, when a test turns them on */
} cb_storage_t;

static bool cb_storage_open(cb_storage_t *st,
                            uint32_t cmds,
                            uint32_t clips,
                            uint32_t text)
{
    st->cmds = calloc(cmds ? cmds : 1, sizeof(*st->cmds));
    st->clips = calloc(clips ? clips : 1, sizeof(*st->clips));
    st->text = calloc(text ? text : 1, 1);
    st->rows = calloc(cmds ? cmds : 1, sizeof(*st->rows));
    if (!st->cmds || !st->clips || !st->text || !st->rows)
        return false;
    iui_cmdbuf_init(&st->buf, st->cmds, cmds, st->clips, clips, st->text, text);
    return true;
}

static void cb_storage_close(cb_storage_t *st)
{
    free(st->cmds);
    free(st->clips);
    free(st->text);
    free(st->rows);
}

#define CB_FRAMES 3u

/* A frame is clean when nothing was dropped, and the buffered context reports
 * what the direct one does. A scene that opens more windows than the library
 * holds (IUI_MAX_WINDOWS) loses the extra ones in both alike, and only that is
 * expected then.
 */
static bool cb_frame_clean(const bench_scene_t *sc,
                           const iui_context *direct,
                           const iui_context *buffered)
{
    iui_status st = iui_get_status(buffered);
    iui_status_detail_t detail = iui_get_status_detail(buffered);
    if (st != iui_get_status(direct) || detail != iui_get_status_detail(direct))
        return false;
    return st == IUI_OK ||
           (sc->windows > IUI_MAX_WINDOWS && st == IUI_ERR_CAPACITY &&
            detail == IUI_DETAIL_WINDOWS);
}

/* Every scene, vector text on the software rasterizer: the framebuffer of a
 * frame drawn directly equals the one of the same frame recorded and replayed,
 * for several frames of one context.
 */
static void test_cmdbuf_raster_equality(void)
{
    TEST(cmdbuf_raster_equality);
    bench_scenes_init();
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        iui_port_ctx *direct =
            g_iui_port.init(BENCH_SCREEN_W, BENCH_SCREEN_H, "cmdbuf-direct");
        iui_port_ctx *replay =
            g_iui_port.init(BENCH_SCREEN_W, BENCH_SCREEN_H, "cmdbuf-replay");
        ASSERT_NOT_NULL(direct);
        ASSERT_NOT_NULL(replay);
        g_iui_port.configure(direct);
        g_iui_port.configure(replay);
        iui_renderer_t dr = g_iui_port.get_renderer_callbacks(direct);
        iui_renderer_t rr = g_iui_port.get_renderer_callbacks(replay);
        const iui_vector_t *dv = g_iui_port.get_vector_callbacks(direct);
        const iui_vector_t *rv = g_iui_port.get_vector_callbacks(replay);
        ASSERT_NOT_NULL(iui_headless_get_framebuffer(direct));

        cb_storage_t st;
        ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                    CB_TEST_TEXT));
        iui_cmdbuf_wrap(&st.buf, &rr, rv);
        void *b1, *b2;
        iui_context *u1 =
            test_make_ctx(&b1, &(iui_config_t) {.renderer = dr, .vector = dv});
        iui_context *u2 =
            test_make_ctx(&b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                                .vector = st.buf.vector_ops});
        ASSERT_NOT_NULL(u1);
        ASSERT_NOT_NULL(u2);
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        ASSERT_TRUE(iui_set_renderer_ext(u2, &ext));

        int width, height;
        iui_headless_get_framebuffer_size(direct, &width, &height);
        size_t bytes =
            iui_headless_get_framebuffer_stride(direct) * (size_t) height;
        bool same = true, status_ok = true, used = false;
        for (unsigned frame = 0; frame < CB_FRAMES && same; frame++) {
            g_iui_port.begin_frame(direct);
            g_iui_port.begin_frame(replay);
            sc->fn(u1, frame);
            iui_cmdbuf_reset(&st.buf);
            sc->fn(u2, frame);
            status_ok = status_ok && cb_frame_clean(sc, u1, u2) &&
                        st.buf.dropped_total == 0;
            used = used || st.buf.cmd_count > 0;
            /* Replay after the frame, with the port's own callbacks */
            status_ok = status_ok && iui_cmdbuf_replay(&st.buf, &rr, rv);
            same = memcmp(iui_headless_get_framebuffer(direct),
                          iui_headless_get_framebuffer(replay), bytes) == 0;
        }
        if (g_verbose)
            printf("\n    %-9s %6u commands %3u clips %5u text bytes (%zu B)",
                   sc->name, st.buf.cmd_peak, st.buf.clip_peak,
                   st.buf.text_peak, iui_cmdbuf_peak_bytes(&st.buf));
        free(b1);
        free(b2);
        cb_storage_close(&st);
        g_iui_port.shutdown(direct);
        g_iui_port.shutdown(replay);
        if (!used || !status_ok || !same) {
            printf("  [scene %s] used=%d status_ok=%d same=%d\n", sc->name,
                   used, status_ok, same);
            FAIL("buffered frame differs from direct frame");
            return;
        }
    }
    PASS();
}

/* The same with a renderer that has raster text: the call streams (box, text,
 * clip, line, circle, arc) are identical, in order and in every argument.
 */
static void test_cmdbuf_call_stream_equality(void)
{
    TEST(cmdbuf_call_stream_equality);
    bench_scenes_init();
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        call_log_t direct_log = LOG_INIT;
        call_log_t replay_log = direct_log;
        iui_renderer_t dr = log_renderer(&direct_log, true);
        iui_renderer_t rr = log_renderer(&replay_log, true);
        cb_storage_t st;
        ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                    CB_TEST_TEXT));
        iui_cmdbuf_wrap(&st.buf, &rr, &g_log_vector);
        void *b1, *b2;
        iui_context *u1 = test_make_ctx(
            &b1, &(iui_config_t) {.renderer = dr, .vector = &g_log_vector});
        iui_context *u2 =
            test_make_ctx(&b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                                .vector = st.buf.vector_ops});
        ASSERT_NOT_NULL(u1);
        ASSERT_NOT_NULL(u2);
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        ASSERT_TRUE(iui_set_renderer_ext(u2, &ext));
        bool ok = true, text_seen = false;
        for (unsigned frame = 0; frame < CB_FRAMES; frame++) {
            sc->fn(u1, frame);
            iui_cmdbuf_reset(&st.buf);
            sc->fn(u2, frame);
            ok = ok && cb_frame_clean(sc, u1, u2) && st.buf.dropped_total == 0;
            /* Any frame may hold the text: a dropped window leaves none */
            for (uint32_t c = 0; c < st.buf.cmd_count; c++)
                text_seen = text_seen || st.buf.cmds[c].kind == IUI_CMD_TEXT;
            ok = ok && iui_cmdbuf_replay(&st.buf, &rr, &g_log_vector);
        }
        bool same = direct_log.hash == replay_log.hash &&
                    direct_log.calls == replay_log.calls;
        free(b1);
        free(b2);
        cb_storage_close(&st);
        if (!ok || !same || direct_log.calls == 0 || !text_seen) {
            printf("  [scene %s] ok=%d same=%d calls=%u text=%d\n", sc->name,
                   ok, same, direct_log.calls, text_seen);
            FAIL("recorded call stream differs from the direct one");
            return;
        }
    }
    PASS();
}

/* Replay is repeatable and leaves the buffer as it was, so each band of a frame
 * sees the same commands
 */
static void test_cmdbuf_replay_repeatable(void)
{
    TEST(cmdbuf_replay_repeatable);
    call_log_t first = LOG_INIT;
    call_log_t second = first;
    iui_renderer_t r1 = log_renderer(&first, true);
    iui_renderer_t r2 = log_renderer(&second, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 64, 8, 256));
    iui_cmdbuf_wrap(&st.buf, &r1, NULL);
    ASSERT_TRUE(st.buf.vector_ops == NULL);
    st.buf.renderer.set_clip_rect(1, 2, 3, 4, &st.buf);
    st.buf.renderer.draw_box((iui_rect_t) {1, 2, 3, 4}, 2.f, 0x80112233,
                             &st.buf);
    st.buf.renderer.draw_text(5.f, 6.f, "hello", 0xFF000000, &st.buf);
    ASSERT_TRUE(iui_cmdbuf_replay(&st.buf, &r1, NULL));
    ASSERT_TRUE(iui_cmdbuf_replay(&st.buf, &r2, NULL));
    ASSERT_EQ(first.calls, second.calls);
    ASSERT_TRUE(first.hash == second.hash);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    cb_storage_close(&st);
    PASS();
}

/* Each table has its own limit; an over-full one drops the call, and the drop
 * is reported once
 */
static void test_cmdbuf_table_limits(void)
{
    TEST(cmdbuf_table_limits);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;

    /* Commands: the third call does not fit */
    ASSERT_TRUE(cb_storage_open(&st, 2, 8, 256));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    for (int i = 0; i < 3; i++)
        st.buf.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 2u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    cb_storage_close(&st);

    /* Clips: a repeated rectangle costs a command but no table entry; a new one
     * past the limit is dropped
     */
    ASSERT_TRUE(cb_storage_open(&st, 16, 2, 256));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    st.buf.renderer.set_clip_rect(0, 0, 9, 9, &st.buf);
    st.buf.renderer.set_clip_rect(0, 0, 9, 9, &st.buf);
    st.buf.renderer.set_clip_rect(1, 1, 9, 9, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_EQ(st.buf.clip_count, 2u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    st.buf.renderer.set_clip_rect(2, 2, 9, 9, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_EQ(st.buf.clip_count, 2u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    /* a known rectangle is still accepted */
    st.buf.renderer.set_clip_rect(1, 1, 9, 9, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 4u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    cb_storage_close(&st);

    /* Text bytes: "abc" takes 4 with its terminator, so a second does not fit
     * in 6 and takes no command either
     */
    ASSERT_TRUE(cb_storage_open(&st, 16, 8, 6));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    st.buf.renderer.draw_text(0.f, 0.f, "abc", 1, &st.buf);
    st.buf.renderer.draw_text(0.f, 0.f, "abc", 1, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 1u);
    ASSERT_EQ(st.buf.text_len, 4u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    st.buf.renderer.draw_text(0.f, 0.f, "a", 1, &st.buf);
    ASSERT_EQ(st.buf.text_len, 6u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    iui_cmdbuf_reset(&st.buf);
    ASSERT_EQ(st.buf.cmd_count, 0u);
    ASSERT_EQ(st.buf.text_len, 0u);
    ASSERT_EQ(st.buf.text_peak, 6u);
    cb_storage_close(&st);

    /* A path is kept whole or not at all: the command table has room for the
     * move and the line of the path, not for its stroke
     */
    const iui_vector_t *vec = &g_log_vector;
    ASSERT_TRUE(cb_storage_open(&st, 3, 2, 8));
    iui_cmdbuf_wrap(&st.buf, &real, vec);
    st.buf.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_line(1.f, 1.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 1u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    /* the next path is recorded whole once there is room */
    iui_cmdbuf_reset(&st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_line(1.f, 1.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));

    /* a path that overflows at its second point drops the rest, the stroke
     * included, and the following path starts clean
     */
    iui_cmdbuf_reset(&st.buf);
    st.buf.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_line(1.f, 1.f, &st.buf);
    st.buf.vector_ops->path_line(2.f, 2.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 1u);
    iui_cmdbuf_reset(&st.buf);
    iui_cmdbuf_take_overflow(&st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 2u);
    cb_storage_close(&st);
    ASSERT_EQ(iui_cmdbuf_bytes(UINT32_MAX, UINT32_MAX, UINT32_MAX) >=
                  (size_t) UINT32_MAX,
              1);

    /* No storage: everything is dropped, nothing is written */
    iui_cmdbuf_t none;
    iui_cmdbuf_init(&none, NULL, 9, NULL, 9, NULL, 9);
    iui_cmdbuf_wrap(&none, &real, NULL);
    none.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &none);
    none.renderer.set_clip_rect(0, 0, 1, 1, &none);
    none.renderer.draw_text(0.f, 0.f, "x", 1, &none);
    ASSERT_EQ(none.cmd_count, 0u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&none));
    PASS();
}

/* The recorder offers only what the renderer it wraps offers, so the core takes
 * the same paths
 */
static void test_cmdbuf_mirrors_capabilities(void)
{
    TEST(cmdbuf_mirrors_capabilities);
    iui_cmdbuf_t cb;
    iui_cmdbuf_init(&cb, NULL, 0, NULL, 0, NULL, 0);
    iui_renderer_t bare = {.draw_box = log_box, .set_clip_rect = log_clip};
    iui_cmdbuf_wrap(&cb, &bare, &g_log_vector);
    ASSERT_NOT_NULL(cb.renderer.draw_box);
    ASSERT_NOT_NULL(cb.renderer.set_clip_rect);
    ASSERT_TRUE(cb.renderer.draw_text == NULL);
    ASSERT_TRUE(cb.renderer.text_width == NULL);
    ASSERT_TRUE(cb.renderer.draw_line == NULL);
    ASSERT_TRUE(cb.renderer.draw_circle == NULL);
    ASSERT_TRUE(cb.renderer.draw_arc == NULL);
    ASSERT_TRUE(cb.renderer.user == &cb);
    ASSERT_NOT_NULL(cb.vector_ops);

    /* A vector missing a path callback stays incomplete, and has no fill
     * without one
     */
    iui_vector_t partial = g_log_vector;
    partial.path_curve = NULL;
    partial.path_fill = NULL;
    iui_cmdbuf_wrap(&cb, &bare, &partial);
    ASSERT_NOT_NULL(cb.vector_ops);
    ASSERT_NOT_NULL(cb.vector_ops->path_move);
    ASSERT_NOT_NULL(cb.vector_ops->path_line);
    ASSERT_NOT_NULL(cb.vector_ops->path_stroke);
    ASSERT_TRUE(cb.vector_ops->path_curve == NULL);
    ASSERT_TRUE(cb.vector_ops->path_fill == NULL);
    PASS();
}

/* A frame that does not fit reports through iui_get_status() at the frame's
 * end, the replay still draws what was kept, and the next frame starts clean
 */
static void test_cmdbuf_overflow_reaches_status(void)
{
    TEST(cmdbuf_overflow_reaches_status);
    bench_scenes_init();
    const bench_scene_t *sc = bench_scene_find("settings");
    ASSERT_NOT_NULL(sc);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 16, 4, 64));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    void *buffer;
    iui_context *ui =
        test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));

    iui_cmdbuf_reset(&st.buf);
    sc->fn(ui, 0);
    ASSERT_EQ(iui_get_status(ui), IUI_ERR_CAPACITY);
    ASSERT_EQ(iui_get_status_detail(ui), IUI_DETAIL_COMMAND_BUFFER);
    ASSERT_EQ(st.buf.cmd_count, 16u);
    ASSERT_TRUE(st.buf.dropped_total > 0);
    ASSERT_TRUE(iui_cmdbuf_replay(&st.buf, &real, NULL));
    ASSERT_TRUE(log.calls > 0);

    /* An empty window fits: the flag was taken, so the status is clear */
    iui_cmdbuf_reset(&st.buf);
    iui_begin_frame(ui, 0.016f);
    iui_end_frame(ui);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);

    /* Without the extension nothing is reported: the buffer is the port's */
    ASSERT_TRUE(iui_set_renderer_ext(ui, NULL));
    iui_cmdbuf_reset(&st.buf);
    sc->fn(ui, 1);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* The default capacities hold a small frame (a dialog over a scrim) and report
 * nothing, and the storage they need is what iui_cmdbuf_bytes() says
 */
static void test_cmdbuf_default_capacities(void)
{
    TEST(cmdbuf_default_capacities);
    bench_scenes_init();
    const bench_scene_t *sc = bench_scene_find("dialog");
    ASSERT_NOT_NULL(sc);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, IUI_CMD_BUF_COMMANDS, IUI_CMD_BUF_CLIPS,
                                IUI_CMD_BUF_TEXT_BYTES));
    ASSERT_EQ(iui_cmdbuf_bytes(IUI_CMD_BUF_COMMANDS, IUI_CMD_BUF_CLIPS,
                               IUI_CMD_BUF_TEXT_BYTES),
              IUI_CMD_BUF_COMMANDS * sizeof(iui_cmd_t) +
                  IUI_CMD_BUF_CLIPS * sizeof(iui_cmd_clip_t) +
                  IUI_CMD_BUF_TEXT_BYTES);
    iui_cmdbuf_wrap(&st.buf, &real, &g_log_vector);
    void *buffer;
    iui_context *ui =
        test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                                .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));
    sc->fn(ui, 0);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    ASSERT_TRUE(st.buf.cmd_count > 0);
    ASSERT_TRUE(st.buf.cmd_peak <= IUI_CMD_BUF_COMMANDS);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* The buffer is counted with the context: the categories still sum to the
 * context, the marks are the buffer's own, and the total is both
 */
static void test_cmdbuf_memory_stats(void)
{
    TEST(cmdbuf_memory_stats);
    bench_scenes_init();
    const bench_scene_t *sc = bench_scene_find("dialog");
    ASSERT_NOT_NULL(sc);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 4096, 64, 4096));
    iui_cmdbuf_wrap(&st.buf, &real, &g_log_vector);
    void *buffer;
    iui_context *ui =
        test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                                .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    sc->fn(ui, 0);

    iui_cmdbuf_memory_t m;
    ASSERT_FALSE(iui_cmdbuf_get_memory_stats(ui, NULL, &m, false));
    ASSERT_FALSE(iui_cmdbuf_get_memory_stats(ui, &st.buf, NULL, false));
    ASSERT_TRUE(iui_cmdbuf_get_memory_stats(ui, &st.buf, &m, false));
    const iui_memory_stats_t *c = &m.context;
    ASSERT_EQ(c->core + c->text_cache + c->focus_tables + c->layer_stacks +
                  c->windows + c->other,
              iui_min_memory_size());
    ASSERT_EQ(m.commands.capacity, 4096u);
    ASSERT_EQ(m.clips.capacity, 64u);
    ASSERT_EQ(m.text_bytes.capacity, 4096u);
    ASSERT_EQ(m.commands.peak, st.buf.cmd_count);
    ASSERT_TRUE(m.commands.peak > 0);
    ASSERT_EQ(m.buffer_bytes, iui_cmdbuf_bytes(4096, 64, 4096));
    ASSERT_EQ(m.buffer_peak_bytes, iui_cmdbuf_peak_bytes(&st.buf));
    ASSERT_TRUE(m.buffer_peak_bytes < m.buffer_bytes);
    ASSERT_EQ(m.total_bytes, iui_min_memory_size() + m.buffer_bytes);

    /* No context: the buffer alone */
    iui_cmdbuf_memory_t alone;
    ASSERT_TRUE(iui_cmdbuf_get_memory_stats(NULL, &st.buf, &alone, false));
    ASSERT_EQ(alone.context.core, 0u);
    ASSERT_EQ(alone.total_bytes, alone.buffer_bytes);

    /* A reset restarts the marks from the current fill: the frame after a reset
     * of the buffer is empty, so the mark falls to zero
     */
    uint32_t peak = st.buf.cmd_peak;
    iui_cmdbuf_reset(&st.buf);
    ASSERT_TRUE(iui_cmdbuf_get_memory_stats(ui, &st.buf, &m, true));
    ASSERT_EQ(m.commands.peak, peak); /* the report is before the restart */
    ASSERT_TRUE(iui_cmdbuf_get_memory_stats(ui, &st.buf, &m, false));
    ASSERT_EQ(m.commands.peak, 0u);
    ASSERT_EQ(m.buffer_peak_bytes, 0u);

    /* The extent table is storage of the buffer too */
    size_t plain = m.buffer_bytes;
    iui_cmdbuf_set_extents(&st.buf, st.rows, 1.f);
    ASSERT_TRUE(iui_cmdbuf_get_memory_stats(ui, &st.buf, &m, false));
    ASSERT_EQ(m.buffer_bytes, plain + iui_cmdbuf_extent_bytes(4096));
    ASSERT_EQ(m.total_bytes, iui_min_memory_size() + m.buffer_bytes);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* Ranges in order draw what one replay draws, a range past the end is cut and
 * an empty one draws nothing
 */
static void test_cmdbuf_replay_range(void)
{
    TEST(cmdbuf_replay_range);
    bench_scenes_init();
    const bench_scene_t *sc = bench_scene_find("dashboard");
    ASSERT_NOT_NULL(sc);
    call_log_t rec = LOG_INIT;
    iui_renderer_t real = log_renderer(&rec, false);
    cb_storage_t st;
    ASSERT_TRUE(
        cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS, CB_TEST_TEXT));
    iui_cmdbuf_wrap(&st.buf, &real, &g_log_vector);
    void *buffer;
    iui_context *ui =
        test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                                .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    sc->fn(ui, 0);
    const iui_cmdbuf_t *cb = &st.buf;
    ASSERT_TRUE(cb->cmd_count > 100);
    uint32_t strokes = 0;
    for (uint32_t i = 0; i < cb->cmd_count; i++)
        strokes += cb->cmds[i].kind == IUI_CMD_PATH_STROKE;
    ASSERT_TRUE(strokes >
                0); /* the pieces below must have paths to keep whole */

    call_log_t whole = LOG_INIT;
    iui_renderer_t wr = log_renderer(&whole, false);
    ASSERT_TRUE(iui_cmdbuf_replay(cb, &wr, &g_log_vector));

    /* Pieces of 1 to 64 commands that never cut a path */
    call_log_t pieces = LOG_INIT;
    iui_renderer_t pr = log_renderer(&pieces, false);
    uint32_t seed = 7u;
    for (uint32_t i = 0; i < cb->cmd_count;) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t end = i + 1 + (seed >> 24) % 64;
        if (end > cb->cmd_count)
            end = cb->cmd_count;
        while (end < cb->cmd_count &&
               cb->cmds[end - 1].kind >= IUI_CMD_PATH_MOVE &&
               !iui_cmdbuf_ends_path(cb->cmds[end - 1].kind))
            end++;
        ASSERT_TRUE(iui_cmdbuf_replay_range(cb, i, end, &pr, &g_log_vector));
        i = end;
    }
    ASSERT_EQ(pieces.hash, whole.hash);
    ASSERT_EQ(pieces.calls, whole.calls);

    /* Past the end is cut; empty, inverted and beyond-the-end ranges draw
     * nothing
     */
    call_log_t cut = LOG_INIT;
    iui_renderer_t cr = log_renderer(&cut, false);
    ASSERT_TRUE(iui_cmdbuf_replay_range(cb, 0, UINT32_MAX, &cr, &g_log_vector));
    ASSERT_EQ(cut.hash, whole.hash);
    call_log_t none = LOG_INIT;
    iui_renderer_t nr = log_renderer(&none, false);
    ASSERT_TRUE(iui_cmdbuf_replay_range(cb, 5, 5, &nr, &g_log_vector));
    ASSERT_TRUE(iui_cmdbuf_replay_range(cb, 9, 3, &nr, &g_log_vector));
    ASSERT_TRUE(
        iui_cmdbuf_replay_range(cb, cb->cmd_count, 99, &nr, &g_log_vector));
    ASSERT_TRUE(iui_cmdbuf_replay_range(cb, UINT32_MAX, UINT32_MAX, &nr,
                                        &g_log_vector));
    ASSERT_EQ(none.calls, 0u);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* Merging boxes (iui_cmdbuf_merge_boxes) */

/* Draw the commands of @cb into a fresh surface of @format at @scale, and
 * return its pixels in @out (@size bytes, the caller's). Only the surface's
 * rows are copied, so the comparison never reads padding.
 */
static bool merge_draw(const iui_cmdbuf_t *cb,
                       iui_pixel_format_t format,
                       float scale,
                       int w,
                       int h,
                       uint8_t *out)
{
    iui_sw_surface_t s = {0};
    if (!iui_sw_surface_resize_format(&s, w, h, scale, format))
        return false;
    iui_renderer_t r = {0};
    iui_vector_t v = {0};
    iui_sw_surface_bind(&s, &r, &v);
    iui_sw_surface_begin(&s, 0xFF203040u);
    bool ok = iui_cmdbuf_replay(cb, &r, &v);
    size_t row = (size_t) s.width * iui_pixel_bytes(s.format);
    for (int y = 0; y < s.height; y++)
        memcpy(out + (size_t) y * row,
               (const uint8_t *) s.pixels +
                   (size_t) y * (size_t) iui_sw_surface_pitch(&s),
               row);
    iui_sw_surface_free(&s);
    return ok;
}

#define MERGE_W 64
#define MERGE_H 64
#define MERGE_BYTES ((size_t) MERGE_W * MERGE_H * 4)

/* Merge @cb in place and report whether the merged frame draws the bytes of the
 * frame as recorded, in both pixel formats. @removed gets the count.
 */
static bool merge_same_pixels(iui_cmdbuf_t *cb, float scale, uint32_t *removed)
{
    static uint8_t a[MERGE_BYTES], b[MERGE_BYTES];
    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    bool same = true;
    iui_cmd_t *saved = malloc(sizeof(*saved) * (cb->cmd_count + 1));
    if (!saved)
        return false;
    memcpy(saved, cb->cmds, sizeof(*saved) * cb->cmd_count);
    iui_cmdbuf_t before = *cb;
    before.cmds = saved;
    *removed = iui_cmdbuf_merge_boxes(cb, scale);
    for (size_t f = 0; f < 2 && same; f++)
        same = merge_draw(&before, formats[f], scale, MERGE_W, MERGE_H, a) &&
               merge_draw(cb, formats[f], scale, MERGE_W, MERGE_H, b) &&
               memcmp(a, b, MERGE_BYTES) == 0;
    free(saved);
    return same;
}

typedef struct {
    iui_cmd_t cmds[32];
    iui_cmd_clip_t clips[8];
    char text[8];
    uint16_t rows[32][2];
    iui_cmdbuf_t buf;
} merge_buf_t;

static void merge_buf_init(merge_buf_t *m)
{
    iui_cmdbuf_init(&m->buf, m->cmds, 32, m->clips, 8, m->text,
                    sizeof(m->text));
    iui_renderer_t none = {0};
    iui_cmdbuf_wrap(&m->buf, &none, NULL);
}

static void merge_box(merge_buf_t *m,
                      float x,
                      float y,
                      float w,
                      float h,
                      float radius,
                      uint32_t color)
{
    iui_cmdbuf_rec_box((iui_rect_t) {x, y, w, h}, radius, color, &m->buf);
}

#define OPAQUE_A 0xFF3366CCu
#define OPAQUE_B 0xFFCC6633u
#define TRANSLUCENT 0x803366CCu

/* Boxes that meet edge to edge, opaque, square, one color and one clip merge
 * into one, a run folds, and a repeated clip call does not part two boxes
 */
static void test_cmdbuf_merge_adjacent(void)
{
    TEST(cmdbuf_merge_adjacent);
    merge_buf_t m;
    uint32_t removed;
    merge_buf_init(&m);
    merge_box(&m, 2, 3, 10, 5, 0, OPAQUE_A);
    merge_box(&m, 12, 3, 7, 5, 0, OPAQUE_A);
    ASSERT_TRUE(merge_same_pixels(&m.buf, 1.f, &removed));
    ASSERT_EQ(removed, 1u);
    ASSERT_EQ(m.buf.cmd_count, 1u);
    ASSERT_EQ(m.buf.cmds[0].u.box.rect.x, 2.f);
    ASSERT_EQ(m.buf.cmds[0].u.box.rect.width, 17.f);

    /* Vertical, and given right to left */
    merge_buf_init(&m);
    merge_box(&m, 4, 20, 9, 6, 0, OPAQUE_A);
    merge_box(&m, 4, 10, 9, 10, 0, OPAQUE_A);
    ASSERT_TRUE(merge_same_pixels(&m.buf, 1.f, &removed));
    ASSERT_EQ(removed, 1u);
    ASSERT_EQ(m.buf.cmds[0].u.box.rect.y, 10.f);
    ASSERT_EQ(m.buf.cmds[0].u.box.rect.height, 16.f);

    /* With extents the merged box reaches the rows of both, and the rows of the
     * commands after a removed one stay with their commands
     */
    merge_buf_init(&m);
    iui_cmdbuf_set_extents(&m.buf, m.rows, 1.f);
    iui_cmdbuf_rec_clip(0, 0, 64, 64, &m.buf);
    merge_box(&m, 4, 20, 9, 6, 0, OPAQUE_A);
    iui_cmdbuf_rec_clip(0, 0, 64, 64, &m.buf);
    merge_box(&m, 4, 10, 9, 10, 0, OPAQUE_A);
    merge_box(&m, 30, 40, 5, 5, 0, OPAQUE_B);
    ASSERT_TRUE(merge_same_pixels(&m.buf, 1.f, &removed));
    ASSERT_EQ(m.buf.cmd_count, 3u);
    ASSERT_EQ(m.rows[1][0], 9u);
    ASSERT_EQ(m.rows[1][1], 27u);
    ASSERT_EQ(m.rows[2][0], 39u);
    ASSERT_EQ(m.rows[2][1], 46u);

    /* A run of three with a repeated clip inside: one clip and one box stay */
    merge_buf_init(&m);
    iui_cmdbuf_rec_clip(0, 0, 64, 64, &m.buf);
    merge_box(&m, 0, 0, 8, 8, 0, OPAQUE_A);
    iui_cmdbuf_rec_clip(0, 0, 64, 64, &m.buf);
    merge_box(&m, 8, 0, 8, 8, 0, OPAQUE_A);
    merge_box(&m, 16, 0, 8, 8, 0, OPAQUE_A);
    ASSERT_TRUE(merge_same_pixels(&m.buf, 1.f, &removed));
    ASSERT_EQ(removed, 3u);
    ASSERT_EQ(m.buf.cmd_count, 2u);
    ASSERT_EQ(m.buf.cmds[1].u.box.rect.width, 24.f);
    PASS();
}

/* What must not merge stays as recorded, and draws the same */
static void test_cmdbuf_merge_refused(void)
{
    TEST(cmdbuf_merge_refused);
    for (int c = 0; c < 10; c++) {
        merge_buf_t m;
        uint32_t removed = 99;
        merge_buf_init(&m);
        uint32_t expected;
        switch (c) {
        case 0: /* translucent boxes that overlap blend twice where they do */
            merge_box(&m, 0, 0, 10, 10, 0, TRANSLUCENT);
            merge_box(&m, 5, 0, 10, 10, 0, TRANSLUCENT);
            expected = 2;
            break;
        case 1: /* translucent and touching: not opaque */
            merge_box(&m, 0, 0, 10, 10, 0, TRANSLUCENT);
            merge_box(&m, 10, 0, 10, 10, 0, TRANSLUCENT);
            expected = 2;
            break;
        case 2: /* opaque, overlapping: not edge to edge */
            merge_box(&m, 0, 0, 10, 10, 0, OPAQUE_A);
            merge_box(&m, 5, 0, 10, 10, 0, OPAQUE_A);
            expected = 2;
            break;
        case 3: /* rounded corners */
            merge_box(&m, 0, 0, 10, 10, 4, OPAQUE_A);
            merge_box(&m, 10, 0, 10, 10, 4, OPAQUE_A);
            expected = 2;
            break;
        case 4: /* one rounded */
            merge_box(&m, 0, 0, 10, 10, 0, OPAQUE_A);
            merge_box(&m, 10, 0, 10, 10, 3, OPAQUE_A);
            expected = 2;
            break;
        case 5: /* another color */
            merge_box(&m, 0, 0, 10, 10, 0, OPAQUE_A);
            merge_box(&m, 10, 0, 10, 10, 0, OPAQUE_B);
            expected = 2;
            break;
        case 6: /* a clip change between */
            iui_cmdbuf_rec_clip(0, 0, 64, 64, &m.buf);
            merge_box(&m, 0, 0, 10, 10, 0, OPAQUE_A);
            iui_cmdbuf_rec_clip(0, 0, 15, 64, &m.buf);
            merge_box(&m, 10, 0, 10, 10, 0, OPAQUE_A);
            expected = 4;
            break;
        case 7: /* a gap, and a different extent */
            merge_box(&m, 0, 0, 10, 10, 0, OPAQUE_A);
            merge_box(&m, 11, 0, 10, 10, 0, OPAQUE_A);
            merge_box(&m, 21, 0, 10, 9, 0, OPAQUE_A);
            expected = 3;
            break;
        case 8: /* an edge that is not a whole number */
            merge_box(&m, 0, 0, 10.5f, 10, 0, OPAQUE_A);
            merge_box(&m, 10.5f, 0, 10, 10, 0, OPAQUE_A);
            expected = 2;
            break;
        default: /* another command between the boxes */
            merge_box(&m, 0, 0, 10, 10, 0, OPAQUE_A);
            iui_cmdbuf_rec_line(0, 0, 20, 20, 2, OPAQUE_B, &m.buf);
            merge_box(&m, 10, 0, 10, 10, 0, OPAQUE_A);
            expected = 3;
            break;
        }
        uint32_t count = m.buf.cmd_count;
        bool same = merge_same_pixels(&m.buf, 1.f, &removed);
        if (!same || removed != 0 || m.buf.cmd_count != count ||
            count != expected) {
            printf("  [case %d] same=%d removed=%u count %u -> %u (want %u)\n",
                   c, same, removed, count, m.buf.cmd_count, expected);
            FAIL("a box was merged that must not be");
            return;
        }
    }
    PASS();
}

/* Random runs of abutting boxes, at scales that are not powers of two: the
 * merge either refuses or draws the same bytes
 */
static void test_cmdbuf_merge_scales(void)
{
    TEST(cmdbuf_merge_scales);
    static const float scales[] = {1.f,  1.5f, 2.f,   0.3333f,
                                   0.1f, 1.7f, 0.75f, 3.f};
    uint32_t seed = 12345u, merged_total = 0;
    for (size_t si = 0; si < sizeof(scales) / sizeof(scales[0]); si++) {
        for (int round = 0; round < 40; round++) {
            merge_buf_t m;
            merge_buf_init(&m);
            float x = 0, y = 0;
            for (int i = 0; i < 6; i++) {
                seed = seed * 1664525u + 1013904223u;
                float w = (float) (1 + (seed >> 24) % 9);
                seed = seed * 1664525u + 1013904223u;
                bool down = (seed >> 24) % 5 == 0;
                seed = seed * 1664525u + 1013904223u;
                uint32_t color = ((seed >> 24) & 3) ? OPAQUE_A : OPAQUE_B;
                merge_box(&m, x, y, w, 7, 0, color);
                if (down) {
                    x = 0;
                    y += 7;
                } else {
                    x += w;
                }
            }
            uint32_t removed;
            if (!merge_same_pixels(&m.buf, scales[si], &removed)) {
                printf("  [scale %g round %d]\n", (double) scales[si], round);
                FAIL("merged frame differs from the recorded frame");
                return;
            }
            merged_total += removed;
        }
    }
    ASSERT_TRUE(merged_total > 0);

    /* Where the far edge sits on a pixel boundary only by rounding, as at a
     * scale of 0.1, the result may not depend on the compiler's contraction:
     * either the pair is left alone or the bytes agree
     */
    merge_buf_t m;
    uint32_t removed;
    merge_buf_init(&m);
    merge_box(&m, 0, 0, 4, 10, 0, OPAQUE_A);
    merge_box(&m, 4, 0, 26, 10, 0, OPAQUE_A);
    ASSERT_TRUE(merge_same_pixels(&m.buf, 0.1f, &removed));
    PASS();
}

/* Every benchmark scene in both pixel formats: the merged frame draws the bytes
 * of the frame as recorded
 */
static void test_cmdbuf_merge_scenes(void)
{
    TEST(cmdbuf_merge_scenes);
    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    bench_scenes_init();
    for (size_t f = 0; f < 2; f++) {
        for (size_t i = 0; i < bench_scene_count(); i++) {
            const bench_scene_t *sc = bench_scene_at(i);
            iui_sw_surface_t a = {0}, b = {0};
            ASSERT_TRUE(iui_sw_surface_resize_format(
                &a, BENCH_SCREEN_W, BENCH_SCREEN_H, 1.f, formats[f]));
            ASSERT_TRUE(iui_sw_surface_resize_format(
                &b, BENCH_SCREEN_W, BENCH_SCREEN_H, 1.f, formats[f]));
            iui_renderer_t ar, br;
            iui_vector_t av, bv;
            iui_sw_surface_bind(&a, &ar, &av);
            iui_sw_surface_bind(&b, &br, &bv);
            cb_storage_t st;
            ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                        CB_TEST_TEXT));
            iui_cmdbuf_wrap(&st.buf, &ar, &av);
            void *buf;
            iui_context *ui = test_make_ctx(
                &buf, &(iui_config_t) {.renderer = st.buf.renderer,
                                       .vector = st.buf.vector_ops});
            ASSERT_NOT_NULL(ui);
            iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
            ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));
            sc->fn(ui, 0);
            uint32_t before = st.buf.cmd_count;
            iui_sw_surface_begin(&a, 0xFFFEF7FFu);
            bool ok = iui_cmdbuf_replay(&st.buf, &ar, &av);
            uint32_t removed = iui_cmdbuf_merge_boxes(&st.buf, 1.f);
            iui_sw_surface_begin(&b, 0xFFFEF7FFu);
            ok = iui_cmdbuf_replay(&st.buf, &br, &bv) && ok;
            size_t size = (size_t) iui_sw_surface_pitch(&a) * (size_t) a.height;
            bool same = memcmp(a.pixels, b.pixels, size) == 0;
            if (g_verbose && f == 0)
                printf("\n    %-9s %6u cmds, %5u merged away", sc->name, before,
                       removed);
            free(buf);
            cb_storage_close(&st);
            iui_sw_surface_free(&a);
            iui_sw_surface_free(&b);

            /* The tiled scene is made of boxes that touch: the pass finds them
             * (128 boxes fold into 16, one per row)
             */
            bool tiles_folded =
                strcmp(sc->name, "tiles") != 0 || removed == 112;
            if (!ok || !same || !tiles_folded || st.buf.dropped_total != 0 ||
                st.buf.cmd_count != before - removed) {
                printf("  [scene %s format %d] ok=%d same=%d\n", sc->name,
                       (int) formats[f], ok, same);
                FAIL("merged frame differs from the recorded frame");
                return;
            }
        }
    }
    PASS();
}

/* Raw pixels of a surface: the band rows, stride_bytes apart */
typedef struct {
    iui_sw_surface_t *s;
    uint8_t *frame; /* assembled screen, the same stride as the surface */
    size_t stride;
    uint32_t bg;
} band_sink_t;

static bool band_begin(int y0, int rows, void *user)
{
    band_sink_t *k = (band_sink_t *) user;
    if (!iui_sw_surface_set_band(k->s, y0, rows))
        return false;
    iui_sw_surface_begin(k->s, k->bg);
    return true;
}

static bool band_done(int y0, int rows, void *user)
{
    band_sink_t *k = (band_sink_t *) user;
    memcpy(k->frame + (size_t) y0 * k->stride, k->s->pixels,
           (size_t) rows * k->stride);
    return true;
}

#define BAND_FRAMES 2u

/* Every scene in ARGB8888 and RGB565: the frame recorded once and replayed band
 * by band, for band heights that divide the screen, that leave a short last
 * band, that are one row and that cover it all, is the same byte for byte as
 * the frame drawn straight into a full framebuffer. The UI runs once per frame
 * whatever the band height.
 */
static void band_equality(bool extents)
{
    TEST(band_raster_equality);
    uint64_t walked = 0,
             reached = 0; /* commands per 20-row band, with extents */
    static const int heights[] = {1, 7, 20, 64, 333, 799, BENCH_SCREEN_H};
    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    const uint32_t bg = iui_make_color(40, 44, 52, 255);
    bench_scenes_init();
    for (size_t f = 0; f < sizeof(formats) / sizeof(formats[0]); f++) {
        for (size_t i = 0; i < bench_scene_count(); i++) {
            const bench_scene_t *sc = bench_scene_at(i);
            iui_sw_surface_t full = {0}, part = {0};
            ASSERT_TRUE(iui_sw_surface_resize_format(
                &full, BENCH_SCREEN_W, BENCH_SCREEN_H, 1.f, formats[f]));
            iui_renderer_t dr = {0}, br = {0};
            iui_vector_t dv = {0}, bv = {0};
            iui_sw_surface_bind(&full, &dr, &dv);
            iui_sw_surface_bind(&part, &br, &bv);
            size_t bytes = iui_raster_buffer_bytes(BENCH_SCREEN_H,
                                                   full.raster.stride_bytes);
            uint8_t *frame = calloc(1, bytes);
            cb_storage_t st;
            ASSERT_NOT_NULL(frame);
            ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                        CB_TEST_TEXT));
            iui_cmdbuf_wrap(&st.buf, &br, &bv);
            if (extents)
                iui_cmdbuf_set_extents(&st.buf, st.rows, 1.f);
            void *b1, *b2;
            iui_context *u1 = test_make_ctx(
                &b1, &(iui_config_t) {.renderer = dr, .vector = &dv});
            iui_context *u2 = test_make_ctx(
                &b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                      .vector = st.buf.vector_ops});
            ASSERT_NOT_NULL(u1);
            ASSERT_NOT_NULL(u2);
            iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
            ASSERT_TRUE(iui_set_renderer_ext(u2, &ext));

            bool same = true, status_ok = true, replay_ok = true;
            int bad_height = 0;
            for (unsigned frame_no = 0; frame_no < BAND_FRAMES && same;
                 frame_no++) {
                iui_sw_surface_begin(&full, bg);
                sc->fn(u1, frame_no);
                iui_cmdbuf_reset(&st.buf);
                sc->fn(u2, frame_no);
                status_ok = status_ok && iui_get_status(u2) == IUI_OK;
                for (size_t h = 0;
                     h < sizeof(heights) / sizeof(heights[0]) && same; h++) {
                    ASSERT_TRUE(iui_sw_surface_resize_band_format(
                        &part, BENCH_SCREEN_W, BENCH_SCREEN_H, heights[h], 1.f,
                        formats[f]));
                    ASSERT_EQ(part.raster.stride_bytes,
                              full.raster.stride_bytes);
                    memset(frame, 0xA5, bytes);
                    band_sink_t sink = {&part, frame, full.raster.stride_bytes,
                                        bg};
                    replay_ok = iui_cmdbuf_replay_bands(
                                    &st.buf, &br, &bv, BENCH_SCREEN_H,
                                    heights[h], band_begin, band_done, &sink) &&
                                replay_ok;
                    same = memcmp(full.pixels, frame, bytes) == 0;
                    bad_height = same ? 0 : heights[h];
                    if (extents && heights[h] == 20 && frame_no == 0) {
                        for (int y0 = 0; y0 < BENCH_SCREEN_H; y0 += 20)
                            for (uint32_t c = 0; c < st.buf.cmd_count; c++) {
                                walked++;
                                reached +=
                                    iui_cmdbuf_reaches(&st.buf, c, y0, 20);
                            }
                    }
                }
            }
            free(b1);
            free(b2);
            cb_storage_close(&st);
            free(frame);
            iui_sw_surface_free(&full);
            iui_sw_surface_free(&part);
            if (!same || !status_ok || !replay_ok) {
                printf(
                    "  [scene %s format %d] same=%d (band %d) status=%d "
                    "replay=%d\n",
                    sc->name, (int) formats[f], same, bad_height, status_ok,
                    replay_ok);
                FAIL("banded frame differs from full frame");
                return;
            }
        }
    }
    if (extents) {
        if (g_verbose)
            printf("\n    20-row bands walk %llu of %llu commands",
                   (unsigned long long) reached, (unsigned long long) walked);
        /* The extents cut the work: a band walks a fraction of the frame */
        ASSERT_TRUE(reached * 4 < walked);
    }
    PASS();
}

static void test_band_raster_equality(void)
{
    band_equality(false);
}

/* The same with row extents: the bands skip commands that cannot reach them and
 * the bytes are those of the full frame
 */
static void test_band_extents_equality(void)
{
    band_equality(true);
}

/* Random boxes, lines, circles, arcs, paths and clips, at scales that are not
 * all 1: a band replay that skips by extent draws the bytes of the full replay
 */
static uint32_t rnd(uint32_t *seed, uint32_t n)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (*seed >> 16) % n;
}

static void test_band_extents_random(void)
{
    TEST(band_extents_random);
    static const float scales[] = {1.f, 1.5f, 2.f, 0.5f, 0.3f};
    static const int heights[] = {1, 5, 16, 33};
    enum { W = 72, H = 96 };
    const uint32_t bg = iui_make_color(40, 44, 52, 255);
    uint32_t seed = 99u;
    for (size_t si = 0; si < sizeof(scales) / sizeof(scales[0]); si++) {
        float sc = scales[si];
        float lw = (float) W / sc, lh = (float) H / sc; /* logical size */
        for (int round = 0; round < 25; round++) {
            iui_sw_surface_t full = {0}, part = {0};
            ASSERT_TRUE(iui_sw_surface_resize_format(&full, W, H, sc,
                                                     IUI_PIXEL_ARGB8888));
            iui_renderer_t fr, pr;
            iui_vector_t fv, pv;
            iui_sw_surface_bind(&full, &fr, &fv);
            iui_sw_surface_bind(&part, &pr, &pv);
            cb_storage_t st;
            ASSERT_TRUE(cb_storage_open(&st, 256, 16, 16));
            iui_cmdbuf_wrap(&st.buf, &pr, &pv);
            iui_cmdbuf_set_extents(&st.buf, st.rows, sc);
            iui_cmdbuf_t *cb = &st.buf;
            for (int n = 0; n < 40; n++) {
                float x = (float) (rnd(&seed, (1000))) / 1000.f * lw * 1.2f -
                          lw * .1f;
                float y = (float) (rnd(&seed, (1000))) / 1000.f * lh * 1.2f -
                          lh * .1f;
                float w = 1.f + (float) rnd(&seed, (40)) / 4.f / sc;
                float h = 1.f + (float) rnd(&seed, (40)) / 4.f / sc;
                uint32_t color = iui_make_color((uint8_t) rnd(&seed, (256)),
                                                (uint8_t) rnd(&seed, (256)), 90,
                                                rnd(&seed, (3)) ? 255 : 128);
                switch (rnd(&seed, (7))) {
                case 0:
                    iui_cmdbuf_rec_box((iui_rect_t) {x, y, w, h},
                                       rnd(&seed, (2)) ? 0.f : 3.f, color, cb);
                    break;
                case 1:
                    iui_cmdbuf_rec_line(x, y, x + w, y + h - 3.f / sc,
                                        1.f + (float) rnd(&seed, (4)), color,
                                        cb);
                    break;
                case 2:
                    iui_cmdbuf_rec_circle(x, y, 1.f + w / 2, color,
                                          rnd(&seed, (2)) ? 0u : 0xFF00FF00u,
                                          1.5f, cb);
                    break;
                case 3:
                    iui_cmdbuf_rec_arc(x, y, 2.f + w / 2, 0.f, 4.f, 2.f, color,
                                       cb);
                    break;
                case 4:
                    iui_cmdbuf_rec_move(x, y, cb);
                    iui_cmdbuf_rec_path_line(x + w, y + h, cb);
                    iui_cmdbuf_rec_curve(x, y + h, x - w, y, x + w, y - h, cb);
                    iui_cmdbuf_rec_stroke(1.f + (float) rnd(&seed, (3)), color,
                                          cb);
                    break;
                case 5: {
                    uint16_t y0 = (uint16_t) rnd(&seed, ((unsigned) lh));
                    iui_cmdbuf_rec_clip(
                        0, y0, (uint16_t) lw,
                        (uint16_t) (y0 + 1 + rnd(&seed, ((unsigned) lh))), cb);
                    break;
                }
                default:
                    iui_cmdbuf_rec_clip(0, 0, UINT16_MAX, UINT16_MAX, cb);
                    break;
                }
            }
            ASSERT_EQ(cb->dropped_total, 0u);
            iui_sw_surface_begin(&full, bg);
            ASSERT_TRUE(iui_cmdbuf_replay(cb, &fr, &fv));
            size_t bytes = iui_raster_buffer_bytes(H, full.raster.stride_bytes);
            uint8_t *frame = calloc(1, bytes);
            ASSERT_NOT_NULL(frame);
            bool same = true;
            for (size_t h = 0; h < sizeof(heights) / sizeof(heights[0]) && same;
                 h++) {
                ASSERT_TRUE(iui_sw_surface_resize_band_format(
                    &part, W, H, heights[h], sc, IUI_PIXEL_ARGB8888));
                memset(frame, 0xA5, bytes);
                band_sink_t sink = {&part, frame, full.raster.stride_bytes, bg};
                ASSERT_TRUE(iui_cmdbuf_replay_bands(
                    cb, &pr, &pv, H, heights[h], band_begin, band_done, &sink));
                same = memcmp(full.pixels, frame, bytes) == 0;
            }
            free(frame);
            cb_storage_close(&st);
            iui_sw_surface_free(&full);
            iui_sw_surface_free(&part);
            if (!same) {
                printf("  [scale %g round %d]\n", (double) sc, round);
                FAIL("skipped band replay differs from the full replay");
                return;
            }
        }
    }
    PASS();
}

/* A frame with text at two styled sizes (the type scale sets the font height
 * per call), in a window that scrolls nothing
 */
static void scene_two_sizes(iui_context *ctx, unsigned frame)
{
    (void) frame;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "sizes", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);
    for (int i = 0; i < 6; i++) {
        iui_text_styled(ctx, IUI_TEXT_TITLE_LARGE, IUI_ALIGN_LEFT,
                        "Headline %d (g, j, y) ~ \xc3\xa9", i);
        iui_text_styled(ctx, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_RIGHT,
                        "Small print %d.5 %% of 100", i);
        iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT, "");
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* The commands and bytes one scene records per frame, in the peak of three
 * frames, with or without the vector text extension
 */
typedef struct {
    uint32_t commands, text_bytes, dropped;
    size_t bytes;
    bool clean;
} text_stats_t;

static bool text_scene_stats(const bench_scene_t *sc,
                             bool hook,
                             uint32_t commands,
                             uint32_t clips,
                             uint32_t text,
                             text_stats_t *out)
{
    iui_sw_surface_t surf = {0}; /* no pixels: recording only */
    iui_renderer_t real;
    iui_vector_t vec;
    iui_sw_surface_bind(&surf, &real, &vec);
    cb_storage_t st;
    if (!cb_storage_open(&st, commands, clips, text))
        return false;
    iui_cmdbuf_wrap(&st.buf, &real, &vec);
    void *mem;
    iui_context *ui =
        test_make_ctx(&mem, &(iui_config_t) {.renderer = st.buf.renderer,
                                             .vector = st.buf.vector_ops});
    bool ok = ui != NULL;
    if (ok && hook) {
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        ok = iui_set_renderer_ext(ui, &ext);
    }
    for (unsigned frame = 0; ok && frame < CB_FRAMES; frame++) {
        iui_cmdbuf_reset(&st.buf);
        sc->fn(ui, frame);
    }
    if (ok) {
        out->commands = st.buf.cmd_peak;
        out->text_bytes = st.buf.text_peak;
        out->dropped = st.buf.dropped_total;
        out->bytes = iui_cmdbuf_peak_bytes(&st.buf);
        out->clean = st.buf.dropped_total == 0 &&
                     (!hook || iui_get_status(ui) == IUI_OK);
    }
    free(mem);
    cb_storage_close(&st);
    return ok;
}

/* One scene, drawn directly, replayed whole and replayed band by band from a
 * frame that recorded its vector text as strings: the three framebuffers are
 * the same byte for byte
 */
static bool text_scene_equal(bench_scene_fn fn,
                             iui_pixel_format_t format,
                             int band_rows,
                             bool extents)
{
    const uint32_t bg = iui_make_color(40, 44, 52, 255);
    iui_sw_surface_t direct = {0}, full = {0}, part = {0};
    iui_renderer_t dr, fr, pr;
    iui_vector_t dv, fv, pv;
    bool ok =
        iui_sw_surface_resize_format(&direct, BENCH_SCREEN_W, BENCH_SCREEN_H,
                                     1.f, format) &&
        iui_sw_surface_resize_format(&full, BENCH_SCREEN_W, BENCH_SCREEN_H, 1.f,
                                     format) &&
        iui_sw_surface_resize_band_format(&part, BENCH_SCREEN_W, BENCH_SCREEN_H,
                                          band_rows, 1.f, format);
    if (!ok)
        return false;
    iui_sw_surface_bind(&direct, &dr, &dv);
    iui_sw_surface_bind(&full, &fr, &fv);
    iui_sw_surface_bind(&part, &pr, &pv);
    size_t bytes =
        iui_raster_buffer_bytes(BENCH_SCREEN_H, direct.raster.stride_bytes);
    uint8_t *frame = calloc(1, bytes);
    cb_storage_t st;
    ok = frame &&
         cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS, CB_TEST_TEXT);
    void *b1 = NULL, *b2 = NULL;
    if (ok) {
        iui_cmdbuf_wrap(&st.buf, &pr, &pv);
        if (extents)
            iui_cmdbuf_set_extents(&st.buf, st.rows, 1.f);
        iui_context *u1 =
            test_make_ctx(&b1, &(iui_config_t) {.renderer = dr, .vector = &dv});
        iui_context *u2 =
            test_make_ctx(&b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                                .vector = st.buf.vector_ops});
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        ok = u1 && u2 && iui_set_renderer_ext(u2, &ext);
        for (unsigned k = 0; ok && k < 2; k++) {
            iui_sw_surface_begin(&direct, bg);
            fn(u1, k);
            iui_cmdbuf_reset(&st.buf);
            fn(u2, k);
            iui_sw_surface_begin(&full, bg);
            band_sink_t sink = {&part, frame, direct.raster.stride_bytes, bg};
            memset(frame, 0xA5, bytes);
            ok = st.buf.dropped_total == 0 && iui_get_status(u2) == IUI_OK &&
                 iui_cmdbuf_replay(&st.buf, &fr, &fv) &&
                 iui_cmdbuf_replay_bands(&st.buf, &pr, &pv, BENCH_SCREEN_H,
                                         band_rows, band_begin, band_done,
                                         &sink) &&
                 !memcmp(direct.pixels, full.pixels, bytes) &&
                 !memcmp(direct.pixels, frame, bytes);
        }
        cb_storage_close(&st);
    }
    free(b1);
    free(b2);
    free(frame);
    iui_sw_surface_free(&direct);
    iui_sw_surface_free(&full);
    iui_sw_surface_free(&part);
    return ok;
}

/* Vector text recorded as strings: a scene needs about a command a text, not
 * one a glyph stroke, so the table scene (80 values) fits the default command
 * table without a drop; and it draws what the direct frame does, whole or band
 * by band, at two styled sizes and in both pixel formats
 */
static void test_cmdbuf_text_scenes(void)
{
    TEST(cmdbuf_text_scenes);
    bench_scenes_init();
    const bench_scene_t *table = NULL;
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        static const char *const shown[] = {"dialog", "dashboard", "table"};
        text_stats_t before, after;
        bool listed = false;
        for (size_t n = 0; n < sizeof(shown) / sizeof(shown[0]); n++)
            listed = listed || !strcmp(sc->name, shown[n]);
        if (!strcmp(sc->name, "table"))
            table = sc;
        if (!listed)
            continue;
        ASSERT_TRUE(text_scene_stats(sc, false, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                     CB_TEST_TEXT, &before));
        ASSERT_TRUE(text_scene_stats(sc, true, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                     CB_TEST_TEXT, &after));
        ASSERT_TRUE(before.clean && after.clean);
        ASSERT_TRUE(after.commands < before.commands);
        if (g_verbose)
            printf(
                "\n    %-9s %5u -> %4u commands, %7zu -> %6zu B (%u text "
                "bytes)",
                sc->name, before.commands, after.commands, before.bytes,
                after.bytes, after.text_bytes);
    }
    ASSERT_NOT_NULL(table);

    /* The table scene with the default tables: no drop, in the command table */
    text_stats_t def, plain;
    ASSERT_TRUE(text_scene_stats(table, true, IUI_CMD_BUF_COMMANDS,
                                 IUI_CMD_BUF_CLIPS, IUI_CMD_BUF_TEXT_BYTES,
                                 &def));
    ASSERT_TRUE(def.clean);
    ASSERT_EQ(def.dropped, 0u);
    ASSERT_TRUE(def.commands <= IUI_CMD_BUF_COMMANDS);
    /* ... which glyph paths would not have fitted */
    ASSERT_TRUE(text_scene_stats(table, false, IUI_CMD_BUF_COMMANDS,
                                 IUI_CMD_BUF_CLIPS, IUI_CMD_BUF_TEXT_BYTES,
                                 &plain));
    ASSERT_TRUE(plain.dropped > 0);

    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    static const int bands[] = {20, 333};
    for (size_t f = 0; f < 2; f++)
        for (size_t b = 0; b < 2; b++) {
            ASSERT_TRUE(
                text_scene_equal(scene_two_sizes, formats[f], bands[b], true));
            ASSERT_TRUE(
                text_scene_equal(table->fn, formats[f], bands[b], b == 0));
        }
    PASS();
}

/* What the extents say for the awkward recordings: a box inside a path keeps
 * its own rows, a path left open reaches every row, a path that did not fit
 * takes back the clip it set, and a coordinate too large for single precision
 * reaches the clip
 */
static void test_cmdbuf_extent_edges(void)
{
    TEST(cmdbuf_extent_edges);
    static iui_cmd_t cmds[4];
    static iui_cmd_clip_t clips[4];
    static char text[8];
    static uint16_t rows[4][2];
    iui_cmdbuf_t buf;
    iui_renderer_t none = {0};
    iui_vector_t vec = {0};

    iui_cmdbuf_init(&buf, cmds, 4, clips, 4, text, sizeof(text));
    iui_cmdbuf_wrap(&buf, &none, &vec);
    iui_cmdbuf_set_extents(&buf, rows, 1.f);
    iui_cmdbuf_rec_move(0, 0, &buf);
    iui_cmdbuf_rec_box((iui_rect_t) {0, 50, 5, 5}, 0.f, 0xFF000000u, &buf);
    iui_cmdbuf_rec_path_line(8, 10, &buf);
    iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &buf);
    ASSERT_EQ(buf.cmd_count, 4u);
    ASSERT_EQ(rows[1][0], 49u); /* the box, not the path */
    ASSERT_EQ(rows[1][1], 56u);
    ASSERT_EQ(rows[0][0], 0u); /* the path: its points and the stroke width */
    ASSERT_EQ(rows[0][1], 14u);
    ASSERT_EQ(rows[3][1], 14u);

    /* An open path has not been measured: every row */
    iui_cmdbuf_reset(&buf);
    iui_cmdbuf_rec_move(0, 0, &buf);
    iui_cmdbuf_rec_path_line(8, 10, &buf);
    ASSERT_EQ(rows[1][0], 0u);
    ASSERT_EQ(rows[1][1], (unsigned) UINT16_MAX);

    /* A path that overflows is taken back with the clip it set */
    iui_cmdbuf_reset(&buf);
    iui_cmdbuf_rec_move(0, 0, &buf);
    iui_cmdbuf_rec_clip(0, 20, 10, 30, &buf);
    iui_cmdbuf_rec_path_line(8, 10, &buf);
    iui_cmdbuf_rec_path_line(9, 10, &buf);
    iui_cmdbuf_rec_curve(0, 0, 1, 1, 2, 2, &buf); /* the fifth: no room */
    ASSERT_EQ(buf.cmd_count, 0u);
    iui_cmdbuf_rec_box((iui_rect_t) {0, 100, 5, 5}, 0.f, 0xFF000000u, &buf);
    ASSERT_EQ(buf.cmd_count, 1u);
    ASSERT_EQ(rows[0][0], 99u);
    ASSERT_EQ(rows[0][1], 106u);

    /* Coordinates too large to place an edge: the whole clip */
    iui_cmdbuf_reset(&buf);
    iui_cmdbuf_rec_box((iui_rect_t) {0, -1e9f, 5, 1000000128.f}, 0.f,
                       0xFF000000u, &buf);
    ASSERT_EQ(rows[0][0], 0u);
    ASSERT_EQ(rows[0][1], (unsigned) UINT16_MAX);
    PASS();
}

/* A recorded vector text reaches every row its glyphs do. tests/vtext-scale.c
 * makes the same check with another font scale.
 */
static void test_cmdbuf_vtext_bound(void)
{
    TEST(cmdbuf_vtext_bound);
    ASSERT_TRUE(vtext_bound_holds());
    PASS();
}

/* Two limits of the row extents. A stroked path reaches its control points
 * widened by the stroke width and a pixel: the rasterizer draws no miter past
 * that, so the tip of a sharp corner stays inside the extent (the band replay
 * of a spike, whose miter would reach far beyond the stroke width, is the full
 * replay byte for byte, so no miter is drawn). A text reaches the whole clip it
 * was recorded under, whatever its size and its x: it is never culled on its
 * own extent, and a text wider than its clip is cut by the clip, not by the
 * extent.
 */
static void test_cmdbuf_extent_limits(void)
{
    TEST(cmdbuf_extent_limits);
    enum { W = 64, H = 96, BAND = 8 };
    const uint32_t bg = iui_make_color(40, 44, 52, 255);
    const float width = 4.f;
    iui_sw_surface_t full = {0}, part = {0};
    ASSERT_TRUE(
        iui_sw_surface_resize_format(&full, W, H, 1.f, IUI_PIXEL_ARGB8888));
    ASSERT_TRUE(iui_sw_surface_resize_band_format(&part, W, H, BAND, 1.f,
                                                  IUI_PIXEL_ARGB8888));
    iui_renderer_t fr, pr;
    iui_vector_t fv, pv;
    iui_sw_surface_bind(&full, &fr, &fv);
    iui_sw_surface_bind(&part, &pr, &pv);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 64, 8, 64));
    iui_cmdbuf_t *cb = &st.buf;
    iui_cmdbuf_wrap(cb, &pr, &pv);
    iui_cmdbuf_set_extents(cb, st.rows, 1.f);

    /* A spike: two long edges meeting at a very sharp angle, tip at row 80; a
     * miter would run tens of rows past it
     */
    iui_cmdbuf_rec_move(28.f, 10.f, cb);
    iui_cmdbuf_rec_path_line(32.f, 80.f, cb);
    iui_cmdbuf_rec_path_line(36.f, 10.f, cb);
    iui_cmdbuf_rec_stroke(width, 0xFFFFCC33u, cb);
    ASSERT_EQ(cb->cmd_count, 4u);
    /* Extents: the points' rows widened by width + 1, and a row each way */
    ASSERT_EQ(st.rows[0][0], 4u);
    ASSERT_EQ(st.rows[0][1], 86u);
    ASSERT_EQ(st.rows[3][0], 4u);
    ASSERT_EQ(st.rows[3][1], 86u);

    iui_sw_surface_begin(&full, bg);
    ASSERT_TRUE(iui_cmdbuf_replay(cb, &fr, &fv));
    size_t bytes = iui_raster_buffer_bytes(H, full.raster.stride_bytes);
    uint8_t *frame = calloc(1, bytes);
    ASSERT_NOT_NULL(frame);
    band_sink_t sink = {&part, frame, full.raster.stride_bytes, bg};
    ASSERT_TRUE(iui_cmdbuf_replay_bands(cb, &pr, &pv, H, BAND, band_begin,
                                        band_done, &sink));
    bool same = memcmp(full.pixels, frame, bytes) == 0;
    free(frame);
    iui_sw_surface_free(&full);
    iui_sw_surface_free(&part);
    ASSERT_TRUE(same);

    /* Text: rows of its clip, whatever it says and wherever it starts */
    iui_cmdbuf_reset(cb);
    iui_cmdbuf_rec_clip(0, 20, 10, 30, cb);
    iui_cmdbuf_rec_text(500.f, 25.f, "a text much wider than its clip",
                        0xFF000000u, cb);
    ASSERT_EQ(cb->cmd_count, 2u);
    ASSERT_EQ(st.rows[1][0], 20u);
    ASSERT_EQ(st.rows[1][1], 30u);
    ASSERT_TRUE(iui_cmdbuf_reaches(cb, 1, 24, 2));
    ASSERT_FALSE(iui_cmdbuf_reaches(cb, 1, 60, 8));
    cb_storage_close(&st);
    PASS();
}

/* Bands that cover no rows or a bad target stop the replay */
static bool band_refuse(int y0, int rows, void *user)
{
    (void) rows;
    (*(int *) user)++;
    return y0 < 20;
}

static void test_band_replay_stops(void)
{
    TEST(band_replay_stops);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 8, 2, 8));
    iui_renderer_t rr = {0};
    iui_cmdbuf_wrap(&st.buf, &rr, NULL);
    int calls = 0;
    ASSERT_FALSE(
        iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 0, 10, NULL, NULL, NULL));
    ASSERT_FALSE(
        iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 100, 0, NULL, NULL, NULL));
    ASSERT_TRUE(
        iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 25, 10, NULL, NULL, NULL));
    /* bands at 0, 10, 20: the third is refused, the fourth never asked */
    ASSERT_FALSE(iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 100, 10,
                                         band_refuse, NULL, &calls));
    ASSERT_EQ(calls, 3);
    cb_storage_close(&st);
    PASS();
}

/* The settings fixture at 320x240 with the bitmap font is a few dozen commands
 * (one per string); with the vector font it is thousands and does not fit the
 * 12 KiB of command storage of the Cortex-M4 port. The context is sized for the
 * test configuration, so only the command counts are checked.
 */
static void test_fixture_settings_command_storage(void)
{
    TEST(fixture_settings_command_storage);
    iui_sw_surface_t s = {0}; /* no pixels: recording only */
    iui_renderer_t real;
    iui_vector_t vec;
    iui_sw_surface_bind(&s, &real, &vec);

    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 8192, 64, 8192));
    void *buffer;
    iui_context *ui;

    /* Vector text without the extension: one command per glyph stroke */
    iui_cmdbuf_wrap(&st.buf, &real, &vec);
    ui = test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                                 .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    fixture_settings_frame(ui, 320.f, 240.f);
    ASSERT_TRUE(st.buf.cmd_count * sizeof(iui_cmd_t) > 12288);
    free(buffer);

    /* Vector text with it: one command per string, so the frame fits */
    iui_cmdbuf_init(&st.buf, st.cmds, 8192, st.clips, 64, st.text, 8192);
    iui_cmdbuf_wrap(&st.buf, &real, &vec);
    ui = test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                                 .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t vext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &vext));
    fixture_settings_frame(ui, 320.f, 240.f);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    ASSERT_TRUE(st.buf.cmd_count > 0);
    ASSERT_TRUE(iui_cmdbuf_bytes(st.buf.cmd_count, st.buf.clip_count,
                                 st.buf.text_len) < 12288);
    free(buffer);

    /* Bitmap text: one command per string */
    iui_sw_bind_font5x7(&real);
    iui_cmdbuf_init(&st.buf, st.cmds, 8192, st.clips, 64, st.text, 8192);
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    ui = test_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));
    fixture_settings_frame(ui, 320.f, 240.f);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    ASSERT_TRUE(st.buf.cmd_count > 0);
    ASSERT_TRUE(iui_cmdbuf_bytes(st.buf.cmd_count, st.buf.clip_count,
                                 st.buf.text_len) < 12288);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* Draw a curved clover, a star with concave notches, a self-crossing contour
 * and a translucent triangle, each filled, with a clip in force
 */
static void fill_shapes(const iui_vector_t *v, void *user)
{
    v->path_move(40.f, 10.f, user);
    v->path_curve(60.f, 0.f, 75.f, 20.f, 70.f, 40.f, user);
    v->path_curve(90.f, 45.f, 80.f, 70.f, 55.f, 65.f, user);
    v->path_curve(50.f, 90.f, 20.f, 80.f, 25.f, 55.f, user);
    v->path_curve(5.f, 45.f, 15.f, 15.f, 40.f, 10.f, user);
    v->path_fill(0xC0336699u, user);

    v->path_move(120.f, 10.f, user);
    for (int i = 1; i < 10; i++) {
        float a = (float) i * IUI_PI / 5.f - IUI_PI / 2.f;
        float r = i % 2 ? 14.f : 34.f;
        v->path_line(120.f + r * cosf(a), 45.f + r * sinf(a), user);
    }
    v->path_fill(0xFFCC5500u, user);

    /* Self-crossing: the winding of the middle is 2, and it is filled */
    v->path_move(10.f, 100.f, user);
    v->path_line(60.f, 100.f, user);
    v->path_line(60.f, 150.f, user);
    v->path_line(10.f, 150.f, user);
    v->path_line(10.f, 100.f, user);
    v->path_line(40.f, 120.f, user);
    v->path_line(90.f, 120.f, user);
    v->path_line(90.f, 170.f, user);
    v->path_line(40.f, 170.f, user);
    v->path_fill(0xFF22AA44u, user);

    v->path_move(100.f, 100.f, user);
    v->path_line(140.f, 104.f, user);
    v->path_line(120.f, 150.f, user);
    v->path_fill(0x80FFFFFFu, user); /* translucent, drawn over the rest */
}

/* A path fill recorded and replayed equals the fill drawn directly, byte for
 * byte, in both pixel formats
 */
static void test_cmdbuf_path_fill_equality(void)
{
    TEST(cmdbuf_path_fill_equality);
    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    for (size_t f = 0; f < 2; f++) {
        iui_sw_surface_t direct = {0}, replay = {0};
        ASSERT_TRUE(
            iui_sw_surface_resize_format(&direct, 160, 180, 1.5f, formats[f]));
        ASSERT_TRUE(
            iui_sw_surface_resize_format(&replay, 160, 180, 1.5f, formats[f]));
        iui_renderer_t dr = {0}, rr = {0};
        iui_vector_t dv = {0}, rv = {0};
        iui_sw_surface_bind(&direct, &dr, &dv);
        iui_sw_surface_bind(&replay, &rr, &rv);
        dv.path_fill = rv.path_fill =
            iui_sw_path_fill; /* a build may omit it */
        iui_sw_surface_begin(&direct, 0xFF101820u);
        iui_sw_surface_begin(&replay, 0xFF101820u);

        cb_storage_t st;
        ASSERT_TRUE(cb_storage_open(&st, 4096, 8, 16));
        iui_cmdbuf_wrap(&st.buf, &rr, &rv);
        ASSERT_NOT_NULL(st.buf.vector_data.path_fill);

        dr.set_clip_rect(0, 0, 150, 175, dr.user);
        fill_shapes(&dv, dr.user);
        st.buf.renderer.set_clip_rect(0, 0, 150, 175, st.buf.renderer.user);
        fill_shapes(st.buf.vector_ops, st.buf.renderer.user);
        ASSERT_TRUE(st.buf.cmd_count > 0);
        ASSERT_EQ(st.buf.dropped_total, 0);
        ASSERT_TRUE(iui_cmdbuf_replay(&st.buf, &rr, &rv));

        size_t bytes = iui_sw_surface_pitch(&direct) * 180;
        bool drew = memcmp(direct.pixels, replay.pixels, bytes) == 0;
        iui_sw_surface_t blank = {0};
        ASSERT_TRUE(
            iui_sw_surface_resize_format(&blank, 160, 180, 1.5f, formats[f]));
        iui_sw_surface_begin(&blank, 0xFF101820u);
        bool painted = memcmp(direct.pixels, blank.pixels, bytes) != 0;
        iui_sw_surface_free(&blank);
        cb_storage_close(&st);
        iui_sw_surface_free(&direct);
        iui_sw_surface_free(&replay);
        ASSERT_TRUE(drew);
        ASSERT_TRUE(painted);
    }

    /* A port without a fill is not given one: the recorder mirrors it */
    iui_cmdbuf_t cb;
    iui_cmdbuf_init(&cb, NULL, 0, NULL, 0, NULL, 0);
    iui_renderer_t bare = {.draw_box = log_box, .set_clip_rect = log_clip};
    iui_cmdbuf_wrap(&cb, &bare, &g_log_vector);
    ASSERT_TRUE(cb.vector_data.path_fill == NULL);
    PASS();
}

void run_cmdbuf_tests(void)
{
    SECTION_BEGIN("Command Buffer");
    test_cmdbuf_default_capacities();
    test_cmdbuf_raster_equality();
    test_cmdbuf_call_stream_equality();
    test_cmdbuf_replay_repeatable();
    test_cmdbuf_table_limits();
    test_cmdbuf_mirrors_capabilities();
    test_cmdbuf_path_fill_equality();
    test_cmdbuf_overflow_reaches_status();
    test_cmdbuf_memory_stats();
    test_cmdbuf_replay_range();
    test_cmdbuf_merge_adjacent();
    test_cmdbuf_merge_refused();
    test_cmdbuf_merge_scales();
    test_cmdbuf_merge_scenes();
    test_band_raster_equality();
    test_band_extents_equality();
    test_band_extents_random();
    test_cmdbuf_text_scenes();
    test_cmdbuf_extent_edges();
    test_cmdbuf_vtext_bound();
    test_cmdbuf_extent_limits();
    test_band_replay_stops();
    test_fixture_settings_command_storage();
    SECTION_END();
}

#endif
