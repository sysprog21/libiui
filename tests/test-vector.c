/*
 * Vector Primitives Tests
 *
 * Tests for line, circle, and arc drawing functions.
 */

#ifndef _WIN32
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "common.h"
#include "port-sw.h"

/* Vector Primitives Tests */

static void test_vector_primitives_available(void)
{
    TEST(vector_primitives_available);
    void *buffer = malloc(iui_min_memory_size());

    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ASSERT_TRUE(iui_has_vector_primitives(ctx));

    free(buffer);
    buffer = malloc(iui_min_memory_size());

    ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ASSERT_FALSE(iui_has_vector_primitives(ctx));

    free(buffer);
    PASS();
}

static void test_draw_line_with_primitives(void)
{
    TEST(draw_line_with_primitives);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);

    bool result = iui_draw_line(ctx, 0, 0, 100, 100, 2.0f, 0xFFFFFFFF);
    ASSERT_TRUE(result);
    ASSERT_EQ(g_draw_line_calls, 1);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_draw_line_without_primitives(void)
{
    TEST(draw_line_without_primitives);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);

    bool result = iui_draw_line(ctx, 0, 0, 100, 100, 2.0f, 0xFFFFFFFF);
    ASSERT_FALSE(result);
    ASSERT_EQ(g_draw_line_calls, 0);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_draw_circle(void)
{
    TEST(draw_circle);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);

    bool result = iui_draw_circle(ctx, 50, 50, 25, 0xFF0000FF, 0, 0);
    ASSERT_TRUE(result);

    result = iui_draw_circle(ctx, 100, 50, 25, 0, 0xFF00FF00, 2.0f);
    ASSERT_TRUE(result);

    result = iui_draw_circle(ctx, 150, 50, 25, 0xFF0000FF, 0xFF00FF00, 2.0f);
    ASSERT_TRUE(result);

    ASSERT_EQ(g_draw_circle_calls, 3);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_draw_arc(void)
{
    TEST(draw_arc);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);

    bool result = iui_draw_arc(ctx, 50, 50, 25, 0, 1.5708f, 2.0f, 0xFFFFFFFF);
    ASSERT_TRUE(result);

    result = iui_draw_arc(ctx, 100, 50, 25, 0, 6.28318f, 2.0f, 0xFFFFFFFF);
    ASSERT_TRUE(result);

    ASSERT_EQ(g_draw_arc_calls, 2);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_vector_primitives_edge_values(void)
{
    TEST(vector_primitives_edge_values);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);

    iui_draw_circle(ctx, 50, 50, 0, 0xFF0000FF, 0, 0);
    iui_draw_line(ctx, 0, 0, 100, 100, 0.0f, 0xFFFFFFFF);
    iui_draw_circle(ctx, 50, 50, -10.0f, 0xFF0000FF, 0, 0);
    iui_draw_arc(ctx, 50, 50, 25, 3.14159f, 0.0f, 2.0f, 0xFFFFFFFF);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* Arc angle robustness. Each case runs in a child under alarm() so a
 * non-terminating angle loop fails the suite rather than hanging it.
 */

#define ARC_DIM 64
#define ARC_GUARD 256 /* words of canary on each side of the framebuffer */
#define ARC_CANARY 0xA5A5A5A5u
#define ARC_TIMEOUT_SEC 1

enum { ARC_NOTHING, ARC_RING, ARC_ANY };

/* Draw one arc into a guarded framebuffer.
 *
 * Returns 0 if it behaved as @expect says and the guards are intact.
 */
