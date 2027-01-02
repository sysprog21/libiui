/*
 * Loading Indicator Tests
 *
 * Geometry, colors and motion of iui_loading_indicator.
 */

#include "common.h"
#include "port-sw.h"

/* Circles drawn by the last frame: the bounds of all of them, and the fill
 * color of the last
 */
static struct {
    int count;
    float min_x, max_x, min_y, max_y;
    uint32_t fill;
} g_loading;

static void capture_circle(float cx,
                           float cy,
                           float radius,
                           uint32_t fill,
                           uint32_t stroke,
                           float stroke_w,
                           void *user)
{
    (void) stroke, (void) stroke_w, (void) user;
    if (g_loading.count++ == 0) {
        g_loading.min_x = g_loading.min_y = 1e9f;
        g_loading.max_x = g_loading.max_y = -1e9f;
    }
    g_loading.min_x = fminf(g_loading.min_x, cx - radius);
    g_loading.max_x = fmaxf(g_loading.max_x, cx + radius);
    g_loading.min_y = fminf(g_loading.min_y, cy - radius);
    g_loading.max_y = fmaxf(g_loading.max_y, cy + radius);
    g_loading.fill = fill;
}

/* One frame of @dt seconds with a loading indicator; returns the layout advance
 */
static float loading_frame(iui_context *ctx,
                           float dt,
                           const iui_loading_options *opts)
{
    memset(&g_loading, 0, sizeof(g_loading));
    iui_begin_frame(ctx, dt);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    float y = ctx->layout.y;
    iui_loading_indicator(ctx, opts);
    float advance = ctx->layout.y - y;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return advance;
}

static void test_loading_geometry(void)
{
    TEST(loading_geometry);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_circle = capture_circle;

    /* The indicator takes the 48dp cell and stays inside its 38dp shape at
     * every form of the cycle
     */
    for (int i = 0; i < 40; i++) {
        float advance =
            loading_frame(ctx, IUI_LOADING_SHAPE_PERIOD / 8.f, NULL);
        ASSERT_NEAR(advance, IUI_LOADING_CONTAINER_SIZE, 0.01f);
        ASSERT_TRUE(g_loading.count > 1);
        float half = IUI_LOADING_INDICATOR_SIZE * 0.5f;
        ASSERT_TRUE(g_loading.max_x - g_loading.min_x <= half * 2.f + 0.01f);
        ASSERT_TRUE(g_loading.max_y - g_loading.min_y <= half * 2.f + 0.01f);
        ASSERT_EQ(g_loading.fill, ctx->colors.primary);
    }

    free(buffer);
    PASS();
}

static void test_loading_contained(void)
{
    TEST(loading_contained);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_circle = capture_circle;

    iui_loading_options opts = {.contained = true};
    reset_counters();
    float advance = loading_frame(ctx, 1.f / 60.f, &opts);
    ASSERT_NEAR(advance, IUI_LOADING_CONTAINER_SIZE, 0.01f);

    /* A container box of the cell size, and the shape in the on color */
    ASSERT_NEAR(g_last_box_w, IUI_LOADING_CONTAINER_SIZE, 0.01f);
    ASSERT_NEAR(g_last_box_h, IUI_LOADING_CONTAINER_SIZE, 0.01f);
    ASSERT_EQ(g_last_box_color, ctx->colors.primary_container);
    ASSERT_EQ(g_loading.fill, ctx->colors.on_primary_container);

    free(buffer);
    PASS();
}

static void test_loading_motion(void)
{
    TEST(loading_motion);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_circle = capture_circle;

    /* Each form is a disc and its lobes: 8, 6, 5 and 4 lobes in turn, and the
     * first again once the cycle is whole
     */
    static const int expect[] = {9, 7, 6, 5, 9};
    loading_frame(ctx, 0.01f, NULL);
    ASSERT_EQ(g_loading.count, expect[0]);
    for (int i = 1; i < 5; i++) {
        loading_frame(ctx, IUI_LOADING_SHAPE_PERIOD, NULL);
        ASSERT_EQ(g_loading.count, expect[i]);
    }

    free(buffer);
    PASS();
}

static void test_loading_boxes(void)
{
    TEST(loading_boxes);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Without vector primitives the shape is drawn from boxes */
    reset_counters();
    float advance = loading_frame(ctx, 1.f / 60.f, NULL);
    ASSERT_NEAR(advance, IUI_LOADING_CONTAINER_SIZE, 0.01f);
    ASSERT_TRUE(g_draw_box_calls > 1);
    ASSERT_EQ(g_draw_circle_calls, 0);

    free(buffer);
    PASS();
}

#ifdef CONFIG_FEATURE_LOADING_CONTOURS
/* What the last frame's contour did: the cubics and fills, and how far its
 * points reach from the center of the cell
 */
static struct {
    int moves, curves, fills, others;
    uint32_t color;
    float cx, cy, reach;
} g_contour;

static void note_point(float x, float y)
{
    g_contour.reach =
        fmaxf(g_contour.reach, hypotf(x - g_contour.cx, y - g_contour.cy));
}

static void contour_move(float x, float y, void *user)
{
    (void) user;
    g_contour.moves++;
    note_point(x, y);
}

static void contour_curve(float x1,
                          float y1,
                          float x2,
                          float y2,
                          float x3,
                          float y3,
                          void *user)
{
    (void) user;
    g_contour.curves++;
    note_point(x3, y3);
    (void) x1, (void) y1, (void) x2, (void) y2;
}

