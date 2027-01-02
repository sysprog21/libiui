/*
 * Layout System Tests
 *
 * Tests for grid layout, window auto-sizing, and spacing snap. Box container
 * tests are in test-box.c.
 */

#include "common.h"

/* Grid Layout Tests */

#if defined(CONFIG_MODULE_BASIC)
static void test_grid_basic(void)
{
    TEST(grid_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 3,
                                                .cell_w = 50.0f,
                                                .cell_h = 30.0f,
                                                .pad = 5.0f});
    iui_rect_t r = iui_get_layout_rect(ctx);
    /* First cell should have positive dimensions matching cell size */
    ASSERT_NEAR(r.width, 50.0f, 0.001f);
    ASSERT_NEAR(r.height, 30.0f, 0.001f);

    for (int i = 0; i < 9; i++) {
        iui_button(ctx, &(iui_button_options) {.label = "X",
                                               .alignment = IUI_ALIGN_CENTER});
        r = iui_layout_next(ctx, NULL);
        /* Each advanced cell should also have cell dimensions */
        ASSERT_NEAR(r.width, 50.0f, 0.001f);
        ASSERT_NEAR(r.height, 30.0f, 0.001f);
    }

    iui_layout_end(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 9);

    free(buffer);
    PASS();
}
#endif