static int arc_case_run(float start, float end, int expect)
{
    size_t n = (size_t) ARC_DIM * ARC_DIM;
    uint32_t *mem = malloc((n + 2 * ARC_GUARD) * sizeof(uint32_t));
    if (!mem)
        return 1;
    uint32_t *fb = mem + ARC_GUARD;
    for (size_t i = 0; i < n + 2 * ARC_GUARD; i++)
        mem[i] = ARC_CANARY;
    for (size_t i = 0; i < n; i++)
        fb[i] = 0;

    iui_raster_ctx_t r = {.framebuffer = fb,
                          .width = ARC_DIM,
                          .height = ARC_DIM,
                          .clip_max_x = ARC_DIM,
                          .clip_max_y = ARC_DIM};
    const float cx = ARC_DIM - 8.f, cy = ARC_DIM / 2.f, radius = 20.f;
    iui_raster_arc(&r, cx, cy, radius, start, end, 3.f, 0xFFFFFFFFu);

    int bad = 0;
    const float two_pi = (float) IUI_PORT_PI * 2.f;
    if (isfinite(start) && isfinite(end)) {
        float a = iui_normalize_angle(start), b = iui_normalize_angle(end);
        if (!(a >= 0.f && a < two_pi && b >= 0.f && b < two_pi))
            bad = 1;
    }
    for (size_t i = 0; i < ARC_GUARD; i++)
        if (mem[i] != ARC_CANARY || mem[ARC_GUARD + n + i] != ARC_CANARY)
            bad = 1;

    if (expect == ARC_NOTHING) {
        for (size_t i = 0; i < n; i++)
            if (fb[i])
                bad = 1;
    } else if (expect == ARC_RING) {
        /* Must match the plain ring exactly, including clipping */
        uint32_t *ref = calloc(n, sizeof(uint32_t));
        if (!ref) {
            free(mem);
            return 1;
        }
        iui_raster_ctx_t rr = r;
        rr.framebuffer = ref;
        rr.pixels_drawn = 0;
        iui_raster_circle_stroke(&rr, cx, cy, radius, 3.f, 0xFFFFFFFFu);
        if (memcmp(ref, fb, n * sizeof(uint32_t)) != 0 || !r.pixels_drawn)
            bad = 1;
        free(ref);
    }
    free(mem);
    return bad;
}

/* Run arc_case_run() in a child; 0 on success, -1 on timeout, else failure */
static int arc_case_child(float start, float end, int expect)
{
#ifdef _WIN32
    return arc_case_run(start, end, expect); /* no fork/alarm here */
#else
    fflush(NULL);
    pid_t pid = fork();
    if (pid < 0)
        return -2;
    if (pid == 0) {
        alarm(ARC_TIMEOUT_SEC);
        _exit(arc_case_run(start, end, expect));
    }
    int status;
    if (waitpid(pid, &status, 0) != pid)
        return -2;
    if (WIFSIGNALED(status))
        return WTERMSIG(status) == SIGALRM ? -1 : -2;
    return WEXITSTATUS(status);
#endif
}

static void test_arc_angle_bounds(void)
{
    TEST(arc_angle_bounds);
    const float two_pi = (float) IUI_PORT_PI * 2.f;
    const float nan = nanf(""), inf = INFINITY;
    const struct {
        float start, end;
        int expect;
    } cases[] = {
        /* Non-finite angles draw nothing */
        {0.f, nan, ARC_NOTHING},
        {nan, 1.f, ARC_NOTHING},
        {0.f, inf, ARC_NOTHING},
        {0.f, -inf, ARC_NOTHING},
        {inf, 1.f, ARC_NOTHING},
        {-inf, 1.f, ARC_NOTHING},
        /* A sweep of a full turn or more is a full ring */
        {0.f, two_pi, ARC_RING},
        {-two_pi, 0.f, ARC_RING},
        {0.f, 2.f * two_pi + 0.01f, ARC_RING},
        /* Float rounding of start + 2*PI stays a full ring */
        {1.f, 1.f + two_pi * 1.0f, ARC_RING},
        {100.f, 100.f + two_pi, ARC_RING},
        {65536.f, 65536.f + two_pi, ARC_RING},
        {0.f, two_pi - 5e-5f, ARC_RING},
        {0.f, 1e30f, ARC_RING},
        {-1e30f, 0.f, ARC_RING},
        /* Huge or wrapping angles only need to terminate in bounds */
        {1e30f, 0.f, ARC_ANY},
        {0.f, -1e30f, ARC_ANY},
        {1e30f, 1e30f, ARC_ANY},
        {0.f, -two_pi, ARC_ANY},
        {two_pi, 0.f, ARC_ANY},
    };
    int failures = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int rc = arc_case_child(cases[i].start, cases[i].end, cases[i].expect);
        if (rc != 0) {
            printf("    case %zu (%g, %g): %s\n", i, (double) cases[i].start,
                   (double) cases[i].end, rc == -1 ? "timed out" : "failed");
            failures++;
        }
    }
    ASSERT_EQ(failures, 0);
    PASS();
}