static void contour_fill(uint32_t color, void *user)
{
    (void) user;
    g_contour.fills++;
    g_contour.color = color;
}

static void contour_line(float x, float y, void *user)
{
    (void) x, (void) y, (void) user;
    g_contour.others++;
}

static void contour_stroke(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
    g_contour.others++;
}

/* One frame of @dt seconds with the indicator and a renderer that fills */
static void contour_frame(iui_context *ctx, float dt, const iui_vector_t *v)
{
    memset(&g_contour, 0, sizeof(g_contour));
    ctx->vector = v;
    iui_begin_frame(ctx, dt);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    g_contour.cx = ctx->layout.x + ctx->layout.width * 0.5f;
    g_contour.cy = ctx->layout.y + IUI_LOADING_CONTAINER_SIZE * 0.5f;
    iui_loading_indicator(ctx, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void test_loading_contour(void)
{
    TEST(loading_contour);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_circle = capture_circle;
    iui_vector_t vec = {.path_move = contour_move,
                        .path_line = contour_line,
                        .path_curve = contour_curve,
                        .path_stroke = contour_stroke,
                        .path_fill = contour_fill};

    /* One filled contour in the primary color, no discs, inside the 38dp shape
     * at every step of the cycle and every stage of the morph
     */
    float half = IUI_LOADING_INDICATOR_SIZE * 0.5f;
    int last_curves = 0, changed = 0;
    for (int i = 0; i < 7 * 20; i++) {
        memset(&g_loading, 0, sizeof(g_loading));
        contour_frame(ctx, IUI_LOADING_SHAPE_PERIOD / 20.f, &vec);
        ASSERT_EQ(g_loading.count, 0);
        ASSERT_EQ(g_contour.moves, 1);
        ASSERT_EQ(g_contour.fills, 1);
        ASSERT_EQ(g_contour.others, 0);
        ASSERT_EQ(g_contour.color, ctx->colors.primary);
        ASSERT_TRUE(g_contour.curves >= 4);
        ASSERT_TRUE(g_contour.reach <= half + 0.01f);
        ASSERT_TRUE(g_contour.reach > half * 0.5f);
        ASSERT_EQ(iui_get_status(ctx), IUI_OK);
        changed += g_contour.curves != last_curves;
        last_curves = g_contour.curves;
    }
    /* The cubic count is that of the step, so it changes from step to step */
    ASSERT_TRUE(changed >= 6);

    free(buffer);
    PASS();
}

/* A renderer without path_fill keeps the lobed discs */
static void test_loading_contour_fallback(void)
{
    TEST(loading_contour_fallback);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_circle = capture_circle;
    iui_vector_t vec = {.path_move = contour_move,
                        .path_line = contour_line,
                        .path_curve = contour_curve,
                        .path_stroke = contour_stroke};
    memset(&g_loading, 0, sizeof(g_loading));
    contour_frame(ctx, 0.01f, &vec);
    ASSERT_TRUE(g_loading.count > 1);
    ASSERT_EQ(g_contour.curves, 0);
    free(buffer);
    PASS();
}

/* Drawn on the software rasterizer at the scales a display can have, no path
 * overflows and the frame reports no error
 */
static void test_loading_contour_points(void)
{
    TEST(loading_contour_points);
    static const float scales[] = {1.f, 1.5f, 2.f, 3.f};
    for (size_t k = 0; k < sizeof(scales) / sizeof(scales[0]); k++) {
        iui_sw_surface_t surface = {0};
        ASSERT_TRUE(iui_sw_surface_resize(&surface, 400, 300, scales[k]));
        iui_renderer_t renderer = {0};
        iui_vector_t vector = {0};
        iui_sw_surface_bind(&surface, &renderer, &vector);
        void *buffer;
        iui_context *ctx = test_make_ctx(
            &buffer, &(iui_config_t) {.renderer = renderer, .vector = &vector});
        ASSERT_NOT_NULL(ctx);
        for (int i = 0; i < 7 * 24; i++) {
            iui_sw_surface_begin(&surface, 0xFFFFFFFFu);
            iui_begin_frame(ctx, IUI_LOADING_SHAPE_PERIOD / 24.f);
            iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
            iui_loading_indicator(ctx, NULL);
            iui_end_window(ctx);
            iui_end_frame(ctx);
            ASSERT_EQ(iui_get_status(ctx), IUI_OK);
        }
        free(buffer);
        iui_sw_surface_free(&surface);
    }
    PASS();
}
#endif

static void test_loading_null_and_outside(void)
{
    TEST(loading_null_and_outside);
    iui_loading_indicator(NULL, NULL);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    /* Outside a window there is no layout: nothing is drawn */
    reset_counters();
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_loading_indicator(ctx, NULL);
    iui_end_frame(ctx);
    ASSERT_EQ(g_draw_box_calls + g_draw_circle_calls, 0);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

void run_loading_tests(void)
{
    SECTION_BEGIN("Loading Indicator");
    test_loading_geometry();
    test_loading_contained();
    test_loading_motion();
    test_loading_boxes();
#ifdef CONFIG_FEATURE_LOADING_CONTOURS
    test_loading_contour();
    test_loading_contour_fallback();
    test_loading_contour_points();
#endif
    test_loading_null_and_outside();
    SECTION_END();
}
