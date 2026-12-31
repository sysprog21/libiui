/*
 * MD3 Component Extensions Tests
 *
 * Tests for textfield variants, switch, card, progress, button styled,
 * typography scale, and shape tokens.
 */

#include "common.h"

/* TextField Variants Tests */

static void test_textfield_variants(void)
{
    TEST(textfield_variants);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static char buffer1[64] = "Test text";
    static size_t cursor1 = 9;

    iui_textfield_options opts1 = {
        .style = IUI_TEXTFIELD_FILLED,
        .placeholder = "Placeholder",
    };
    iui_textfield(ctx, buffer1, sizeof(buffer1), &cursor1, &opts1);

    static char buffer2[64] = "";
    static size_t cursor2 = 0;
    iui_textfield_options opts2 = {
        .style = IUI_TEXTFIELD_OUTLINED,
        .placeholder = "Enter text",
    };
    iui_textfield(ctx, buffer2, sizeof(buffer2), &cursor2, &opts2);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Switch Component Tests */

static void test_switch_component(void)
{
    TEST(switch_component);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static bool switch1 = false;
    static bool switch2 = true;

    iui_switch(ctx, "Switch with icons", &switch1, "Y", "N");
    iui_switch(ctx, "Simple switch", &switch2, NULL, NULL);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Card Components Tests */

static void test_card_components(void)
{
    TEST(card_components);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 600, 400, 0);

    iui_card_begin(ctx, 10, 10, 200, 100, IUI_CARD_ELEVATED);
    iui_text(ctx, IUI_ALIGN_LEFT, "Elevated card content");
    iui_card_end(ctx);

    iui_card_begin(ctx, 220, 10, 200, 100, IUI_CARD_FILLED);
    iui_text(ctx, IUI_ALIGN_LEFT, "Filled card content");
    iui_card_end(ctx);

    iui_card_begin(ctx, 10, 120, 200, 100, IUI_CARD_OUTLINED);
    iui_text(ctx, IUI_ALIGN_LEFT, "Outlined card content");
    iui_card_end(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 3);

    free(buffer);
    PASS();
}

/* Progress Indicators Tests */

static void test_progress_indicators(void)
{
    TEST(progress_indicators);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_progress_linear(ctx, 50, 100, false);
    iui_progress_linear(ctx, 0, 100, true);

    if (iui_has_vector_primitives(ctx)) {
        iui_progress_circular(ctx, 75, 100, 50, false);
        iui_progress_circular(ctx, 0, 100, 50, true);
    }

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 2);

    if (iui_has_vector_primitives(ctx)) {
        ASSERT_TRUE(g_draw_arc_calls >= 1);
    }

    free(buffer);
    PASS();
}

/* Button Styled Variants Tests */

static void test_button_styled_variants(void)
{
    TEST(button_styled_variants);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    bool clicked;

    clicked =
        iui_button_styled(ctx, "Tonal", IUI_ALIGN_CENTER, IUI_BUTTON_TONAL);
    (void) clicked;
    iui_newline(ctx);

    clicked =
        iui_button_styled(ctx, "Filled", IUI_ALIGN_CENTER, IUI_BUTTON_FILLED);
    (void) clicked;
    iui_newline(ctx);

    clicked = iui_button_styled(ctx, "Outlined", IUI_ALIGN_CENTER,
                                IUI_BUTTON_OUTLINED);
    (void) clicked;
    iui_newline(ctx);

    clicked = iui_button_styled(ctx, "Text", IUI_ALIGN_CENTER, IUI_BUTTON_TEXT);
    (void) clicked;
    iui_newline(ctx);

    clicked = iui_button_styled(ctx, "Elevated", IUI_ALIGN_CENTER,
                                IUI_BUTTON_ELEVATED);
    (void) clicked;

    iui_newline(ctx);
    clicked = iui_button_styled(ctx, "Macro Filled", IUI_ALIGN_LEFT,
                                IUI_BUTTON_FILLED);
    (void) clicked;

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 5);

    free(buffer);
    PASS();
}

/* Typography Scale Tests */

static void test_typography_scale(void)
{
    TEST(typography_scale);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 500, 0);

    iui_text_headline_small(ctx, IUI_ALIGN_LEFT, "Headline Small");
    iui_text_title_large(ctx, IUI_ALIGN_LEFT, "Title Large");
    iui_text_title_medium(ctx, IUI_ALIGN_LEFT, "Title Medium");
    iui_text_title_small(ctx, IUI_ALIGN_LEFT, "Title Small");
    iui_text_body_large(ctx, IUI_ALIGN_LEFT, "Body Large");
    iui_text_body_medium(ctx, IUI_ALIGN_LEFT, "Body Medium");
    iui_text_body_small(ctx, IUI_ALIGN_LEFT, "Body Small");
    iui_text_label_large(ctx, IUI_ALIGN_LEFT, "Label Large");
    iui_text_label_medium(ctx, IUI_ALIGN_LEFT, "Label Medium");
    iui_text_label_small(ctx, IUI_ALIGN_LEFT, "Label Small");

    iui_text_headline_small(ctx, IUI_ALIGN_CENTER, "Value: %d", 42);
    iui_text_body_medium(ctx, IUI_ALIGN_RIGHT, "Float: %.2f", 3.14f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 2);

    free(buffer);
    PASS();
}