/* Non-finite angles never reach the renderer, and a finite arc still does */
static void test_draw_arc_non_finite(void)
{
    TEST(draw_arc_non_finite);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);

    const float nan = nanf(""), inf = INFINITY;
    ASSERT_TRUE(iui_draw_arc(ctx, 50, 50, 25, nan, 1.f, 2.f, 0xFFFFFFFF));
    ASSERT_TRUE(iui_draw_arc(ctx, 50, 50, 25, 0.f, nan, 2.f, 0xFFFFFFFF));
    ASSERT_TRUE(iui_draw_arc(ctx, 50, 50, 25, 0.f, inf, 2.f, 0xFFFFFFFF));
    ASSERT_TRUE(iui_draw_arc(ctx, 50, 50, 25, -inf, 1.f, 2.f, 0xFFFFFFFF));
    ASSERT_EQ(g_draw_arc_calls, 0);

    /* The soft variant does not fall back to a box for them */
    int boxes = g_draw_box_calls;
    iui_draw_arc_soft(ctx, 50, 50, 25, nan, 1.f, 2.f, 0xFFFFFFFF);
    ASSERT_EQ(g_draw_box_calls, boxes);

    /* Not even when the renderer has no arc callback */
    void *buffer2 = malloc(iui_min_memory_size());
    iui_context *plain = create_test_context(buffer2, false);
    ASSERT_NOT_NULL(plain);
    iui_begin_frame(plain, 1.0f / 60.0f);
    boxes = g_draw_box_calls;
    iui_draw_arc_soft(plain, 50, 50, 25, nan, 1.f, 2.f, 0xFFFFFFFF);
    ASSERT_EQ(g_draw_box_calls, boxes);
    ASSERT_FALSE(iui_draw_arc(plain, 50, 50, 25, 0.f, 1.f, 2.f, 0xFFFFFFFF));
    iui_end_frame(plain);
    free(buffer2);

    ASSERT_TRUE(iui_draw_arc(ctx, 50, 50, 25, 0.f, 1.f, 2.f, 0xFFFFFFFF));
    ASSERT_EQ(g_draw_arc_calls, 1);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* Widgets without the vector primitives: the shapes fall back to boxes */

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_LIST) && \
    defined(CONFIG_MODULE_PICKER)
static uint32_t fb_color;
static int fb_boxes;
static uint32_t fb_fill_color; /* a second color to count, or 0 */
static int fb_fill_boxes;
static bool fb_ring_first; /* a ring box came before the disc */

static void fb_box(iui_rect_t rect, float radius, uint32_t color, void *user)
{
    (void) radius, (void) user;
    if (fb_fill_color && color == fb_fill_color)
        fb_fill_boxes++;
    /* Visible: a box with an area, inside the 320 x 320 test surface */
    if (color == fb_color && rect.width > 0.f && rect.height > 0.f &&
        rect.x >= 0.f && rect.y >= 0.f && rect.x + rect.width <= 320.f &&
        rect.y + rect.height <= 320.f) {
        if (fb_fill_color && fb_fill_boxes == 0)
            fb_ring_first = true;
        fb_boxes++;
    }
}

typedef enum {
    FB_AVATAR,
    FB_RADIO,
    FB_SWITCH,
    FB_HAND,
    FB_PROGRESS,
    FB_DISC_RING
} fb_kind;

/* One frame of widget @kind; returns the count of boxes painted in the color
 * the shape uses. @full gives the renderer the three primitives.
 */
