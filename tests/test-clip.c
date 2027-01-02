/*
 * Clip Stack Tests
 *
 * Tests for iui_push_clip and iui_pop_clip.
 */

#include "common.h"

static bool rect_intersects(iui_rect_t a, iui_rect_t b)
{
    return a.width > 0.f && a.height > 0.f && b.width > 0.f && b.height > 0.f &&
           a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

/* True if @rect lies entirely outside the current clip */
static bool is_clipped(const iui_context *ctx, iui_rect_t rect)
{
    return ctx && ctx->clip.depth > 0 &&
           !rect_intersects(rect, ctx->clip.stack[ctx->clip.depth - 1]);
}

/* Clip Stack Basic Tests */

static void test_clip_push_pop_basic(void)
{
    TEST(clip_push_pop_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();

    /* Push a clip rect */
    iui_rect_t clip = {50, 50, 100, 100};
    bool success = iui_push_clip(ctx, clip);
    ASSERT_TRUE(success);
    ASSERT_TRUE(g_set_clip_calls > 0);

    /* Verify clip was set correctly */
    ASSERT_EQ(g_last_clip_min_x, 50);
    ASSERT_EQ(g_last_clip_min_y, 50);
    ASSERT_EQ(g_last_clip_max_x, 150);
    ASSERT_EQ(g_last_clip_max_y, 150);

    /* Pop the clip */
    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_nested(void)
{
    TEST(clip_nested);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Push outer clip */
    iui_rect_t outer = {0, 0, 200, 200};
    ASSERT_TRUE(iui_push_clip(ctx, outer));

    /* Push inner clip (should intersect with outer) */
    iui_rect_t inner = {50, 50, 200, 200};
    ASSERT_TRUE(iui_push_clip(ctx, inner));

    /* Inner clip should be intersection: (50,50) to (200,200) */
    ASSERT_TRUE(g_last_clip_min_x >= 50);
    ASSERT_TRUE(g_last_clip_min_y >= 50);
    ASSERT_TRUE(g_last_clip_max_x <= 200);
    ASSERT_TRUE(g_last_clip_max_y <= 200);

    /* Pop inner */
    iui_pop_clip(ctx);

    /* Pop outer */
    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_is_clipped_inside(void)
{
    TEST(clip_is_clipped_inside);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Push a clip rect */
    iui_rect_t clip = {50, 50, 100, 100};
    iui_push_clip(ctx, clip);

    /* Rect fully inside clip - not clipped */
    iui_rect_t inside = {60, 60, 20, 20};
    ASSERT_FALSE(is_clipped(ctx, inside));

    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_is_clipped_outside(void)
{
    TEST(clip_is_clipped_outside);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Push a clip rect */
    iui_rect_t clip = {50, 50, 100, 100};
    iui_push_clip(ctx, clip);

    /* Rect fully outside clip - is clipped */
    iui_rect_t outside = {200, 200, 50, 50};
    ASSERT_TRUE(is_clipped(ctx, outside));

    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_is_clipped_partial(void)
{
    TEST(clip_is_clipped_partial);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Push a clip rect */
    iui_rect_t clip = {50, 50, 100, 100};
    iui_push_clip(ctx, clip);

    /* Rect partially overlapping - not fully clipped */
    iui_rect_t partial = {100, 100, 100, 100};
    ASSERT_FALSE(is_clipped(ctx, partial));

    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_enclosing_window(void)
{
    TEST(clip_enclosing_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_TRUE(iui_push_clip(ctx, ((iui_rect_t) {0, 0, 200, 200})));
    ASSERT_TRUE(iui_begin_window(ctx, "Nested clip", 0, 0, 400, 300, 0));
    iui_pop_clip(ctx);
    ASSERT_EQ(g_last_clip_min_x, 16);
    iui_end_window(ctx);
    ASSERT_EQ(g_last_clip_min_x, 0);
    ASSERT_EQ(g_last_clip_max_x, 200);
    iui_pop_clip(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* Clip Stack Edge Case Tests */

static void test_clip_null_context(void)
{
    TEST(clip_null_context);

    ASSERT_FALSE(iui_push_clip(NULL, (iui_rect_t) {0}));
    iui_pop_clip(NULL);
    ASSERT_FALSE(is_clipped(NULL, (iui_rect_t) {0}));

    PASS();
}

static void test_clip_zero_size(void)
{
    TEST(clip_zero_size);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Zero width clip */
    iui_rect_t zero_w = {50, 50, 0, 100};
    bool success = iui_push_clip(ctx, zero_w);
    /* Should still succeed but anything would be clipped */
    if (success)
        iui_pop_clip(ctx);

    /* Zero height clip */
    iui_rect_t zero_h = {50, 50, 100, 0};
    success = iui_push_clip(ctx, zero_h);
    if (success)
        iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A clip with a NaN or infinite component is empty, like a negative size,
 * rather than the rest of the enclosing clip. An infinite size reaches the
 * enclosing clip's edge.
 */
static void test_clip_non_finite(void)
{
    TEST(clip_non_finite);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    const iui_rect_t bad[] = {
        {50, 50, NAN, 100},  {50, 50, 100, NAN},     {NAN, 50, 100, 100},
        {50, NAN, 100, 100}, {INFINITY, 50, 10, 10}, {50, -INFINITY, 10, 10},
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        ASSERT_TRUE(iui_push_clip(ctx, bad[i]));
        iui_rect_t top = ctx->clip.stack[ctx->clip.depth - 1];
        ASSERT_EQ(top.width, 0.f);
        ASSERT_EQ(top.height, 0.f);
        ASSERT_EQ(g_last_clip_max_x, g_last_clip_min_x);
        iui_pop_clip(ctx);
    }

    iui_rect_t parent = ctx->clip.stack[ctx->clip.depth - 1];
    ASSERT_TRUE(iui_push_clip(ctx, (iui_rect_t) {50, 60, INFINITY, INFINITY}));
    iui_rect_t top = ctx->clip.stack[ctx->clip.depth - 1];
    ASSERT_NEAR(top.x, 50.f, 0.001f);
    ASSERT_NEAR(top.y, 60.f, 0.001f);
    ASSERT_NEAR(top.x + top.width, parent.x + parent.width, 0.001f);
    ASSERT_NEAR(top.y + top.height, parent.y + parent.height, 0.001f);
    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_negative_coords(void)
{
    TEST(clip_negative_coords);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Negative coordinates (should be clamped to 0) */
    iui_rect_t negative = {-50, -50, 100, 100};
    bool success = iui_push_clip(ctx, negative);
    /* Implementation should handle gracefully */
    if (success)
        iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_pop_without_push(void)
{
    TEST(clip_pop_without_push);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Push one clip, then pop more than pushed */
    iui_rect_t rect = {10, 10, 100, 100};
    iui_push_clip(ctx, rect);
    iui_pop_clip(ctx);
    /* Extra pop should be safe (does nothing) */
    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_clip_outside_window(void)
{
    TEST(clip_outside_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);

    reset_counters();
    int initial_clip_calls = g_set_clip_calls;

    /* Try clip operations outside window context */
    iui_rect_t rect = {0, 0, 100, 100};
    bool success = iui_push_clip(ctx, rect);

    /* Clip outside window may succeed (implementation-dependent). The state
     * should remain consistent regardless.
     */
    if (success) {
        /* If push succeeded, pop should be safe */
        iui_pop_clip(ctx);
    }

    /* Verify no unexpected state changes without window */
    (void) initial_clip_calls;

    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Ink Bounds and Text Cache Tests */

/* Ink bounds report the union of everything drawn since the frame began, only
 * while enabled, and nothing for a frame that drew nothing.
 */
static void test_ink_bounds(void)
{
    TEST(ink_bounds);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t r = {-1, -1, -1, -1};
    iui_rect_t a = {10.f, 20.f, 30.f, 40.f}, b = {100.f, 5.f, 10.f, 10.f};

    /* Disabled: nothing is tracked */
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_draw_elevated_box(ctx, a, 0.f, IUI_ELEVATION_0, 0xFF000000);
    ASSERT_FALSE(iui_ink_bounds_get(ctx, &r));
    iui_end_frame(ctx);

    iui_ink_bounds_enable(ctx, true);
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_FALSE(iui_ink_bounds_get(ctx, &r)); /* nothing drawn yet */
    iui_draw_elevated_box(ctx, a, 0.f, IUI_ELEVATION_0, 0xFF000000);
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &r));
    ASSERT_NEAR(r.x, a.x, 0.001f);
    ASSERT_NEAR(r.y, a.y, 0.001f);
    ASSERT_NEAR(r.width, a.width, 0.001f);
    ASSERT_NEAR(r.height, a.height, 0.001f);
    iui_draw_elevated_box(ctx, b, 0.f, IUI_ELEVATION_0, 0xFF000000);
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &r));
    ASSERT_NEAR(r.x, 10.f, 0.001f);
    ASSERT_NEAR(r.y, 5.f, 0.001f);
    ASSERT_NEAR(r.width, 100.f, 0.001f); /* 10 .. 110 */
    ASSERT_NEAR(r.height, 55.f, 0.001f); /* 5 .. 60 */
    ASSERT_FALSE(iui_ink_bounds_get(ctx, NULL));
    ASSERT_FALSE(iui_ink_bounds_get(NULL, &r));
    iui_end_frame(ctx);

    /* A new frame starts empty; a window counts as drawn ink */
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_FALSE(iui_ink_bounds_get(ctx, &r));
    iui_begin_window(ctx, "W", 30, 40, 200, 100, 0);
    iui_end_window(ctx);
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &r));
    ASSERT_NEAR(r.x, 30.f, 0.001f);
    ASSERT_NEAR(r.y, 40.f, 0.001f);
    ASSERT_NEAR(r.width, 200.f, 0.001f);
    ASSERT_NEAR(r.height, 100.f, 0.001f);

    /* Disabling stops reporting */
    iui_ink_bounds_enable(ctx, false);
    ASSERT_FALSE(iui_ink_bounds_get(ctx, &r));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if IUI_TEXT_CACHE_SIZE > 0
static float wide_text_width(const char *text, void *user)
{
    (void) user;
    return text ? 20.f * (float) strlen(text) : 0.f;
}

/* The text cache serves repeated widths without asking the renderer, counts
 * hits and misses, keys on font height, and only picks up a new renderer font
 * after iui_text_cache_clear(), which also restarts the statistics.
 */
static void test_text_cache(void)
{
    TEST(text_cache);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int hits = -1, misses = -1;
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits, 0);
    ASSERT_EQ(misses, 0);

    /* Disabled: measurements are not counted */
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 40.f);
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits + misses, 0);

    iui_text_cache_enable(ctx, true);
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 40.f);
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 40.f);
    ASSERT_EQ(iui_get_text_width(ctx, "Hi"), 16.f);
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits, 1);
    ASSERT_EQ(misses, 2);

    /* The renderer measures without a size: another height shares the entry */
    float saved = ctx->font_height;
    ctx->font_height = 24.f;
    iui_get_text_width(ctx, "Hello");
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits, 2);
    ASSERT_EQ(misses, 2);

    /* The vector font scales with the height: each height has its own entry */
    ctx->renderer.text_width = NULL;
    float big = iui_get_text_width(ctx, "Hello");
    ctx->font_height = saved;
    float small = iui_get_text_width(ctx, "Hello");
    ASSERT_TRUE(big > small);
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), small);
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits, 3);
    ASSERT_EQ(misses, 4);

    /* A font change is not seen until the cache is cleared */
    ctx->renderer.text_width = wide_text_width;
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 40.f);
    iui_text_cache_clear(ctx);
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits, 0); /* clearing restarts the statistics */
    ASSERT_EQ(misses, 0);
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 100.f);
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 100.f);
    iui_text_cache_stats(ctx, &hits, &misses);
    ASSERT_EQ(hits, 1);
    ASSERT_EQ(misses, 1);

    /* Disabling bypasses the cache again */
    iui_text_cache_enable(ctx, false);
    ctx->renderer.text_width = mock_text_width;
    ASSERT_EQ(iui_get_text_width(ctx, "Hello"), 40.f);
    iui_text_cache_stats(ctx, &hits, NULL);
    iui_text_cache_stats(ctx, NULL, &misses);
    ASSERT_EQ(hits, 1);
    ASSERT_EQ(misses, 1);

    free(buffer);
    PASS();
}
#endif

