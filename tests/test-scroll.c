/*
 * Scrollable Container Tests
 *
 * Tests for scroll state, scroll by/to, and scroll begin/end.
 */

#include "common.h"

/* Scroll State Tests */

static void test_scroll_state_init(void)
{
    TEST(scroll_state_init);

    iui_scroll_state scroll = {0};

    ASSERT_NEAR(scroll.scroll_x, 0.f, 0.001f);
    ASSERT_NEAR(scroll.scroll_y, 0.f, 0.001f);
    ASSERT_NEAR(scroll.content_w, 0.f, 0.001f);
    ASSERT_NEAR(scroll.content_h, 0.f, 0.001f);

    PASS();
}

static void test_scroll_by(void)
{
    TEST(scroll_by);

    iui_scroll_state scroll = {0};

    iui_scroll_by(&scroll, 10.f, 20.f);
    ASSERT_NEAR(scroll.scroll_x, 10.f, 0.001f);
    ASSERT_NEAR(scroll.scroll_y, 20.f, 0.001f);

    iui_scroll_by(&scroll, -5.f, 15.f);
    ASSERT_NEAR(scroll.scroll_x, 5.f, 0.001f);
    ASSERT_NEAR(scroll.scroll_y, 35.f, 0.001f);

    PASS();
}

static void test_scroll_to(void)
{
    TEST(scroll_to);

    iui_scroll_state scroll = {0};
    scroll.scroll_x = 50.f;
    scroll.scroll_y = 100.f;

    iui_scroll_to(&scroll, 25.f, 75.f);
    ASSERT_NEAR(scroll.scroll_x, 25.f, 0.001f);
    ASSERT_NEAR(scroll.scroll_y, 75.f, 0.001f);

    PASS();
}