static void test_grid_zero_cols(void)
{
    TEST(grid_zero_cols);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Zero cols: nothing opens, so there is nothing to end */
    ASSERT_FALSE(
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                    .cols = 0,
                                                    .cell_w = 50.0f,
                                                    .cell_h = 30.0f,
                                                    .pad = 5.0f}));
    ASSERT_FALSE(ctx->in_grid);
    iui_rect_t r = iui_layout_next(ctx, NULL);
    ASSERT_NEAR(r.width, 0.0f, 0.001f);
    ASSERT_NEAR(r.height, 0.0f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Window Auto-sizing Tests */

static void test_window_autosize_expands_to_content(void)
{
    TEST(window_autosize_expands_to_content);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: Window starts at 300px, content requires 450px */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Auto", 0, 0, 300, 200, IUI_WINDOW_AUTO_SIZE);

    /* Report content requirement larger than window */
    iui_require_content_width(ctx, 450.0f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* After frame 1: min_width should be updated to fit content
     *
     * content (450) + padding*4 (32) = 482, but also consider title min
     */
    const iui_window *w = &ctx->windows[0];
    ASSERT_TRUE(w->min_width >= 450.0f); /* Should accommodate content */

    /* Frame 2: Window should auto-expand */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Auto", 0, 0, 300, 200, IUI_WINDOW_AUTO_SIZE);

    /* Width should have expanded to min_width */
    ASSERT_TRUE(w->width >= 450.0f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_window_autosize_only_grows(void)
{
    TEST(window_autosize_only_grows);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: Start at 400px, report small content */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "NoShrink", 0, 0, 400, 200, IUI_WINDOW_AUTO_SIZE);

    iui_require_content_width(ctx, 100.0f); /* Small content */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    const iui_window *w = &ctx->windows[0];
    float width_after_frame1 = w->width;

    /* Frame 2: Window should NOT shrink */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "NoShrink", 0, 0, 400, 200, IUI_WINDOW_AUTO_SIZE);

    /* Width should remain at original size (400), not shrink */
    ASSERT_TRUE(w->width >= 400.0f);
    ASSERT_NEAR(w->width, width_after_frame1, 1.0f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_window_no_autosize_ignores_content_width(void)
{
    TEST(window_no_autosize_ignores_content_width);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: Window without auto-size flags */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Manual", 0, 0, 300, 200, 0); /* No auto-size flags */

    iui_require_content_width(ctx, 500.0f); /* Large content */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    const iui_window *w = &ctx->windows[0];

    /* Frame 2: Width should NOT expand (no auto-size) */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Manual", 0, 0, 300, 200, 0);

    /* Width should remain at 300, not expand */
    ASSERT_NEAR(w->width, 300.0f, 1.0f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_grid_reports_width_requirement(void)
{
    TEST(grid_reports_width_requirement);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Grid", 0, 0, 200, 200, IUI_WINDOW_AUTO_SIZE);

    /* 4 cols x 60px + 3 gaps x 5px = 255px required */
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 4,
                                                .cell_w = 60.0f,
                                                .cell_h = 30.0f,
                                                .pad = 5.0f});
    iui_layout_end(ctx);

    /* Check that content width was reported */
    float expected = 4.0f * 60.0f + 3.0f * 5.0f; /* 255 */
    ASSERT_TRUE(ctx->window_content_min_width >= expected - 1.0f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_spacing_snap(void)
{
    TEST(spacing_snap);
    float result = iui_spacing_snap(10.3f);
    /* 10.3 / 4 = 2.575, roundf(2.575) = 3, 3 * 4 = 12 */
    ASSERT_NEAR(result, 12.0f, 0.001f);

    result = iui_spacing_snap(10.0f);

    /* roundf() rounds away from zero on halfway:
     *   10.0 / 4 = 2.5, roundf(2.5) = 3, 3 * 4 = 12
     */
    ASSERT_NEAR(result, 12.0f, 0.001f);

    result = iui_spacing_snap(2.0f);

    /* roundf() rounds away from zero on halfway:
     *   2.0 / 4 = 0.5, roundf(0.5) = 1, 1 * 4 = 4
     */
    ASSERT_NEAR(result, 4.0f, 0.001f);

    PASS();
}

static void test_grid_restores_layout(void)
{
    TEST(grid_restores_layout);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Capture pre-grid layout state */
    iui_rect_t before = iui_get_layout_rect(ctx);
    float row_h_before = ctx->row_height;

    ASSERT_TRUE(before.width > 0);
    ASSERT_TRUE(row_h_before > 0);

    /* Grid with different cell dimensions should NOT clobber parent state */
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 2,
                                                .cell_w = 80.0f,
                                                .cell_h = 40.0f,
                                                .pad = 4.0f});
    iui_layout_next(ctx, NULL);
    iui_layout_end(ctx);

    /* After grid: x and width should be restored, y should advance past grid */
    iui_rect_t after = iui_get_layout_rect(ctx);
    ASSERT_NEAR(after.x, before.x, 0.001f);
    ASSERT_NEAR(after.width, before.width, 0.001f);
    ASSERT_TRUE(after.y > before.y); /* advanced past grid */

    /* row_height should be restored, not hardcoded to font_height * 1.5 */
    ASSERT_NEAR(ctx->row_height, row_h_before, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Remaining Height Tests */

#if defined(CONFIG_MODULE_CONTAINER)
/* iui_get_remaining_height() measures from the layout cursor to the bottom of
 * the window's content clip (window bottom minus one padding), shrinks as rows
 * are added, ignores a nested scroll region's clip, and is 0 past the bottom or
 * outside a window.
 */
static void test_remaining_height(void)
{
    TEST(remaining_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_EQ(iui_get_remaining_height(ctx), 0.f);
    ASSERT_EQ(iui_get_remaining_height(NULL), 0.f);

    iui_begin_window(ctx, "Test", 50, 60, 400, 300, 0);
    float bottom = 60.f + 300.f - ctx->padding;
    iui_rect_t row = iui_get_layout_rect(ctx);
    ASSERT_NEAR(iui_get_remaining_height(ctx), bottom - row.y, 0.001f);

    iui_newline(ctx);
    iui_rect_t next = iui_get_layout_rect(ctx);
    ASSERT_TRUE(next.y > row.y);
    ASSERT_NEAR(iui_get_remaining_height(ctx), bottom - next.y, 0.001f);

    /* A 40px scroll viewport does not limit it */
    iui_scroll_state scroll = {0};
    iui_scroll_begin(ctx, &scroll, 100.f, 40.f, NULL);
    ASSERT_NEAR(iui_get_remaining_height(ctx), bottom - next.y, 0.001f);
    ASSERT_TRUE(iui_get_remaining_height(ctx) > 40.f);
    iui_scroll_end(ctx, &scroll);

    for (int i = 0; i < 40; i++)
        iui_newline(ctx);
    ASSERT_TRUE(iui_get_layout_rect(ctx).y > bottom);
    ASSERT_EQ(iui_get_remaining_height(ctx), 0.f);

    iui_end_window(ctx);
    ASSERT_EQ(iui_get_remaining_height(ctx), 0.f);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

/* Test Suite Runner Draw windows A at (0, 0) and B at (300, 0) and return the
 * position of B, and of A in @a.
 */
static iui_vec2 two_windows_frame(iui_context *ctx, iui_vec2 *a)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "A", 0, 0, 200, 150, 0);
    *a = ctx->current_window->pos;
    iui_end_window(ctx);
    iui_begin_window(ctx, "B", 300, 0, 200, 150, 0);
    iui_vec2 b = ctx->current_window->pos;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return b;
}

/* The release of a window drag and a press on another title bar delivered in
 * one frame: the release ends the first drag only, the second keeps going.
 */
static void test_release_keeps_new_window_drag(void)
{
    TEST(release_keeps_new_window_drag);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_vec2 a, b;
    two_windows_frame(ctx, &a);
    float title_y = ctx->padding + ctx->row_height * 0.5f;

    /* Drag A by 20 */
    test_mouse_pos(ctx, 100.f, title_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    two_windows_frame(ctx, &a);
    test_mouse_pos(ctx, 120.f, title_y);
    two_windows_frame(ctx, &a);
    float a_moved = a.x;

    /* Release A and press on B's title in one frame */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 400.f, title_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    two_windows_frame(ctx, &a);
    test_mouse_pos(ctx, 430.f, title_y + 10.f);
    b = two_windows_frame(ctx, &a);
    free(buffer);

    ASSERT_NEAR(a_moved, 20.f, 0.01f);
    ASSERT_NEAR(a.x, 20.f, 0.01f);
    ASSERT_NEAR(b.x, 330.f, 0.01f);
    ASSERT_NEAR(b.y, 10.f, 0.01f);
    PASS();
}

void run_layout_tests(void)
{
    SECTION_BEGIN("Layout System");
#if defined(CONFIG_MODULE_BASIC)
    test_grid_basic();
#endif
    test_grid_zero_cols();
    test_spacing_snap();
    /* Window auto-sizing tests */
    test_window_autosize_expands_to_content();
    test_window_autosize_only_grows();
    test_window_no_autosize_ignores_content_width();
    test_grid_reports_width_requirement();
    test_grid_restores_layout();
#if defined(CONFIG_MODULE_CONTAINER)
    test_remaining_height();
#endif
    test_release_keeps_new_window_drag();
    SECTION_END();
}