/* Ink tracking measures a left-aligned text only when its width could grow the
 * bounds: text inside a window that is already ink is drawn without asking the
 * renderer, while text that sticks out is still measured and tracked.
 */
static void test_ink_bounds_text_measure(void)
{
    TEST(ink_bounds_text_measure);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.text_width = counting_text_width;

    iui_ink_bounds_enable(ctx, true);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 30, 40, 200, 100, 0);
    g_text_width_calls = 0;
    iui_internal_draw_text(ctx, 40.f, 60.f, "inside", 0xFF000000);
    ASSERT_EQ(g_text_width_calls, 0);
    iui_rect_t r;
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &r));
    ASSERT_NEAR(r.x, 30.f, 0.001f);
    ASSERT_NEAR(r.width, 200.f, 0.001f);
    iui_end_window(ctx);

    /* Outside every window the text grows the bounds by its measured width */
    iui_internal_draw_text(ctx, 300.f, 200.f, "outside", 0xFF000000);
    ASSERT_EQ(g_text_width_calls, 1);
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &r));
    ASSERT_NEAR(r.x + r.width, 300.f + 8.f * 7.f, 0.001f);
    ASSERT_NEAR(r.y + r.height, 200.f + ctx->font_height, 0.001f);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Extent of the vector font strokes, each point widened by half the pen */