static void test_scroll_null_safety(void)
{
    TEST(scroll_null_safety);

    iui_scroll_by(NULL, 10.f, 10.f);
    iui_scroll_to(NULL, 0.f, 0.f);
    test_scroll(NULL, 10.f, 10.f);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_rect_t r = {1, 1, 1, 1};
    ASSERT_FALSE(iui_scroll_begin(ctx, NULL, 200.f, 150.f, &r));
    ASSERT_NEAR(r.width, 0.f, 0.001f);
    ASSERT_NEAR(r.height, 0.f, 0.001f);

    bool scrollable = iui_scroll_end(ctx, NULL);
    ASSERT_FALSE(scrollable);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_scroll_begin_end_basic(void)
{
    TEST(scroll_begin_end_basic);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_rect_t viewport;
    ASSERT_TRUE(iui_scroll_begin(ctx, &scroll, 200.f, 150.f, &viewport));
    ASSERT_NEAR(viewport.width, 200.f, 0.001f);
    ASSERT_NEAR(viewport.height, 150.f, 0.001f);

    for (int i = 0; i < 20; i++) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Line %d", i);
        iui_newline(ctx);
    }

    bool scrollable = iui_scroll_end(ctx, &scroll);

    ASSERT_TRUE(scroll.content_h > 150.f);
    ASSERT_TRUE(scrollable);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_scroll_content_measurement(void)
{
    TEST(scroll_content_measurement);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_scroll_begin(ctx, &scroll, 200.f, 100.f, NULL);

    for (int i = 0; i < 10; i++)
        iui_newline(ctx);

    iui_scroll_end(ctx, &scroll);

    ASSERT_TRUE(scroll.content_h > 0.f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_scroll_clamping(void)
{
    TEST(scroll_clamping);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    scroll.content_h = 500.f;
    scroll.scroll_y = 1000.f;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_scroll_begin(ctx, &scroll, 200.f, 150.f, NULL);

    float max_scroll = scroll.content_h - 150.f;
    ASSERT_TRUE(scroll.scroll_y <= max_scroll + 0.001f);
    ASSERT_TRUE(scroll.scroll_y >= 0.f);

    iui_scroll_end(ctx, &scroll);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_scroll_update_input(void)
{
    TEST(scroll_update_input);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    scroll.content_h = 500.f;

    test_scroll(ctx, 0.f, 30.f);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_rect_t layout = iui_get_layout_rect(ctx);
    float viewport_x = layout.x + 100.f, viewport_y = layout.y + 75.f;
    test_mouse_pos(ctx, viewport_x, viewport_y);

    iui_scroll_begin(ctx, &scroll, 200.f, 150.f, NULL);

    ASSERT_TRUE(scroll.scroll_y >= 0.f);

    iui_scroll_end(ctx, &scroll);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_scroll_non_scrollable(void)
{
    TEST(scroll_non_scrollable);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_scroll_begin(ctx, &scroll, 200.f, 500.f, NULL);

    iui_text(ctx, IUI_ALIGN_LEFT, "Short content");
    iui_newline(ctx);
    iui_text(ctx, IUI_ALIGN_LEFT, "Only two lines");

    bool scrollable = iui_scroll_end(ctx, &scroll);

    ASSERT_FALSE(scrollable);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Scroll Interaction Tests */

static void test_scroll_wheel_interaction(void)
{
    TEST(scroll_wheel_interaction);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};

    /* Frame 1: Create scrollable content and verify scroll_by works */
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_scroll_begin(ctx, &scroll, 200.f, 100.f, NULL);
    for (int i = 0; i < 30; i++) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Line %d", i);
        iui_newline(ctx);
    }
    bool scrollable = iui_scroll_end(ctx, &scroll);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Content should be scrollable */
    ASSERT_TRUE(scrollable);
    ASSERT_TRUE(scroll.content_h > 100.f);

    /* Use iui_scroll_by directly to test scroll position changes */
    float initial_y = scroll.scroll_y;
    iui_scroll_by(&scroll, 0.f, 50.f);
    ASSERT_TRUE(scroll.scroll_y > initial_y);

    free(buffer);
    PASS();
}

/* A wheel turned down (a negative delta) scrolls toward the end of the content,
 * and one turned up scrolls back; the sign iui.h documents for
 * IUI_INPUT_SCROLL, which every port reports
 */
static void test_scroll_wheel_sign(void)
{
    TEST(scroll_wheel_sign);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    const float deltas[] = {0.f, -40.f, 0.f, 40.f};
    float seen[4];

    for (int f = 0; f < 4; f++) {
        iui_input(ctx, &(iui_input_t) {
                           .type = IUI_INPUT_MOUSE_POS, .x = 100.f, .y = 60.f});
        if (deltas[f] != 0.f)
            iui_input(
                ctx, &(iui_input_t) {.type = IUI_INPUT_SCROLL, .y = deltas[f]});
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);
        iui_scroll_begin(ctx, &scroll, 200.f, 100.f, NULL);
        for (int i = 0; i < 30; i++) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Line %d", i);
            iui_newline(ctx);
        }
        iui_scroll_end(ctx, &scroll);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        seen[f] = scroll.scroll_y;
    }

    ASSERT_NEAR(seen[0], 0.f, 0.001f);
    ASSERT_NEAR(seen[1], 40.f, 0.001f);
    ASSERT_NEAR(seen[2], 40.f, 0.001f);
    ASSERT_NEAR(seen[3], 0.f, 0.001f);

    free(buffer);
    PASS();
}

static void test_scroll_negative_clamping(void)
{
    TEST(scroll_negative_clamping);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    scroll.scroll_y = -100.f; /* Try to scroll above content */

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    iui_scroll_begin(ctx, &scroll, 200.f, 100.f, NULL);
    for (int i = 0; i < 30; i++) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Line %d", i);
        iui_newline(ctx);
    }
    iui_scroll_end(ctx, &scroll);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Scroll should be clamped to 0 */
    ASSERT_TRUE(scroll.scroll_y >= 0.f);

    free(buffer);
    PASS();
}

static void test_scroll_horizontal(void)
{
    TEST(scroll_horizontal);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};

    /* Simulate horizontal scroll input */
    test_scroll(ctx, 50.f, 0.f);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);

    test_mouse_pos(ctx, 110.f, 110.f);

    iui_scroll_begin(ctx, &scroll, 100.f, 100.f, NULL);
    /* Wide content that should enable horizontal scrolling */
    iui_text(ctx, IUI_ALIGN_LEFT,
             "Very long text content that extends beyond the viewport width");
    iui_scroll_end(ctx, &scroll);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Horizontal scroll should be tracked
     *
     * Note: actual horizontal scroll behavior depends on implementation
     */

    free(buffer);
    PASS();
}