/* Shape Tokens Tests */

static void test_shape_tokens(void)
{
    TEST(shape_tokens);

    ASSERT_EQ(iui_shape_tokens_default.none, 0.f);
    ASSERT_EQ(iui_shape_tokens_default.extra_small, 2.f);
    ASSERT_EQ(iui_shape_tokens_default.small, 4.f);
    ASSERT_EQ(iui_shape_tokens_default.medium, 8.f);
    ASSERT_EQ(iui_shape_tokens_default.large, 12.f);
    ASSERT_EQ(iui_shape_tokens_default.extra_large, 16.f);

    ASSERT_EQ(iui_shape_tokens_compact.none, 0.f);
    ASSERT_EQ(iui_shape_tokens_compact.small, 2.f);
    ASSERT_EQ(iui_shape_tokens_compact.medium, 4.f);

    PASS();
}

static void test_typography_scale_values(void)
{
    TEST(typography_scale_values);

    ASSERT_EQ(iui_typography_scale_default.headline_small, 24.f);
    ASSERT_EQ(iui_typography_scale_default.title_large, 22.f);
    ASSERT_EQ(iui_typography_scale_default.title_medium, 16.f);
    ASSERT_EQ(iui_typography_scale_default.title_small, 14.f);
    ASSERT_EQ(iui_typography_scale_default.body_large, 16.f);
    ASSERT_EQ(iui_typography_scale_default.body_medium, 14.f);
    ASSERT_EQ(iui_typography_scale_default.body_small, 12.f);
    ASSERT_EQ(iui_typography_scale_default.label_large, 14.f);
    ASSERT_EQ(iui_typography_scale_default.label_medium, 12.f);
    ASSERT_EQ(iui_typography_scale_default.label_small, 11.f);

    ASSERT_TRUE(iui_typography_scale_dense.headline_small <
                iui_typography_scale_default.headline_small);
    ASSERT_TRUE(iui_typography_scale_dense.body_medium <
                iui_typography_scale_default.body_medium);

    PASS();
}