static float g_stroke_x0, g_stroke_y0, g_stroke_x1, g_stroke_y1;
static float g_path_x, g_path_y;
static float g_points[64][2];
static int g_npoints;

static void stroke_point(float x, float y)
{
    if (g_npoints < 64) {
        g_points[g_npoints][0] = x;
        g_points[g_npoints][1] = y;
        g_npoints++;
    }
    g_path_x = x;
    g_path_y = y;
}

static void stroke_move(float x, float y, void *user)
{
    (void) user;
    g_npoints = 0;
    stroke_point(x, y);
}

static void stroke_line(float x, float y, void *user)
{
    (void) user;
    stroke_point(x, y);
}

/* Sample the cubic: its control points lie outside the drawn curve */
static void stroke_curve(float x1,
                         float y1,
                         float x2,
                         float y2,
                         float x3,
                         float y3,
                         void *user)
{
    (void) user;
    float x0 = g_path_x, y0 = g_path_y;
    for (int i = 1; i <= 8; i++) {
        float t = (float) i / 8.f, u = 1.f - t;
        float a = u * u * u, b = 3.f * u * u * t, c = 3.f * u * t * t,
              d = t * t * t;
        stroke_point(a * x0 + b * x1 + c * x2 + d * x3,
                     a * y0 + b * y1 + c * y2 + d * y3);
    }
}