/* A carousel restores the layout after it: items must not leave their height in
 * the layout for the widgets that follow.
 */
static void test_carousel_keeps_layout_height(void)
{
    TEST(carousel_keeps_layout_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_carousel_state carousel = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 600, 0);
    float height_before = ctx->layout.height;
    iui_carousel_begin(ctx, &carousel, 0.f, 200.f);
    iui_carousel_item(ctx, &carousel, "img", "Title");
    iui_carousel_item(ctx, &carousel, "img", "Title");
    iui_carousel_end(ctx, &carousel);
    ASSERT_NEAR(ctx->layout.height, height_before, 0.001f);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* x of the first carousel item drawn in one frame of six items in a 340dp
 * viewport
 */
static float carousel_first_x(iui_context *ctx, iui_carousel_state *car)
{
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_carousel_begin(ctx, car, 340.f, 120.f);
    for (int i = 0; i < 6; i++)
        iui_carousel_item(ctx, car, "img", "Title");
    iui_carousel_end(ctx, car);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    for (int i = 0; i < g_box_log_count; i++) {
        if (g_box_log[i].rect.width == IUI_CAROUSEL_ITEM_WIDTH &&
            g_box_log[i].rect.height == 120.f)
            return g_box_log[i].rect.x;
    }
    return -1.f;
}

/* Items run past the viewport, and scrolling moves them sideways without
 * changing their count or size
 */
static void test_carousel_items_scroll(void)
{
    TEST(carousel_items_scroll);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    iui_carousel_state car = {0};
    float x0 = carousel_first_x(ctx, &car); /* measures the content */
    ASSERT_TRUE(x0 >= 0.f);
    ASSERT_EQ(car.item_count, 6);
    ASSERT_NEAR(car.item_width, IUI_CAROUSEL_ITEM_WIDTH, 0.001f);
    ASSERT_NEAR(car.item_height, 120.f, 0.001f);

    /* The offset is clamped against the content size measured a frame ago, so
     * it settles one frame after the scroll
     */
    iui_scroll_by(&car.scroll, 100.f, 0.f);
    carousel_first_x(ctx, &car);
    float x1 = carousel_first_x(ctx, &car);
    ASSERT_NEAR(x0 - x1, 100.f, 0.5f);
    ASSERT_EQ(car.item_count, 6);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

/* One frame of a 200x100 scroll region holding @rows rows; returns its viewport
 */
static iui_rect_t scroll_rows_frame(iui_context *ctx,
                                    iui_scroll_state *scroll,
                                    int rows)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);
    iui_rect_t view;
    iui_scroll_begin(ctx, scroll, 200.f, 100.f, &view);
    for (int i = 0; i < rows; i++)
        iui_newline(ctx);
    iui_scroll_end(ctx, scroll);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return view;
}

/* A thumb drag ends when the scrollbar goes away (the content shrank), even
 * with the button still held, so content growing back during the same hold does
 * not make the thumb jump to the pointer
 */
