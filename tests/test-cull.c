/*
 * Clip culling
 *
 * A primitive wholly outside the clip writes no pixel, so the library does not
 * call the renderer for it. Layout still runs for every widget; what is saved
 * is what reaches the renderer. These tests count the callbacks of a scrolling
 * list and check that a frame drawn with culling equals, byte for byte, the
 * same frame drawn without (the IUI_TEST_HOOKS switch no_clip_cull).
 */

#include "common.h"
#include "headless.h"

#ifdef IUI_TEST_HOOKS

#define CULL_ROW_VIEW 400.f /* scroll view height: a few rows of the list */

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_LIST)
/* One frame: a window with a scroll region of @a rows list items, at the offset
 * of @a scroll.
 *
 * Returns the callbacks made (boxes plus text).
 */
static int cull_list_frame(iui_context *ctx, iui_scroll_state *scroll, int rows)
{
    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "List", 10, 10, 260, 460, 0);
    iui_scroll_begin(ctx, scroll, 0.f, CULL_ROW_VIEW, NULL);
    for (int i = 0; i < rows; i++) {
        char label[24];
        snprintf(label, sizeof(label), "Item %d", i);
        iui_list_item(ctx, &(iui_list_item_options) {.headline = label});
    }
    iui_scroll_end(ctx, scroll);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return g_draw_box_calls + g_draw_text_calls;
}

static int cull_list_calls(int rows, float scroll_y, bool cull)
{
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    if (!ctx) {
        free(buffer);
        return -1;
    }
    ctx->no_clip_cull = !cull;
    /* A first frame measures the content, the next one is scrolled */
    iui_scroll_state scroll = {0};
    cull_list_frame(ctx, &scroll, rows);
    scroll.scroll_y = scroll_y;
    int calls = cull_list_frame(ctx, &scroll, rows);
    if (scroll_y > 0.f && scroll.scroll_y <= 0.f)
        calls = -1; /* the scroll was lost */
    free(buffer);
    return calls;
}

/* Callbacks follow the rows the clip shows, not the rows of the list */
static void test_cull_list_scales_with_visible(void)
{
    TEST(cull_list_scales_with_visible);
    static const int sizes[] = {100, 4096};
    int culled[2], unculled[2];
    for (int i = 0; i < 2; i++) {
        culled[i] = cull_list_calls(sizes[i], 0.f, true);
        unculled[i] = cull_list_calls(sizes[i], 0.f, false);
        ASSERT_TRUE(culled[i] > 0);
    }
    if (g_verbose)
        printf(
            "\n    callbacks: 100 rows %d culled, %d unculled; 4096 rows %d "
            "culled, %d unculled",
            culled[0], unculled[0], culled[1], unculled[1]);
    /* The same view of a list 40 times longer costs the same callbacks... */
    ASSERT_EQ(culled[0], culled[1]);
    /* ...where without culling they grow with the list */
    ASSERT_TRUE(unculled[1] > 10 * unculled[0] / 2);
    ASSERT_TRUE(unculled[1] > 20 * culled[1]);

    /* Scrolled to the middle and to the end: still the visible rows only */
    int mid = cull_list_calls(4096, 100000.f, true);
    int end = cull_list_calls(4096, 1e9f, true);
    ASSERT_TRUE(mid > 0 && mid <= culled[1] + 6);
    ASSERT_TRUE(end > 0 && end <= culled[1] + 6);
    PASS();
}
#endif