static void stroke_path(float width, uint32_t color, void *user)
{
    (void) color, (void) user;
    for (int i = 0; i < g_npoints; i++) {
        g_stroke_x0 = fminf(g_stroke_x0, g_points[i][0] - width * .5f);
        g_stroke_y0 = fminf(g_stroke_y0, g_points[i][1] - width * .5f);
        g_stroke_x1 = fmaxf(g_stroke_x1, g_points[i][0] + width * .5f);
        g_stroke_y1 = fmaxf(g_stroke_y1, g_points[i][1] + width * .5f);
    }
    g_npoints = 0;
}

/* Ink bounds cover the vector font's strokes, which reach past the text box
 * below descenders, above accents and where the glyph points snap to pixels.
 */
static void test_ink_bounds_vector_text(void)
{
    TEST(ink_bounds_vector_text);
    static const iui_vector_t vector = {.path_move = stroke_move,
                                        .path_line = stroke_line,
                                        .path_curve = stroke_curve,
                                        .path_stroke = stroke_path};
    static const char *texts[] = {"gjpqy", "|[]()", "\xc3\x85\xc3\x89", "BDP"};
    static union {
        uint8_t buf[65536];
        void *align;
    } mem;
    bool covered = true;

    for (float height = 8.f; height <= 64.f; height += 4.f) {
        iui_config_t config = {
            .buffer = mem.buf,
            .buffer_size = sizeof(mem.buf),
            .font_height = height,
            .renderer = {.draw_box = mock_draw_box,
                         .set_clip_rect = mock_set_clip},
            .vector = &vector,
        };
        iui_context *ctx = iui_init(&config);
        ASSERT_NOT_NULL(ctx);
        iui_ink_bounds_enable(ctx, true);
        for (size_t t = 0; t < sizeof(texts) / sizeof(texts[0]); t++) {
            for (int k = 0; k < 4; k++) {
                g_stroke_x0 = g_stroke_y0 = FLT_MAX;
                g_stroke_x1 = g_stroke_y1 = -FLT_MAX;
                iui_begin_frame(ctx, 1.f / 60.f);
                iui_internal_draw_text(ctx, 100.f + .3f * (float) k,
                                       100.f + .4f * (float) k, texts[t],
                                       0xFF000000);
                iui_rect_t r;
                ASSERT_TRUE(iui_ink_bounds_get(ctx, &r));
                covered &= g_stroke_x0 >= r.x - 1e-3f &&
                           g_stroke_y0 >= r.y - 1e-3f &&
                           g_stroke_x1 <= r.x + r.width + 1e-3f &&
                           g_stroke_y1 <= r.y + r.height + 1e-3f;
                iui_end_frame(ctx);
            }
        }
    }
    ASSERT_TRUE(covered);
    PASS();
}