static void test_fab_extended_functions(void)
{
    TEST(fab_extended_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Test different FAB sizes */
    bool clicked = iui_fab(ctx, 10, 10, "add", IUI_FAB_STANDARD);
    ASSERT_FALSE(clicked);

    clicked = iui_fab(ctx, 10, 100, "star", IUI_FAB_LARGE);
    ASSERT_FALSE(clicked);

    clicked = iui_fab_extended(ctx, 10, 200, "add", "Create");
    ASSERT_FALSE(clicked);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_tab_functions(void)
{
    TEST(tab_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    const char *labels[] = {"Tab 1", "Tab 2", "Tab 3"};
    const char *icons[] = {"home", "search", "settings"};

    /* Test primary tabs */
    int selected = iui_tabs(ctx, 0, 3, labels, NULL, IUI_TAB_PRIMARY);
    ASSERT_EQ(selected, 0);

    /* Test tabs with icons */
    selected = iui_tabs(ctx, 0, 3, labels, icons, IUI_TAB_PRIMARY);
    ASSERT_EQ(selected, 0);

    /* Test secondary tabs */
    selected = iui_tabs(ctx, 0, 3, labels, NULL, IUI_TAB_SECONDARY);
    ASSERT_EQ(selected, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_search_bar_functions(void)
{
    TEST(search_bar_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    char search_buffer[64] = "";
    size_t cursor = 0;

    /* Test basic search bar */
    bool submitted =
        iui_search_bar(ctx, search_buffer, sizeof(search_buffer), &cursor,
                       &(iui_search_bar_options) {.placeholder = "Search..."})
            .submitted;
    ASSERT_FALSE(submitted);

    /* Test extended search bar */
    iui_search_bar_result result =
        iui_search_bar(ctx, search_buffer, sizeof(search_buffer), &cursor,
                       &(iui_search_bar_options) {.placeholder = "Search",
                                                  .leading_icon = "search",
                                                  .trailing_icon = "clear"});
    ASSERT_FALSE(result.value_changed);
    ASSERT_FALSE(result.submitted);
    ASSERT_FALSE(result.cleared);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A modal opened above the search bar must block its clear icon */
static void test_search_bar_clear_blocked_by_modal(void)
{
    TEST(search_bar_clear_blocked_by_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[64] = "query";
    size_t cursor = 5;

    /* Open a modal in a previous frame, then click the clear icon area */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_modal(ctx, "blocker");
    iui_end_modal(ctx);
    iui_end_frame(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_rect_t bar = iui_get_layout_rect(ctx);
    iui_update_mouse_pos(ctx, bar.x + bar.width - 28.f, bar.y + 28.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_search_bar_result r =
        iui_search_bar(ctx, text, sizeof(text), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(r.cleared);
    ASSERT_STR_EQ(text, "query");

    iui_close_modal(ctx);
    free(buffer);
    PASS();
}

static void test_date_time_picker_functions(void)
{
    TEST(date_time_picker_functions);

    /* Test date picker state functions */
    iui_date_picker_state date_picker = {0};
    ASSERT_FALSE(date_picker.open);

    iui_date_picker_show(&date_picker, 2023, 12, 25);
    ASSERT_TRUE(date_picker.open);
    ASSERT_EQ(date_picker.year, 2023);
    ASSERT_EQ(date_picker.month, 12);
    ASSERT_EQ(date_picker.day, 25);

    iui_date_picker_close(&date_picker);
    ASSERT_FALSE(date_picker.open);

    /* Test time picker state functions */
    iui_time_picker_state time_picker = {0};
    ASSERT_FALSE(time_picker.open);

    /* 14:30 in 12H format -> 2:30 PM */
    iui_time_picker_show(&time_picker, 14, 30, false);
    ASSERT_TRUE(time_picker.open);
    ASSERT_EQ(time_picker.hour, 2); /* 14 % 12 = 2 (2 PM in 12H format) */
    ASSERT_EQ(time_picker.minute, 30);
    ASSERT_FALSE(time_picker.use_24h);

    iui_time_picker_close(&time_picker);
    ASSERT_FALSE(time_picker.open);

    PASS();
}

/* In 24H mode the dial has a single ring: picking a number must keep the
 * current half of the day instead of collapsing to 1-12.
 */
static void test_time_picker_24h_keeps_half_day(void)
{
    TEST(time_picker_24h_keeps_half_day);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    const float sw = 800.f, sh = 600.f;
    iui_time_picker_state picker = {0};
    iui_time_picker_show(&picker, 15, 0, true);

    /* Frame 1: open protection frame */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_time_picker(ctx, &picker, sw, sh);
    iui_end_frame(ctx);

    /* Frame 2: click "15" on the inner 24H ring (3 o'clock) */
    float pad = IUI_TIME_PICKER_PADDING, dial = IUI_TIME_PICKER_DIAL_SIZE;
    float dialog_w = dial + pad * 2.f;
    float dialog_h = pad * 4.f + IUI_TIME_PICKER_HEADER_HEIGHT + dial + 40.f;
    float cx = (sw - dialog_w) * 0.5f + pad + dial * 0.5f;
    float cy = (sh - dialog_h) * 0.5f + pad * 2.f +
               IUI_TIME_PICKER_HEADER_HEIGHT + dial * 0.5f;
    iui_update_mouse_pos(
        ctx, cx + dial * 0.5f * 0.75f - IUI_TIME_PICKER_SELECTOR_SIZE, cy);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_time_picker(ctx, &picker, sw, sh);
    iui_end_frame(ctx);

    ASSERT_EQ(picker.hour, 15);
    ASSERT_TRUE(picker.selecting_minute);

    iui_time_picker_close(&picker);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_time_picker(ctx, &picker, sw, sh);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* Box draws for one list item and one menu item, mouse away from both */
static int count_item_boxes(iui_context *ctx, bool disabled)
{
    iui_menu_state menu = {0};
    iui_menu_open(&menu, 300.f, 300.f);

    int boxes = 0;
    for (int frame = 0; frame < 2; frame++) {
        iui_update_mouse_pos(ctx, 790.f, 590.f);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 280, 200, 0);
        reset_counters();
        iui_list_item(ctx, &(iui_list_item_options) {.headline = "Item",
                                                     .disabled = disabled});
        if (iui_menu_begin(ctx, &menu, NULL)) {
            iui_menu_add_item(
                ctx, &menu,
                &(iui_menu_item) {.text = "Item", .disabled = disabled});
            iui_menu_end(ctx, &menu);
        }
        boxes = g_draw_box_calls;
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    iui_menu_close(&menu);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_menu_begin(ctx, &menu, NULL);
    iui_end_frame(ctx);
    return boxes;
}

/* Disabled list and menu items dim their content; they must not get a full-size
 * state layer painted over them.
 */
static void test_disabled_items_have_no_state_layer(void)
{
    TEST(disabled_items_have_no_state_layer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int enabled = count_item_boxes(ctx, false);
    int disabled = count_item_boxes(ctx, true);
    ASSERT_EQ(disabled, enabled);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

void run_new_component_tests(void)
{
    SECTION_BEGIN("New Component Extensions");
    test_textfield_variants();
    test_switch_component();
    test_card_components();
    test_progress_indicators();
    test_button_styled_variants();
    test_typography_scale();
    test_shape_tokens();
    test_typography_scale_values();
    test_fab_extended_functions();
    test_tab_functions();
    test_search_bar_functions();
    test_search_bar_clear_blocked_by_modal();
    test_date_time_picker_functions();
    test_time_picker_24h_keeps_half_day();
    test_disabled_items_have_no_state_layer();
    SECTION_END();
}