static void test_scroll_drag_ends_without_scrollbar(void)
{
    TEST(scroll_drag_ends_without_scrollbar);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    iui_rect_t view = scroll_rows_frame(ctx, &scroll, 10);
    float thumb_x = view.x + view.width - IUI_SCROLLBAR_W * 0.5f;
    test_mouse_pos(ctx, thumb_x, view.y + 5.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    scroll_rows_frame(ctx, &scroll, 10);
    ASSERT_TRUE(ctx->scroll_dragging == &scroll);

    /* Content shrinks under the held drag: no scrollbar, no drag */
    scroll_rows_frame(ctx, &scroll, 1);
    ASSERT_NULL(ctx->scroll_dragging);

    /* It grows back while the button is still held and the pointer moves */
    test_mouse_pos(ctx, thumb_x, view.y + 90.f);
    scroll_rows_frame(ctx, &scroll, 10);
    ASSERT_NULL(ctx->scroll_dragging);
    ASSERT_NEAR(scroll.scroll_y, 0.f, 0.01f);

    free(buffer);
    PASS();
}

/* In a viewport shorter than the 20px minimum thumb, the thumb fills the track
 * instead of running past it
 */
static void test_scroll_thumb_fits_short_track(void)
{
    TEST(scroll_thumb_fits_short_track);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    iui_rect_t view = {0};
    for (int frame = 0; frame < 2; frame++) {
        reset_counters();
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);
        iui_scroll_begin(ctx, &scroll, 200.f, 12.f, &view);
        for (int i = 0; i < 10; i++)
            iui_newline(ctx);
        iui_scroll_end(ctx, &scroll);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    /* The thumb is the last box the scroll region draws */
    ASSERT_TRUE(g_last_box_h <= view.height + 0.01f);
    ASSERT_TRUE(g_last_box_y >= view.y - 0.01f);

    free(buffer);
    PASS();
}

/* Pressing a thumb that fills a short track (no travel) leaves the scroll
 * position alone instead of jumping to the top.
 */
static void test_scroll_short_thumb_press_keeps_offset(void)
{
    TEST(scroll_short_thumb_press_keeps_offset);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    iui_rect_t view = {0};
    for (int frame = 0; frame < 4; frame++) {
        if (frame == 1)
            iui_scroll_to(&scroll, 0.f, 30.f);
        if (frame == 2) {
            test_mouse_pos(ctx, view.x + view.width - 2.f, view.y + 6.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        if (frame == 3)
            test_mouse_pos(ctx, view.x + view.width - 2.f, view.y + 2.f);
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "test", 10, 10, 400, 300, 0);
        iui_scroll_begin(ctx, &scroll, 200.f, 12.f, &view);
        for (int i = 0; i < 10; i++)
            iui_newline(ctx);
        iui_scroll_end(ctx, &scroll);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    free(buffer);

    ASSERT_NEAR(scroll.scroll_y, 30.f, 0.01f);
    PASS();
}

/* Two scroll regions of 10 rows above each other; @a and @b receive their
 * viewports.
 */
static void two_regions_frame(iui_context *ctx,
                              iui_scroll_state *sa,
                              iui_scroll_state *sb,
                              iui_rect_t *a,
                              iui_rect_t *b)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "test", 10, 10, 400, 400, 0);
    iui_scroll_state *states[] = {sa, sb};
    iui_rect_t *views[] = {a, b};
    for (int r = 0; r < 2; r++) {
        iui_scroll_begin(ctx, states[r], 200.f, 80.f, views[r]);
        for (int i = 0; i < 10; i++)
            iui_newline(ctx);
        iui_scroll_end(ctx, states[r]);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* The wheel scrolls the region under the pointer, even when a press elsewhere
 * arrives in the same frame.
 */
static void test_scroll_wheel_at_pointer_not_press(void)
{
    TEST(scroll_wheel_at_pointer_not_press);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state sa = {0}, sb = {0};
    iui_rect_t a, b;
    two_regions_frame(ctx, &sa, &sb, &a, &b);
    two_regions_frame(ctx, &sa, &sb, &a, &b);

    /* Pressed in A, moved into B, then the wheel */
    test_mouse_pos(ctx, a.x + 20.f, a.y + 20.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_pos(ctx, b.x + 20.f, b.y + 20.f);
    test_scroll(ctx, 0.f, -30.f);
    two_regions_frame(ctx, &sa, &sb, &a, &b);
    free(buffer);

    ASSERT_NEAR(sa.scroll_y, 0.f, 0.01f);
    ASSERT_TRUE(sb.scroll_y > 0.f);
    PASS();
}

void run_scroll_tests(void)
{
    SECTION_BEGIN("Scrollable Container");
    test_scroll_state_init();
    test_scroll_by();
    test_scroll_to();
    test_scroll_null_safety();
    test_scroll_begin_end_basic();
    test_scroll_content_measurement();
    test_scroll_clamping();
    test_scroll_update_input();
    test_scroll_non_scrollable();
    /* Interaction tests */
    test_scroll_wheel_interaction();
    test_scroll_wheel_sign();
    test_scroll_negative_clamping();
    test_scroll_horizontal();
    test_carousel_keeps_layout_height();
    test_carousel_items_scroll();
    test_scroll_drag_ends_without_scrollbar();
    test_scroll_thumb_fits_short_track();
    test_scroll_wheel_at_pointer_not_press();
    test_scroll_short_thumb_press_keeps_offset();
    SECTION_END();
}