#if IUI_TEXT_CACHE_SIZE > 0
/* Width that depends on every character, so a wrong entry shows */
static float content_text_width(const char *text, void *user)
{
    (void) user;
    g_text_width_calls++;
    float w = 0.f;
    for (const char *p = text; *p; p++)
        w = w * 1.25f + (float) (unsigned char) *p;
    return w;
}

static int g_wrong_widths;

/* Measure @n labels "<prefix> <i>" and return how many reached the renderer. A
 * width that differs from a direct measurement counts in g_wrong_widths.
 */
static int measure_labels(iui_context *ctx, const char *prefix, int base, int n)
{
    char label[32];
    int calls = 0;
    for (int i = 0; i < n; i++) {
        snprintf(label, sizeof(label), "%s %d", prefix, base + i);
        int before = g_text_width_calls;
        float width = iui_get_text_width(ctx, label);
        calls += g_text_width_calls - before;
        if (width != content_text_width(label, NULL))
            g_wrong_widths++;
    }
    g_text_width_calls -= n; /* the reference measurements */
    return calls;
}

/* The text cache holds IUI_TEXT_CACHE_SIZE texts whatever their hashes. Texts
 * that change every frame do not push out the ones that stay, and a frame with
 * more texts than fit keeps the cached ones instead of cycling through them.
 */
static void test_text_cache_capacity(void)
{
    TEST(text_cache_capacity);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.text_width = content_text_width;
    iui_text_cache_enable(ctx, true);
    const int size = IUI_TEXT_CACHE_SIZE;
    g_wrong_widths = 0;

    /* A full cache of stable labels plus four that change every frame */
    for (int f = 0; f < 8; f++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        int calls = measure_labels(ctx, "Stable", 0, size - 4);
        calls += measure_labels(ctx, "Value", f * 4, 4);
        if (f > 0)
            ASSERT_EQ(calls, 4);
        iui_end_frame(ctx);
    }

    /* More labels than entries: only the overflow is measured each frame */
    iui_text_cache_clear(ctx);
    for (int f = 0; f < 4; f++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        int calls = measure_labels(ctx, "Row", 0, size + size / 2);
        ASSERT_EQ(calls, f == 0 ? size + size / 2 : size / 2);
        iui_end_frame(ctx);
    }

    /* A new screen takes over the cache in its first frame */
    for (int f = 0; f < 2; f++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        ASSERT_EQ(measure_labels(ctx, "Other", 0, size / 2),
                  f == 0 ? size / 2 : 0);
        iui_end_frame(ctx);
    }

    /* Random use: every width is right, and once a frame has ended, a text
     * measured twice is served by the cache the second time.
     */
    srand(7);
    for (int i = 0; i < 4000; i++) {
        if (rand() % 16 == 0) {
            iui_end_frame(ctx);
            iui_begin_frame(ctx, 1.f / 60.f);
        }
        ctx->font_height = rand() % 4 ? 16.f : 24.f;
        int k = rand() % (3 * size);
        measure_labels(ctx, "Mix", k, 1);
    }
    ctx->font_height = 16.f;
    iui_end_frame(ctx);
    iui_begin_frame(ctx, 1.f / 60.f);
    for (int k = 0; k < size; k++) {
        measure_labels(ctx, "Mix", k, 1);
        ASSERT_EQ(measure_labels(ctx, "Mix", k, 1), 0);
    }
    iui_end_frame(ctx);
    ASSERT_EQ(g_wrong_widths, 0);

    free(buffer);
    PASS();
}
#endif