static int fb_frame(fb_kind kind, bool full)
{
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = {.draw_box = fb_box,
                     .draw_text = mock_draw_text,
                     .set_clip_rect = mock_set_clip,
                     .text_width = mock_text_width,
                     .draw_line = full ? mock_draw_line : NULL,
                     .draw_circle = full ? mock_draw_circle : NULL,
                     .draw_arc = full ? mock_draw_arc : NULL},
    };
    iui_context *ctx = iui_init(&config);
    int radio = 1;
    bool on = true;
    iui_list_item_options item = {.headline = "Row"};
    iui_time_picker_state picker = {0};
    iui_overlay_opts_t picker_opts = {.kind = IUI_OVERLAY_TIME_PICKER,
                                      .state = &picker,
                                      .hour = 3,
                                      .minute = 0,
                                      .use_24h = true,
                                      .screen_w = 320,
                                      .screen_h = 320};
    if (!ctx) {
        free(buffer);
        return -1;
    }
    fb_color = ctx->colors.primary;
    if (kind == FB_AVATAR) {
        item.leading_type = IUI_LIST_LEADING_AVATAR;
        fb_color = ctx->colors.secondary_container;
    } else if (kind == FB_RADIO) {
        item.leading_type = IUI_LIST_LEADING_RADIO;
        item.radio_value = &radio;
        item.radio_option = 1;
    } else if (kind == FB_SWITCH) {
        item.trailing_type = IUI_LIST_TRAILING_SWITCH;
        item.checkbox_value = &on;
        fb_color = ctx->colors.on_primary;
    } else if (kind == FB_HAND) {
        iui_overlay_open(ctx, &picker_opts);
    }

    fb_boxes = 0;
    fb_fill_boxes = 0;
    fb_ring_first = false;
    fb_fill_color = 0;
    if (kind == FB_DISC_RING)
        fb_fill_color = ctx->colors.secondary;
    reset_counters();
    iui_begin_frame(ctx, 1.f / 60.f);
    if (kind == FB_HAND) {
        iui_overlay_begin(ctx, &picker_opts);
        iui_overlay_end(ctx, &picker_opts);
    } else if (iui_begin_window(ctx, "Test", 0, 0, 300, 300, 0)) {
        if (kind == FB_PROGRESS)
            iui_progress_circular(ctx, 75, 100, 48, false);
        else if (kind == FB_DISC_RING)
            iui_draw_circle_soft(ctx, 100.f, 100.f, 24.f, ctx->colors.secondary,
                                 ctx->colors.primary, 4.f);
        else
            iui_list_item(ctx, &item);
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
    int boxes = iui_get_status(ctx) == IUI_OK ? fb_boxes : -1;
    free(buffer);
    return boxes;
}

static void test_shapes_without_primitives(void)
{
    TEST(shapes_without_primitives);
    static const struct {
        fb_kind kind;
        const char *name;
    } widgets[] = {{FB_AVATAR, "avatar disc"},
                   {FB_RADIO, "radio ring"},
                   {FB_SWITCH, "switch thumb"},
                   {FB_HAND, "time-picker hand"},
                   {FB_PROGRESS, "circular progress"},
                   {FB_DISC_RING, "filled and stroked circle"}};
    for (size_t i = 0; i < sizeof(widgets) / sizeof(widgets[0]); i++) {
        int limited = fb_frame(widgets[i].kind, false);
        /* The disc is drawn, and before the ring */
        int disc_missing = widgets[i].kind == FB_DISC_RING &&
                           (fb_fill_boxes == 0 || fb_ring_first);
        int limited_calls =
            g_draw_line_calls + g_draw_circle_calls + g_draw_arc_calls;
        int full = fb_frame(widgets[i].kind, true);
        int full_calls =
            g_draw_line_calls + g_draw_circle_calls + g_draw_arc_calls;
        if (limited < 0 || full < 0 || limited <= full || limited_calls ||
            disc_missing || !full_calls) {
            printf(
                "  [FAIL] %s: %d boxes without primitives, %d with (%d "
                "calls)\n",
                widgets[i].name, limited, full, full_calls);
            FAIL("shape missing or primitives misused");
        }
    }
    PASS();
}
#endif

/* Test Suite Runner */
void run_vector_tests(void)
{
    SECTION_BEGIN("Vector Primitives");
    test_vector_primitives_available();
    test_draw_line_with_primitives();
    test_draw_line_without_primitives();
    test_draw_circle();
    test_draw_arc();
    test_vector_primitives_edge_values();
    test_arc_angle_bounds();
    test_draw_arc_non_finite();
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_LIST) && \
    defined(CONFIG_MODULE_PICKER)
    test_shapes_without_primitives();
#endif
    SECTION_END();
}
