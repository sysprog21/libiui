/*
 * Widget Edge Case Tests
 *
 * Tests for widget boundary conditions and error handling.
 */

#include "common.h"

/* Slider Edge Cases */

static void test_slider_min_equals_max(void)
{
    TEST(slider_min_equals_max);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* An empty range has no track: the value passes through and nothing is
     * drawn for it.
     */
    reset_counters();
    float value = 42.0f;
    iui_slider(
        ctx, &value, 50.0f, 50.0f, 1.0f,
        &(iui_slider_options) {.start_text = "Test", .value_format = "%.0f"});
    ASSERT_EQ(value, 42.0f);
    ASSERT_EQ(g_draw_box_calls, 0);
    ASSERT_EQ(g_draw_text_calls, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_component_state_functions(void)
{
    TEST(component_state_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_rect_t bounds = {10.0f, 10.0f, 100.0f, 30.0f};
    iui_state_t state = iui_get_component_state(ctx, bounds, false);
    ASSERT_TRUE(state == IUI_STATE_DEFAULT || state == IUI_STATE_HOVERED);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_min_greater_than_max(void)
{
    TEST(slider_min_greater_than_max);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* An inverted range is rejected: the value is returned unchanged, even one
     * outside both bounds, instead of being clamped against them.
     */
    reset_counters();
    float value = 50.0f;
    iui_slider(
        ctx, &value, 100.0f, 0.0f, 1.0f,
        &(iui_slider_options) {.start_text = "Test", .value_format = "%.0f"});
    ASSERT_EQ(value, 50.0f);
    value = test_slider_value(ctx, -7.5f, 100.0f, 0.0f, 1.0f, NULL);
    ASSERT_EQ(value, -7.5f);
    ASSERT_EQ(g_draw_box_calls, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_step_larger_than_range(void)
{
    TEST(slider_step_larger_than_range);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* With no interaction, a step wider than the range snaps the value to the
     * nearest step multiple (0) and keeps it inside [min, max].
     */
    float value = 5.0f;
    iui_slider(
        ctx, &value, 0.0f, 10.0f, 100.0f,
        &(iui_slider_options) {.start_text = "Test", .value_format = "%.0f"});
    ASSERT_EQ(value, 0.0f);
    iui_newline(ctx);
    value = test_slider_value(ctx, 60.0f, 0.0f, 10.0f, 100.0f, NULL);
    ASSERT_EQ(value, 0.0f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Without a press, the slider returns its input clamped to [min, max] and
 * rounded to the step, so a caller that writes the result back sees no drift.
 */
static void test_slider_returns_untouched_value(void)
{
    BEGIN_TEST_WINDOW(slider_returns_untouched_value);
    test_mouse_pos(ctx, 1000.f, 1000.f);

    /* Continuous values round-trip through the thumb position */
    ASSERT_NEAR(test_slider_value(ctx, 30.f, 0.f, 100.f, 0.f, NULL), 30.f,
                1e-3);
    iui_newline(ctx);
    ASSERT_EQ(test_slider_value(ctx, 30.f, 0.f, 100.f, 10.f, NULL), 30.f);
    iui_newline(ctx);
    ASSERT_EQ(test_slider_value(ctx, 33.f, 0.f, 100.f, 10.f, NULL), 30.f);
    iui_newline(ctx);
    ASSERT_EQ(test_slider_value(ctx, 150.f, 0.f, 100.f, 0.f, NULL), 100.f);
    iui_newline(ctx);
    ASSERT_EQ(test_slider_value(ctx, -5.f, 0.f, 100.f, 0.f, NULL), 0.f);
    iui_newline(ctx);
    ASSERT_NEAR(test_slider_value(ctx, 0.25f, 0.f, 1.f, 0.f, NULL), 0.25f,
                1e-5);

    END_TEST_WINDOW();
}

/* Steps count from @min: with min = 3 and step = 2 the values are 3, 5, 7. */
static void test_slider_step_anchored_at_min(void)
{
    BEGIN_TEST_WINDOW(slider_step_anchored_at_min);
    test_mouse_pos(ctx, 1000.f, 1000.f);

    ASSERT_EQ(test_slider_value(ctx, 3.f, 3.f, 10.f, 2.f, NULL), 3.f);
    iui_newline(ctx);
    ASSERT_EQ(test_slider_value(ctx, 5.f, 3.f, 10.f, 2.f, NULL), 5.f);

    END_TEST_WINDOW();
}

/* Segmented Control Edge Cases */

static void test_segmented_empty_entries(void)
{
    TEST(segmented_empty_entries);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    uint32_t selected = 0;
    iui_segmented(ctx, NULL, 0, &selected);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Hover layers drawn while the pointer sweeps a row of three segments */
static int segmented_hover_layers(iui_context *ctx, uint32_t selected)
{
    const char *entries[] = {"A", "B", "C"};
    uint32_t layer = test_hover_layer_color(ctx);
    int total = 0;
    for (int x = 20; x < 400; x += 20) {
        test_mouse_pos(ctx, (float) x, 60.f);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 100, 0);
        g_box_log_count = 0;
        iui_segmented(ctx, entries, 3, &selected);
        total += test_count_boxes_of(layer);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    return total;
}

/* Only an unselected segment shows the hover layer: with one of the three
 * selected the sweep meets fewer layers than with none
 */
static void test_segmented_hover_skips_selected(void)
{
    TEST(segmented_hover_skips_selected);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    int none = segmented_hover_layers(ctx, 100);
    int one = segmented_hover_layers(ctx, 1);
    ASSERT_TRUE(one > 0);
    ASSERT_TRUE(none > one);

    free(buffer);
    PASS();
}

static void test_segmented_selected_out_of_range(void)
{
    TEST(segmented_selected_out_of_range);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    const char *entries[] = {"A", "B", "C"};
    uint32_t selected = 100;
    iui_segmented(ctx, entries, 3, &selected);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Edit Field Edge Cases */

#if defined(CONFIG_MODULE_INPUT)
static void test_edit_cursor_beyond_length(void)
{
    TEST(edit_cursor_beyond_length);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Hello";
    iui_edit_state cursor = {.cursor = 100};

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_edit_empty_buffer(void)
{
    TEST(edit_empty_buffer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    char text_buf[32] = "";
    iui_edit_state cursor = {0};
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_edit_buffer_size_one(void)
{
    TEST(edit_buffer_size_one);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);

    char text_buf[1] = "";
    iui_edit_state cursor = {0};
    iui_textfield(ctx, text_buf, 1, &cursor, NULL);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_char(ctx, 'A');

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, 1, &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_EQ(text_buf[0], '\0');

    free(buffer);
    PASS();
}
#endif

/* Widgets Outside Window */

#if defined(CONFIG_MODULE_INPUT)
static void test_widgets_outside_window(void)
{
    TEST(widgets_outside_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);

    iui_text(ctx, IUI_ALIGN_LEFT, "Test");
    iui_newline(ctx);
    iui_divider(ctx);

    static bool b = false;
    static iui_checkbox_state_t check = IUI_CHECKBOX_UNCHECKED;
    iui_switch(ctx, "Toggle", &b, NULL, NULL);
    iui_checkbox(ctx, "Check", &check);

    static int r = 0;
    iui_radio(ctx, "Radio", &r, 0);

    static float v = 0.0f;
    iui_slider(
        ctx, &v, 0.0f, 100.0f, 1.0f,
        &(iui_slider_options) {.start_text = "Slider", .value_format = "%.0f"});

    iui_button(ctx, &(iui_button_options) {.label = "Button",
                                           .alignment = IUI_ALIGN_CENTER});

    static char buf[32] = "";
    static iui_edit_state cursor = {0};
    iui_textfield(ctx, buf, sizeof(buf), &cursor, NULL);

    const char *entries[] = {"A", "B"};
    static uint32_t sel = 0;
    iui_segmented(ctx, entries, 2, &sel);

    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 2,
                                                .cell_w = 50.0f,
                                                .cell_h = 30.0f,
                                                .pad = 5.0f});
    iui_layout_next(ctx, NULL);
    iui_layout_end(ctx);

    iui_layout_begin(ctx,
                     &(iui_layout_opts_t) {.child_count = 2, .cross = 30.0f});
    iui_layout_next(ctx, NULL);
    iui_layout_end(ctx);

    iui_layout_begin(ctx, &(iui_layout_opts_t) {
                              .child_count = 2, .cross = 30.0f, .gap = 4.0f});
    iui_layout_next(ctx, NULL);
    iui_layout_end(ctx);

    iui_end_frame(ctx);

    ASSERT_EQ(g_draw_box_calls, 0);
    ASSERT_EQ(g_draw_text_calls, 0);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_INPUT)
/* Widget entry points accept a NULL context like the rest of the API */
static void test_widgets_null_context(void)
{
    TEST(widgets_null_context);
    iui_range_slider_state range = {.value_low = 10.f, .value_high = 20.f};
    bool flag = false;
    int choice = 0;

    ASSERT_NEAR(test_slider_value(NULL, 5.f, 0.f, 10.f, 1.f, NULL), 5.f,
                0.001f);
    ASSERT_FALSE(iui_range_slider(NULL, &range, 0.f, 100.f, 1.f, NULL).changed);
    ASSERT_FALSE(
        iui_button(NULL, &(iui_button_options) {.label = "B",
                                                .alignment = IUI_ALIGN_LEFT,
                                                .style = IUI_BUTTON_FILLED}));
    iui_progress_linear(NULL, 1.f, 2.f, false);
    iui_progress_circular(NULL, 1.f, 2.f, 24.f, false);
    ASSERT_FALSE(iui_switch(NULL, "S", &flag, NULL, NULL).changed);
    iui_checkbox_state_t state = IUI_CHECKBOX_UNCHECKED;
    ASSERT_FALSE(iui_checkbox(NULL, "C", &state).changed);
    ASSERT_FALSE(iui_radio(NULL, "R", &choice, 1).activated);
    iui_text(NULL, IUI_ALIGN_LEFT, "t");
    iui_text_styled(NULL, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT, "t");
    iui_divider(NULL);
    iui_card_begin(NULL, 0.f, 0.f, 10.f, 10.f, IUI_CARD_FILLED);

    PASS();
}
#endif

/* Drag a range slider from @from_frac to @to_frac of its row width */
static void drag_range_slider(iui_context *ctx,
                              iui_range_slider_state *rs,
                              float from_frac,
                              float to_frac)
{
    for (int frame = 0; frame < 12; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        float frac = frame <= 1 ? from_frac
                                : from_frac + (to_frac - from_frac) *
                                                  (float) (frame - 1) / 9.f;
        float y = ctx->layout.y + ctx->layout.height * 0.5f;
        test_mouse_pos(ctx, ctx->layout.x + ctx->layout.width * frac, y);
        if (frame == 1)
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        if (frame == 11)
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_range_slider(ctx, rs, 0.f, 100.f, 0.f, NULL);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
}

/* Thumbs stacked at either end must still be draggable inward */
static void test_range_slider_stacked_thumbs(void)
{
    TEST(range_slider_stacked_thumbs);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Both at min, press just right of them and drag right */
    iui_range_slider_state rs = {.value_low = 0.f, .value_high = 0.f};
    drag_range_slider(ctx, &rs, 0.06f, 0.6f);
    ASSERT_NEAR(rs.value_low, 0.f, 0.001f);
    ASSERT_TRUE(rs.value_high > 30.f);

    /* Both at max, press just left of them and drag left */
    rs = (iui_range_slider_state) {.value_low = 100.f, .value_high = 100.f};
    drag_range_slider(ctx, &rs, 0.94f, 0.4f);
    ASSERT_NEAR(rs.value_high, 100.f, 0.001f);
    ASSERT_TRUE(rs.value_low < 70.f);

    free(buffer);
    PASS();
}

/* Drag a 0..100 range slider from the exact center of a thumb at @value
 * (computed as the slider computes it) to @to_frac of its row width
 */
static void drag_range_slider_from_value(iui_context *ctx,
                                         iui_range_slider_state *rs,
                                         float value,
                                         float to_frac)
{
    for (int frame = 0; frame < 12; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        float margin = ctx->layout.width * 0.05f;
        float track_x = ctx->layout.x + margin;
        float track_w = ctx->layout.width - margin * 2.f;
        float from = (value - 0.f) / (100.f - 0.f) * track_w + track_x;
        float to = ctx->layout.x + ctx->layout.width * to_frac;
        float x =
            frame <= 1 ? from : from + (to - from) * (float) (frame - 1) / 9.f;
        float y = ctx->layout.y + ctx->layout.height * 0.5f;
        test_mouse_pos(ctx, x, y);
        if (frame == 1)
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        if (frame == 11)
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_range_slider(ctx, rs, 0.f, 100.f, 0.f, NULL);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
}

/* Thumbs stacked at an end and pressed at their exact shared center: the press
 * takes the thumb that can move away from that end.
 */
static void test_range_slider_stacked_exact_center(void)
{
    TEST(range_slider_stacked_exact_center);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_range_slider_state rs = {.value_low = 100.f, .value_high = 100.f};
    drag_range_slider_from_value(ctx, &rs, 100.f, 0.4f);
    ASSERT_NEAR(rs.value_high, 100.f, 0.001f);
    ASSERT_TRUE(rs.value_low < 70.f);

    rs = (iui_range_slider_state) {.value_low = 0.f, .value_high = 0.f};
    drag_range_slider_from_value(ctx, &rs, 0.f, 0.6f);
    ASSERT_NEAR(rs.value_low, 0.f, 0.001f);
    ASSERT_TRUE(rs.value_high > 30.f);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_LIST)
/* The list item type comes from its options; zero means one line */
static void test_list_item_type_in_options(void)
{
    TEST(list_item_type_in_options);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 600, 0);
    float y = ctx->layout.y;
    iui_list_item(ctx, &(iui_list_item_options) {.headline = "One"});
    ASSERT_NEAR(ctx->layout.y - y, IUI_LIST_ONE_LINE_HEIGHT, 0.001f);
    y = ctx->layout.y;
    iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_THREE_LINE,
                                                 .headline = "Three",
                                                 .supporting = "Body"});
    ASSERT_NEAR(ctx->layout.y - y, IUI_LIST_THREE_LINE_HEIGHT, 0.001f);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

/* Two buttons with the same label literal must keep separate hover state: the
 * hovered one shows its hover layer while its twin stays idle.
 */
static void test_same_label_buttons_hover_independently(void)
{
    TEST(same_label_buttons_hover_independently);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t idle_bg = iui_get_theme(ctx)->surface_container;
    uint32_t hovered_bg = 0, twin_bg = 0;
    for (int frame = 0; frame < 3; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 300, 200, 0);
        iui_button(ctx, &(iui_button_options) {.label = "Same",
                                               .alignment = IUI_ALIGN_LEFT});
        twin_bg = g_last_box_color;
        iui_newline(ctx);
        /* Hover the second button, placed after the first in the frame */
        iui_rect_t row = iui_get_layout_rect(ctx);
        test_mouse_pos(ctx, row.x + 10.f, row.y + row.height * 0.5f);
        iui_button(ctx, &(iui_button_options) {.label = "Same",
                                               .alignment = IUI_ALIGN_LEFT});
        hovered_bg = g_last_box_color;
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(hovered_bg != idle_bg);
    ASSERT_EQ(twin_bg, idle_bg);

    free(buffer);
    PASS();
}

/* Same as above inside one iui_push_id() scope, where the ID ignores the
 * position: the twins still keep separate hover state.
 */
static void test_same_label_buttons_in_scope_hover_independently(void)
{
    TEST(same_label_buttons_in_scope_hover_independently);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t idle_bg = iui_get_theme(ctx)->surface_container;
    uint32_t first_bg = 0, hovered_bg = 0;
    for (int frame = 0; frame < 3; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 300, 200, 0);
        ASSERT_TRUE(iui_push_id(ctx, "scope", sizeof("scope")));
        iui_button(ctx, &(iui_button_options) {.label = "Same",
                                               .alignment = IUI_ALIGN_LEFT});
        first_bg = g_last_box_color;
        iui_newline(ctx);
        iui_rect_t row = iui_get_layout_rect(ctx);
        test_mouse_pos(ctx, row.x + 10.f, row.y + row.height * 0.5f);
        iui_button(ctx, &(iui_button_options) {.label = "Same",
                                               .alignment = IUI_ALIGN_LEFT});
        hovered_bg = g_last_box_color;
        iui_pop_id(ctx);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(hovered_bg != idle_bg);
    ASSERT_EQ(first_bg, idle_bg);

    free(buffer);
    PASS();
}

static void test_button_animation_preserves_widget_id(void)
{
    TEST(button_animation_preserves_widget_id);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* These label pairs differ only in bit 0 under the given scope. The scope
     * hashes a native uint32_t, so byte order selects the pair.
     */
    const uint32_t endian = 1;
    bool little_endian = *(const unsigned char *) &endian == 1;
    const char *first = little_endian ? "SnQInJFt" : "wbNOWJtS";
    const char *second = little_endian ? "seZgEodE" : "jiKmqqEk";
    const char *labels[] = {first, second, second};
    for (int i = 0; i < 3; i++) {
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Buttons", 0, 0, 300, 200, 0);
        ASSERT_TRUE(iui_push_id(ctx, "buttons", sizeof("buttons")));
        ASSERT_EQ(iui_label_id(ctx, first) ^ iui_label_id(ctx, second), 1u);

        iui_rect_t row = iui_get_layout_rect(ctx);
        test_mouse_pos(ctx, row.x + 10.f, row.y + row.height * 0.5f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        ASSERT_TRUE(iui_button(
            ctx, &(iui_button_options) {.label = labels[i],
                                        .alignment = IUI_ALIGN_LEFT}));
        iui_pop_id(ctx);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_INPUT)
/* Test Suite Runner Toggles given no state pointer draw nothing and report no
 * toggle, even when pressed, rather than dereferencing NULL
 */
static void test_toggles_null_state(void)
{
    TEST(toggles_null_state);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        if (frame == 1) {
            test_mouse_pos(ctx, ctx->layout.x + 4.f, ctx->layout.y + 4.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        float y = ctx->layout.y;
        ASSERT_FALSE(iui_switch(ctx, "S", NULL, NULL, NULL).changed);
        ASSERT_FALSE(iui_checkbox(ctx, "C", NULL).changed);
        ASSERT_FALSE(iui_radio(ctx, "R", NULL, 1).activated);
        ASSERT_EQ(ctx->layout.y, y);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    free(buffer);
    PASS();
}
#endif

void run_widget_tests(void)
{
    SECTION_BEGIN("Widget Edge Cases");
    test_component_state_functions();
    test_slider_min_equals_max();
    test_slider_min_greater_than_max();
    test_slider_step_larger_than_range();
    test_slider_returns_untouched_value();
    test_slider_step_anchored_at_min();
    test_segmented_empty_entries();
    test_segmented_selected_out_of_range();
    test_segmented_hover_skips_selected();
#if defined(CONFIG_MODULE_INPUT)
    test_edit_cursor_beyond_length();
    test_edit_empty_buffer();
    test_edit_buffer_size_one();
    test_widgets_outside_window();
#endif
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_INPUT)
    test_widgets_null_context();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_toggles_null_state();
#endif
    test_range_slider_stacked_thumbs();
    test_range_slider_stacked_exact_center();
#if defined(CONFIG_MODULE_LIST)
    test_list_item_type_in_options();
#endif
    test_same_label_buttons_hover_independently();
    test_same_label_buttons_in_scope_hover_independently();
    test_button_animation_preserves_widget_id();
    SECTION_END();
}