/* Test Suite Runners */

/* Ink bounds cover only what the active clip lets through */
static void test_clip_limits_ink_bounds(void)
{
    TEST(clip_limits_ink_bounds);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_ink_bounds_enable(ctx, true);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_TRUE(iui_push_clip(ctx, (iui_rect_t) {50, 50, 100, 100}));
    /* Overlaps the clip's top-left corner */
    iui_draw_elevated_box(ctx, (iui_rect_t) {0, 0, 120, 80}, 0.f,
                          IUI_ELEVATION_0, 0xFF00FF00);
    /* Entirely outside the clip: draws nothing */
    iui_draw_elevated_box(ctx, (iui_rect_t) {300, 300, 40, 40}, 0.f,
                          IUI_ELEVATION_0, 0xFF00FF00);
    iui_pop_clip(ctx);

    iui_rect_t ink;
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &ink));
    ASSERT_NEAR(ink.x, 50.f, 0.01f);
    ASSERT_NEAR(ink.y, 50.f, 0.01f);
    ASSERT_NEAR(ink.width, 70.f, 0.01f);
    ASSERT_NEAR(ink.height, 30.f, 0.01f);
    iui_end_frame(ctx);

    /* Without a clip, ink is still limited to non-negative coordinates */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_draw_elevated_box(ctx, (iui_rect_t) {-10, -20, 30, 40}, 0.f,
                          IUI_ELEVATION_0, 0xFF00FF00);
    ASSERT_TRUE(iui_ink_bounds_get(ctx, &ink));
    ASSERT_NEAR(ink.x, 0.f, 0.01f);
    ASSERT_NEAR(ink.y, 0.f, 0.01f);
    ASSERT_NEAR(ink.width, 20.f, 0.01f);
    ASSERT_NEAR(ink.height, 20.f, 0.01f);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
/* A back window with a button, then a front window over it drawn under a narrow
 * clip.
 *
 * Returns whether the button was clicked; @button receives it.
 */
static bool clipped_front_frame(iui_context *ctx, iui_rect_t *button)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Back", 0, 0, 400, 300, 0);
    *button = iui_get_layout_rect(ctx);
    bool clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Back button",
                                               .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    iui_push_clip(ctx, (iui_rect_t) {0, 0, 10, 10});
    iui_begin_window(ctx, "Front", 0, 0, 400, 300, 0);
    iui_end_window(ctx);
    iui_pop_clip(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* A window clipped away by an enclosing clip covers nothing where it is not
 * shown: a click on a visible window behind it still lands.
 */
static void test_clipped_window_blocks_only_visible_part(void)
{
    TEST(clipped_window_blocks_only_visible_part);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t b;
    clipped_front_frame(ctx, &b);
    clipped_front_frame(ctx, &b);
    test_mouse_pos(ctx, b.x + 30.f, b.y + b.height * 0.5f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    bool clicked = clipped_front_frame(ctx, &b);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    clicked |= clipped_front_frame(ctx, &b);
    free(buffer);

    ASSERT_TRUE(b.x + 30.f > 10.f || b.y > 10.f);
    ASSERT_TRUE(clicked);
    PASS();
}
#endif

void run_clip_tests(void)
{
    SECTION_BEGIN("Clip Stack");
    test_clip_push_pop_basic();
    test_clip_nested();
    test_clip_is_clipped_inside();
    test_clip_is_clipped_outside();
    test_clip_is_clipped_partial();
    test_clip_enclosing_window();
    test_clip_null_context();
    test_clip_zero_size();
    test_clip_non_finite();
    test_clip_negative_coords();
    test_clip_pop_without_push();
    test_clip_outside_window();
    test_clip_limits_ink_bounds();
#if defined(CONFIG_MODULE_BASIC)
    test_clipped_window_blocks_only_visible_part();
#endif
    SECTION_END();
}

void run_render_cache_tests(void)
{
    SECTION_BEGIN("Ink Bounds & Text Cache");
    test_ink_bounds();
#if IUI_TEXT_CACHE_SIZE > 0
    test_text_cache();
#endif
    test_ink_bounds_text_measure();
    test_ink_bounds_vector_text();
#if IUI_TEXT_CACHE_SIZE > 0
    test_text_cache_capacity();
#endif
    SECTION_END();
}