/* Callbacks of one frame with a single clip pushed at @a clip */
static int cull_clip_calls(iui_rect_t clip, bool cull)
{
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    if (!ctx) {
        free(buffer);
        return -1;
    }
    ctx->no_clip_cull = !cull;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Clip", 0, 0, 400, 300, 0);
    iui_push_edge_clip(ctx, clip);
    reset_counters(); /* the window's own boxes are drawn before the clip */
    iui_draw_line(ctx, 10, 10, 90, 40, 2.f, 0xFFFFFFFF);
    iui_draw_circle(ctx, 60, 60, 20.f, 0xFFFF0000, 0xFF00FF00, 2.f);
    iui_draw_arc(ctx, 140, 60, 20.f, 0.f, 3.f, 3.f, 0xFF0000FF);
    iui_text(ctx, IUI_ALIGN_LEFT, "%s", "Hidden label");
    iui_newline(ctx);
    iui_pop_clip(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    int calls = g_draw_box_calls + g_draw_text_calls + g_draw_line_calls +
                g_draw_circle_calls + g_draw_arc_calls;
    free(buffer);
    return calls;
}

/* Callbacks for a line across the origin under an empty clip */
static int cull_origin_line_calls(bool cull)
{
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    if (!ctx) {
        free(buffer);
        return -1;
    }
    ctx->no_clip_cull = !cull;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Origin", 0, 0, 400, 300, 0);
    iui_push_edge_clip(ctx, (iui_rect_t) {0, 0, 0, 0});
    reset_counters();
    iui_draw_line(ctx, -2, 0, 2, 0, 2.f, 0xFFFFFFFF);
    int calls = g_draw_line_calls;
    iui_pop_clip(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    return calls;
}

/* What a clip hides draws nothing: a clip inside the window that holds none of
 * it, one beside it, and empty ones
 */
static void test_cull_hidden_and_empty_clips(void)
{
    TEST(cull_hidden_and_empty_clips);
    const iui_rect_t hidden[] = {
        {300, 200, 50, 50}, /* inside the window, away from the drawing */
        {0, 250, 400, 40},  /* a band below it */
        {50, 50, 0, 0},     /* no area */
        {50, 50, 0, 80},    /* no width */
        {50, 50, 80, 0},    /* no height */
    };
    for (size_t i = 0; i < sizeof(hidden) / sizeof(hidden[0]); i++) {
        int unculled = cull_clip_calls(hidden[i], false);
        ASSERT_TRUE(unculled > 0);
        ASSERT_EQ(cull_clip_calls(hidden[i], true), 0);
    }
    /* A clip over the drawing keeps it all */
    iui_rect_t shown = {0, 0, 400, 300};
    ASSERT_EQ(cull_clip_calls(shown, true), cull_clip_calls(shown, false));

    /* A clip over part of it keeps what touches it: the line and the circle,
     * not the arc beyond it (the counters are those of the last frame)
     */
    iui_rect_t part = {0, 0, 100, 45};
    ASSERT_TRUE(cull_clip_calls(part, true) > 0);
    ASSERT_EQ(g_draw_line_calls, 1);
    ASSERT_EQ(g_draw_circle_calls, 1);
    ASSERT_EQ(g_draw_arc_calls, 0);
    /* An empty clip hides even what crosses its origin */
    ASSERT_EQ(cull_origin_line_calls(true), 0);
    ASSERT_TRUE(cull_origin_line_calls(false) > 0);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_LIST)
/* One frame of a busy window, part of it outside the screen and a scroll region
 * inside it, drawn into @a port with culling on or off
 */
static void cull_frame(iui_port_ctx *port, int frame, bool cull)
{
    iui_scroll_state scroll = {0};
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t cfg = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .vector = g_iui_port.get_vector_callbacks(port),
    };
    iui_context *ctx = iui_init(&cfg);
    if (ctx) {
        ctx->no_clip_cull = !cull;
        g_iui_port.begin_frame(port);
        for (int pass = 0; pass < 2; pass++) { /* the first pass measures */
            if (pass == 1)
                scroll.scroll_y = 37.f * (float) frame;
            iui_begin_frame(ctx, 1.0f / 60.0f);
            iui_begin_window(ctx, "A", -30, -20, 200, 180, 0);
            iui_text(ctx, IUI_ALIGN_LEFT, "%s", "Title");
            iui_newline(ctx);
            iui_scroll_begin(ctx, &scroll, 0.f, 90.f, NULL);
            for (int i = 0; i < 40; i++) {
                char label[24];
                snprintf(label, sizeof(label), "Row %d", i);
                iui_list_item(ctx,
                              &(iui_list_item_options) {.headline = label});
            }
            iui_scroll_end(ctx, &scroll);
            iui_end_window(ctx);
            iui_begin_window(ctx, "B", 90, 70, 160, 120, 0);
            iui_text(ctx, IUI_ALIGN_LEFT, "%s", "Second window");
            iui_newline(ctx);
            iui_draw_circle(ctx, 40, 110, 25.f, 0x80FF0000, 0xFF00FF00, 3.f);
            iui_end_window(ctx);
            iui_end_frame(ctx);
        }
    }
    free(buffer);
}

/* The frames with and without culling are equal, byte for byte, at two odd
 * sizes, with a scrolled region and windows cut by the screen edge
 */
static void test_cull_equals_unculled_frame(void)
{
    TEST(cull_equals_unculled_frame);
    static const int sizes[2][2] = {{203, 157}, {131, 97}};
    for (int s = 0; s < 2; s++) {
        iui_port_ctx *a = g_iui_port.init(sizes[s][0], sizes[s][1], "cull");
        iui_port_ctx *b = g_iui_port.init(sizes[s][0], sizes[s][1], "nocull");
        ASSERT_NOT_NULL(a);
        ASSERT_NOT_NULL(b);
        g_iui_port.configure(a);
        g_iui_port.configure(b);
        size_t bytes =
            iui_headless_get_framebuffer_stride(a) * (size_t) sizes[s][1];
        for (int frame = 0; frame < 4; frame++) {
            cull_frame(a, frame, true);
            cull_frame(b, frame, false);
            ASSERT_TRUE(memcmp(iui_headless_get_framebuffer(a),
                               iui_headless_get_framebuffer(b), bytes) == 0);
        }
        g_iui_port.shutdown(a);
        g_iui_port.shutdown(b);
    }
    PASS();
}
#endif

/* A rounded outline under a clip that holds none of it reaches the renderer
 * with no box and no arc, with the arc primitive and without
 */
static void test_cull_round_outline(void)
{
    TEST(cull_round_outline);
    for (int arcs = 0; arcs < 2; arcs++) {
        for (int cull = 0; cull < 2; cull++) {
            void *buffer = malloc(iui_min_memory_size());
            iui_context *ctx = create_test_context(buffer, true);
            ASSERT_NOT_NULL(ctx);
            ctx->no_clip_cull = !cull;
            if (!arcs)
                ctx->renderer.draw_arc = NULL;
            iui_begin_frame(ctx, 1.0f / 60.0f);
            iui_begin_window(ctx, "Round", 0, 0, 400, 300, 0);
            iui_push_edge_clip(ctx, (iui_rect_t) {300, 200, 50, 50});
            reset_counters();
            unsigned before = ctx->draw_count;
            iui_draw_round_outline(ctx, (iui_rect_t) {20, 20, 80, 40}, 8.f, 2.f,
                                   0xFFFF0000, 0xFF00FF00);
            int calls = g_draw_box_calls + g_draw_arc_calls;

            /* A culled outline stops at the bounds: it counts once, not once
             * per edge and corner
             */
            if (cull && arcs)
                ASSERT_EQ(ctx->draw_count - before, 1u);
            iui_pop_clip(ctx);
            iui_end_window(ctx);
            iui_end_frame(ctx);
            free(buffer);
            ASSERT_TRUE(cull ? calls == 0 : calls > 0);
        }
    }

    /* A corner larger than the box puts its arc beyond the box: a clip there
     * still shows it
     */
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Round", 0, 0, 400, 300, 0);
    iui_push_edge_clip(ctx, (iui_rect_t) {16, 0, 20, 20});
    reset_counters();
    iui_draw_round_outline(ctx, (iui_rect_t) {0, 0, 10, 10}, 30.f, 1.f,
                           0xFFFF0000, 0);
    ASSERT_TRUE(g_draw_arc_calls > 0);
    iui_pop_clip(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

#endif /* IUI_TEST_HOOKS */

/* A string counts as one drawn primitive, with ink bounds or without */
static void test_cull_text_counts_once(void)
{
    TEST(cull_text_counts_once);
    for (int bounds = 0; bounds < 2; bounds++) {
        void *buffer = malloc(iui_min_memory_size());
        iui_context *ctx = create_test_context(buffer, true);
        ASSERT_NOT_NULL(ctx);
        iui_ink_bounds_enable(ctx, bounds);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Count", 0, 0, 400, 300, 0);
        iui_ink_bounds_reset(ctx); /* so that the text is measured */
        unsigned before = ctx->draw_count;
        iui_text(ctx, IUI_ALIGN_LEFT, "%s", "Counted once");
        ASSERT_EQ(ctx->draw_count - before, 1u);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        free(buffer);
    }
    PASS();
}

void run_cull_tests(void)
{
    SECTION_BEGIN("Clip Culling");
#ifdef IUI_TEST_HOOKS
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_LIST)
    test_cull_list_scales_with_visible();
#endif
    test_cull_hidden_and_empty_clips();
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_LIST)
    test_cull_equals_unculled_frame();
#endif
    test_cull_round_outline();
#endif
    test_cull_text_counts_once();
    SECTION_END();
}
