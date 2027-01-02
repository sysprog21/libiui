/*
 * Chip Component Tests
 *
 * Tests for assist, filter, input, and suggestion chips.
 */

#include "common.h"

/* Chip Component Tests */

static void test_chip_assist_basic(void)
{
    TEST(chip_assist_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    bool clicked =
        iui_chip(ctx, "Add event", IUI_CHIP_ASSIST, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    clicked =
        iui_chip(ctx, "Settings", IUI_CHIP_ASSIST, "settings", NULL).activated;
    ASSERT_FALSE(clicked);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_chip_filter_states(void)
{
    TEST(chip_filter_states);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool selected_false = false;
    bool selected_true = true;

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_chip(ctx, "Unselected", IUI_CHIP_FILTER, NULL, &selected_false);
    ASSERT_FALSE(selected_false);

    iui_chip(ctx, "Selected", IUI_CHIP_FILTER, NULL, &selected_true);
    ASSERT_TRUE(selected_true);

    bool clicked =
        iui_chip(ctx, "NoPtr", IUI_CHIP_FILTER, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_chip_input_removal(void)
{
    TEST(chip_input_removal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool removed = false;

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_chip(ctx, "user@example.com", IUI_CHIP_INPUT, NULL, &removed);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_FALSE(removed);

    free(buffer);
    PASS();
}

/* An input chip may be drawn without a removed flag: a press on its remove icon
 * is then ignored instead of written through NULL. The same sweep with a flag
 * proves the presses reach the icon.
 */
static void test_chip_input_without_flag(void)
{
    TEST(chip_input_without_flag);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool hit = false;
    for (int pass = 0; pass < 2; pass++) {
        for (float x = 0.f; x < 400.f; x += 4.f) {
            bool removed = false;
            iui_begin_frame(ctx, 1.0f / 60.0f);
            iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
            iui_rect_t row = iui_get_layout_rect(ctx);
            test_mouse_pos(ctx, x, row.y + row.height * 0.5f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
            iui_chip(ctx, "Input", IUI_CHIP_INPUT, NULL,
                     pass ? &removed : NULL);
            iui_end_window(ctx);
            iui_end_frame(ctx);
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
            hit |= removed;
        }
    }
    ASSERT_TRUE(hit);

    free(buffer);
    PASS();
}

static void test_chip_suggestion_basic(void)
{
    TEST(chip_suggestion_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    bool clicked =
        iui_chip(ctx, "Try this", IUI_CHIP_SUGGESTION, NULL, NULL).activated;
    ASSERT_FALSE(clicked);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Every chip type takes a leading icon through the merged call: the label moves
 * right by the icon and its gap, and an icon stroke is drawn in a visible
 * color.
 */
static void test_chip_suggestion_icon(void)
{
    TEST(chip_suggestion_icon);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    float text_x[2];
    for (int with_icon = 0; with_icon < 2; with_icon++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        reset_counters();
        iui_chip(ctx, "Try this", IUI_CHIP_SUGGESTION, with_icon ? "add" : NULL,
                 NULL);
        text_x[with_icon] = g_last_text_x;
        if (with_icon) {
            ASSERT_TRUE(g_draw_line_calls > 0);
            ASSERT_EQ(g_last_line_color, ctx->colors.primary);
        }
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    ASSERT_NEAR(text_x[1] - text_x[0],
                IUI_CHIP_ICON_SIZE + IUI_CHIP_ICON_LABEL_GAP -
                    (IUI_CHIP_PADDING_H - IUI_CHIP_PADDING_H_ICON),
                0.01f);

    free(buffer);
    PASS();
}

static void test_chip_null_context(void)
{
    TEST(chip_null_context);

    bool clicked =
        iui_chip(NULL, "Test", IUI_CHIP_ASSIST, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    clicked = iui_chip(NULL, "Test", IUI_CHIP_FILTER, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    bool removed = false;
    clicked = iui_chip(NULL, "Test", IUI_CHIP_INPUT, NULL, &removed).activated;
    ASSERT_FALSE(clicked);

    clicked = iui_chip(NULL, "Test", IUI_CHIP_SUGGESTION, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    PASS();
}

static void test_chip_null_label(void)
{
    TEST(chip_null_label);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    bool clicked = iui_chip(ctx, NULL, IUI_CHIP_ASSIST, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    clicked = iui_chip(ctx, NULL, IUI_CHIP_SUGGESTION, NULL, NULL).activated;
    ASSERT_FALSE(clicked);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_chip_outside_window(void)
{
    TEST(chip_outside_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    bool clicked = iui_chip(ctx, "Test", IUI_CHIP_ASSIST, NULL, NULL).activated;
    ASSERT_FALSE(clicked);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_chip_in_box_layout(void)
{
    TEST(chip_in_box_layout);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_layout_begin(
        ctx, &(iui_layout_opts_t) {.child_count = 3, .cross = 40, .gap = 8});
    iui_layout_next(ctx, NULL);
    iui_chip(ctx, "One", IUI_CHIP_ASSIST, NULL, NULL);
    iui_layout_next(ctx, NULL);
    iui_chip(ctx, "Two", IUI_CHIP_ASSIST, NULL, NULL);
    iui_layout_next(ctx, NULL);
    iui_chip(ctx, "Three", IUI_CHIP_ASSIST, NULL, NULL);
    iui_layout_end(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_chip_outline_fallback(void)
{
    TEST(chip_outline_fallback);

    /* Test chips render correctly in light theme without crashing */
    void *buffer1 = malloc(iui_min_memory_size());
    iui_context *ctx1 = create_test_context(buffer1, false);
    ASSERT_NOT_NULL(ctx1);

    iui_begin_frame(ctx1, 1.0f / 60.0f);
    iui_begin_window(ctx1, "Test", 0, 0, 400, 300, 0);
    bool selected = false;
    iui_chip(ctx1, "Outline", IUI_CHIP_FILTER, NULL, &selected);
    bool removed = false;
    iui_chip(ctx1, "Input", IUI_CHIP_INPUT, NULL, &removed);
    iui_end_window(ctx1);
    iui_end_frame(ctx1);

    /* Verify state unchanged without user interaction */
    ASSERT_FALSE(selected);
    ASSERT_FALSE(removed);
    free(buffer1);

    /* Test chips render correctly in dark theme without crashing */
    void *buffer2 = malloc(iui_min_memory_size());
    iui_context *ctx2 = create_test_context(buffer2, true);
    ASSERT_NOT_NULL(ctx2);

    iui_begin_frame(ctx2, 1.0f / 60.0f);
    iui_begin_window(ctx2, "Test", 0, 0, 400, 300, 0);
    selected = false;
    iui_chip(ctx2, "Outline", IUI_CHIP_FILTER, NULL, &selected);
    removed = false;
    iui_chip(ctx2, "Input", IUI_CHIP_INPUT, NULL, &removed);
    iui_end_window(ctx2);
    iui_end_frame(ctx2);

    /* Verify state unchanged in dark theme too */
    ASSERT_FALSE(selected);
    ASSERT_FALSE(removed);
    free(buffer2);

    PASS();
}

/* Chip Interaction Tests */

static void test_chip_assist_click(void)
{
    TEST(chip_assist_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: Render chip to get its bounds */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    reset_counters();
    iui_chip(ctx, "Click me", IUI_CHIP_ASSIST, NULL, NULL);
    iui_rect_t chip_bounds = test_get_last_widget_bounds();
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 2: Click on the chip */
    float click_x = chip_bounds.x + chip_bounds.width / 2;
    float click_y = chip_bounds.y + chip_bounds.height / 2;
    test_mouse_pos(ctx, click_x, click_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    bool clicked =
        iui_chip(ctx, "Click me", IUI_CHIP_ASSIST, NULL, NULL).activated;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Chip should report click */
    ASSERT_TRUE(clicked);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    free(buffer);
    PASS();
}

static void test_chip_filter_toggle(void)
{
    TEST(chip_filter_toggle);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool selected = false;

    /* Frame 1: Render chip to get its bounds */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    reset_counters();
    iui_chip(ctx, "Filter", IUI_CHIP_FILTER, NULL, &selected);
    iui_rect_t chip_bounds = test_get_last_widget_bounds();
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(selected);

    /* Frame 2: Click to toggle on */
    float click_x = chip_bounds.x + chip_bounds.width / 2;
    float click_y = chip_bounds.y + chip_bounds.height / 3;
    test_mouse_pos(ctx, click_x, click_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_chip(ctx, "Filter", IUI_CHIP_FILTER, NULL, &selected);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Should now be selected */
    ASSERT_TRUE(selected);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    free(buffer);
    PASS();
}

/* One frame of a chip of @type in a 400px window with the pointer at (@x, @y)
 * and the left button held when @down
 */
static iui_value_result chip_result_frame(iui_context *ctx,
                                          iui_chip_type_t type,
                                          bool *value,
                                          bool down,
                                          float x,
                                          float y,
                                          iui_rect_t *bounds)
{
    test_mouse_pos(ctx, x, y);
    test_mouse_buttons(ctx, down ? IUI_MOUSE_LEFT : 0,
                       down ? 0 : IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    reset_counters();
    iui_value_result r = iui_chip(ctx, "Chip", type, NULL, value);
    if (bounds)
        *bounds = test_get_last_widget_bounds();
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* A click on a chip body activates every chip type; only a click that changes a
 * value also changes and commits: a filter chip toggling. An assist chip and a
 * filter chip without a flag have no value to change.
 */
static void test_chip_value_result(void)
{
    TEST(chip_value_result);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t b;
    bool flag = false;
    iui_value_result r =
        chip_result_frame(ctx, IUI_CHIP_FILTER, &flag, false, 790.f, 590.f, &b);
    ASSERT_FALSE(r.activated || r.changed || r.committed);

    float cx = b.x + b.width * 0.5f, cy = b.y + b.height * 0.5f;
    r = chip_result_frame(ctx, IUI_CHIP_FILTER, &flag, true, cx, cy, NULL);
    ASSERT_TRUE(flag && r.activated && r.changed && r.committed);
    chip_result_frame(ctx, IUI_CHIP_FILTER, &flag, false, 790.f, 590.f, NULL);

    r = chip_result_frame(ctx, IUI_CHIP_FILTER, NULL, true, cx, cy, NULL);
    ASSERT_TRUE(r.activated);
    ASSERT_FALSE(r.changed || r.committed);
    chip_result_frame(ctx, IUI_CHIP_FILTER, NULL, false, 790.f, 590.f, NULL);

    chip_result_frame(ctx, IUI_CHIP_ASSIST, NULL, false, 790.f, 590.f, &b);
    r = chip_result_frame(ctx, IUI_CHIP_ASSIST, NULL, true,
                          b.x + b.width * 0.5f, b.y + b.height * 0.5f, NULL);
    ASSERT_TRUE(r.activated);
    ASSERT_FALSE(r.changed || r.committed);
    chip_result_frame(ctx, IUI_CHIP_ASSIST, NULL, false, 790.f, 590.f, NULL);

    free(buffer);
    PASS();
}

/* A click on the body of an input chip activates it and removes nothing */
static void test_chip_input_body_click(void)
{
    TEST(chip_input_body_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t b;
    bool removed = true;
    chip_result_frame(ctx, IUI_CHIP_INPUT, &removed, false, 790.f, 590.f, &b);
    ASSERT_FALSE(removed);
    iui_value_result r =
        chip_result_frame(ctx, IUI_CHIP_INPUT, &removed, true, b.x + 8.f,
                          b.y + b.height * 0.5f, NULL);
    ASSERT_TRUE(r.activated);
    ASSERT_FALSE(removed || r.changed || r.committed);

    free(buffer);
    PASS();
}

/* A click on the remove icon of an input chip removes it without activating the
 * body
 */
static void test_chip_input_remove_click(void)
{
    TEST(chip_input_remove_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t b;
    bool removed = false;
    chip_result_frame(ctx, IUI_CHIP_INPUT, &removed, false, 790.f, 590.f, &b);
    iui_value_result r =
        chip_result_frame(ctx, IUI_CHIP_INPUT, &removed, true,
                          b.x + b.width - 14.f, b.y + b.height * 0.5f, NULL);
    ASSERT_TRUE(removed && r.changed && r.committed);
    ASSERT_FALSE(r.activated);

    free(buffer);
    PASS();
}

static void test_chip_click_outside(void)
{
    TEST(chip_click_outside);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: Render chip to get its bounds */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    reset_counters();
    iui_chip(ctx, "Test", IUI_CHIP_ASSIST, NULL, NULL);
    iui_rect_t chip_bounds = test_get_last_widget_bounds();
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 2: Click outside the chip */
    float click_x = chip_bounds.x + chip_bounds.width + 100;
    float click_y = chip_bounds.y + chip_bounds.height + 100;
    test_mouse_pos(ctx, click_x, click_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    bool clicked = iui_chip(ctx, "Test", IUI_CHIP_ASSIST, NULL, NULL).activated;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Should not be clicked */
    ASSERT_FALSE(clicked);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

void run_chip_tests(void)
{
    SECTION_BEGIN("Chip Component");
    test_chip_assist_basic();
    test_chip_filter_states();
    test_chip_input_removal();
    test_chip_input_without_flag();
    test_chip_suggestion_basic();
    test_chip_suggestion_icon();
    test_chip_null_context();
    test_chip_null_label();
    test_chip_outside_window();
    test_chip_in_box_layout();
    test_chip_outline_fallback();
    /* Interaction tests */
    test_chip_assist_click();
    test_chip_filter_toggle();
    test_chip_value_result();
    test_chip_input_body_click();
    test_chip_input_remove_click();
    test_chip_click_outside();
    SECTION_END();
}
