/*
 * Modal System Tests
 *
 * Tests for modal, dialog, menu, snackbar, elevation, and textfield icons.
 */

#include "common.h"

/* Modal Blocking Tests */

static void test_modal_blocking_state(void)
{
    TEST(modal_blocking_state);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_begin_modal(ctx, "test_modal");
    ASSERT_TRUE(iui_is_modal_active(ctx));

    iui_end_modal(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    iui_close_modal(ctx);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_modal_input_blocking(void)
{
    TEST(modal_input_blocking);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Background", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_update_mouse_pos(ctx, 50, 50);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_rect_t test_bounds = {40, 40, 100, 30};
    iui_state_t state_before = iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state_before, IUI_STATE_PRESSED);

    iui_begin_modal(ctx, "blocking_test");
    iui_end_modal(ctx);

    iui_state_t state_blocked =
        iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state_blocked, IUI_STATE_DEFAULT);

    iui_close_modal(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_modal_inside_interaction(void)
{
    TEST(modal_inside_interaction);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Background", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_update_mouse_pos(ctx, 50, 50);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_rect_t test_bounds = {40, 40, 100, 30};

    iui_begin_modal(ctx, "interaction_test");

    iui_state_t state_inside = iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state_inside, IUI_STATE_PRESSED);

    iui_end_modal(ctx);
    iui_close_modal(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_modal_clicked_inside_tracking(void)
{
    TEST(modal_clicked_inside_tracking);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_begin_modal(ctx, "click_test");

    iui_update_mouse_pos(ctx, 50, 50);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_rect_t test_bounds = {40, 40, 100, 30};

    iui_state_t state = iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state, IUI_STATE_PRESSED);

    iui_end_modal(ctx);

    ASSERT_FALSE(iui_modal_should_close(ctx));
    iui_end_frame(ctx);

    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_FALSE(iui_modal_should_close(ctx));
    iui_close_modal(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_modal_close_preserves_other_layers(void)
{
    TEST(modal_close_preserves_other_layers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_rect_t bounds = {0, 0, 100, 100};

    iui_begin_frame(ctx, 0.016f);
    iui_begin_modal(ctx, "modal");
    ASSERT_TRUE(iui_register_blocking_region(ctx, bounds));
    iui_end_modal(ctx);
    iui_end_frame(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_modal(ctx, "modal");
    iui_end_modal(ctx);
    int other_layer = 0;
    ASSERT_TRUE(iui_push_layer(ctx, &other_layer));
    iui_close_modal(ctx);
    ASSERT_EQ(ctx->input_layer.layer_depth, 1);
    ASSERT_EQ(ctx->input_layer.layer_stack[0], other_layer);
    ASSERT_TRUE(iui_should_process_input(ctx, bounds));
    iui_remove_layer(ctx, other_layer);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_modal_blocks_background_keyboard(void)
{
    TEST(modal_blocks_background_keyboard);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Background", 0, 0, 400, 300, 0);
    ASSERT_TRUE(iui_push_id(ctx, "window", sizeof("window")));
    iui_set_focus(ctx, "Button");
    iui_begin_modal(ctx, "modal");
    iui_end_modal(ctx);

    iui_update_key(ctx, IUI_KEY_ENTER);
    ASSERT_FALSE(iui_button(ctx, "Button", IUI_ALIGN_LEFT));
    ASSERT_EQ(ctx->key_pressed, IUI_KEY_ENTER);

    iui_close_modal(ctx);
    iui_pop_id(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* With the modal gone, the focused button takes Enter again */
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Background", 0, 0, 400, 300, 0);
    ASSERT_TRUE(iui_push_id(ctx, "window", sizeof("window")));
    iui_update_key(ctx, IUI_KEY_ENTER);
    ASSERT_TRUE(iui_button(ctx, "Button", IUI_ALIGN_LEFT));
    iui_pop_id(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_modal_nested_guard(void)
{
    TEST(modal_nested_guard);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_begin_modal(ctx, "first_modal");
    ASSERT_TRUE(iui_is_modal_active(ctx));

    iui_begin_modal(ctx, "second_modal");
    ASSERT_TRUE(iui_is_modal_active(ctx));

    iui_end_modal(ctx);
    iui_close_modal(ctx);

    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_modal_extended_functions(void)
{
    TEST(modal_extended_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Test modal active check */
    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Test modal functions */
    iui_begin_modal(ctx, "test_modal");
    ASSERT_TRUE(iui_is_modal_active(ctx));

    /* Test modal should close (should be false initially) */
    ASSERT_FALSE(iui_modal_should_close(ctx));

    iui_end_modal(ctx);
    iui_close_modal(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Snackbar Tests */

static void test_snackbar_show_close(void)
{
    TEST(snackbar_show_close);

    iui_snackbar_state snackbar = {0};

    ASSERT_FALSE(snackbar.open);

    iui_snackbar_show(&snackbar, "Test message", 3.f, NULL);
    ASSERT_TRUE(snackbar.open);
    ASSERT_TRUE(!strcmp(snackbar.message, "Test message"));
    ASSERT_NEAR(snackbar.duration, 3.f, 0.001f);
    ASSERT_NEAR(snackbar.timer, 3.f, 0.001f);
    ASSERT_TRUE(snackbar.action_label == NULL);

    iui_snackbar_close(&snackbar);
    ASSERT_FALSE(snackbar.open);
    ASSERT_NEAR(snackbar.timer, 0.f, 0.001f);

    PASS();
}

static void test_snackbar_with_action(void)
{
    TEST(snackbar_with_action);

    iui_snackbar_state snackbar = {0};

    iui_snackbar_show(&snackbar, "Item deleted", 5.f, "Undo");
    ASSERT_TRUE(snackbar.open);
    ASSERT_TRUE(!strcmp(snackbar.action_label, "Undo"));
    ASSERT_NEAR(snackbar.duration, 5.f, 0.001f);

    PASS();
}

static void test_snackbar_auto_dismiss(void)
{
    TEST(snackbar_auto_dismiss);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_snackbar_state snackbar = {0};
    iui_snackbar_show(&snackbar, "Timed message", 1.f, NULL);

    for (int i = 0; i < 50; i++) {
        iui_begin_frame(ctx, 0.05f);
        bool result = iui_snackbar(ctx, &snackbar, 800.f, 600.f);
        iui_end_frame(ctx);
        (void) result;
        if (!snackbar.open)
            break;
    }

    ASSERT_FALSE(snackbar.open);

    free(buffer);
    PASS();
}

static void test_snackbar_persistent(void)
{
    TEST(snackbar_persistent);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_snackbar_state snackbar = {0};

    iui_snackbar_show(&snackbar, "Persistent message", 0.f, NULL);
    ASSERT_TRUE(snackbar.open);

    for (int i = 0; i < 100; i++) {
        iui_begin_frame(ctx, 0.05f);
        iui_snackbar(ctx, &snackbar, 800.f, 600.f);
        iui_end_frame(ctx);
    }

    ASSERT_TRUE(snackbar.open);

    iui_snackbar_close(&snackbar);
    ASSERT_FALSE(snackbar.open);

    free(buffer);
    PASS();
}

static void test_snackbar_null_safety(void)
{
    TEST(snackbar_null_safety);

    iui_snackbar_show(NULL, "Test", 1.f, NULL);
    iui_snackbar_close(NULL);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    bool result = iui_snackbar(ctx, NULL, 800.f, 600.f);
    iui_end_frame(ctx);
    ASSERT_FALSE(result);

    iui_snackbar_state snackbar = {0};
    iui_begin_frame(ctx, 0.016f);
    result = iui_snackbar(ctx, &snackbar, 800.f, 600.f);
    iui_end_frame(ctx);
    ASSERT_FALSE(result);

    free(buffer);
    PASS();
}

/* Elevation/Shadow Tests */

static void test_elevation_enum_values(void)
{
    TEST(elevation_enum_values);

    ASSERT_EQ(IUI_ELEVATION_0, 0);
    ASSERT_EQ(IUI_ELEVATION_1, 1);
    ASSERT_EQ(IUI_ELEVATION_2, 2);
    ASSERT_EQ(IUI_ELEVATION_3, 3);
    ASSERT_EQ(IUI_ELEVATION_4, 4);
    ASSERT_EQ(IUI_ELEVATION_5, 5);

    PASS();
}

static void test_draw_shadow_level_zero(void)
{
    TEST(draw_shadow_level_zero);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();
    iui_rect_t bounds = {100, 100, 100, 50};
    iui_draw_shadow(ctx, bounds, 8.f, IUI_ELEVATION_0);

    ASSERT_EQ(g_draw_box_calls, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_draw_shadow_multi_layer(void)
{
    TEST(draw_shadow_multi_layer);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();
    iui_rect_t bounds = {100, 100, 100, 50};
    iui_draw_shadow(ctx, bounds, 8.f, IUI_ELEVATION_3);

    ASSERT_EQ(g_draw_box_calls, 5);

    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_draw_elevated_box(void)
{
    TEST(draw_elevated_box);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();
    iui_rect_t bounds = {50, 50, 80, 40};
    iui_draw_elevated_box(ctx, bounds, 12.f, IUI_ELEVATION_2, 0xFFAABBCC);

    ASSERT_EQ(g_draw_box_calls, 6);

    ASSERT_NEAR(g_last_box_x, 50.f, 0.1f);
    ASSERT_NEAR(g_last_box_y, 50.f, 0.1f);
    ASSERT_NEAR(g_last_box_w, 80.f, 0.1f);
    ASSERT_NEAR(g_last_box_h, 40.f, 0.1f);
    ASSERT_EQ(g_last_box_color, 0xFFAABBCC);

    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_IUI_CARD_ELEVATED_has_shadow(void)
{
    TEST(IUI_CARD_ELEVATED_has_shadow);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();
    iui_card_begin(ctx, 100.f, 100.f, 150.f, 100.f, IUI_CARD_ELEVATED);

    ASSERT_TRUE(g_draw_box_calls >= 6);

    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_shadow_null_safety(void)
{
    TEST(shadow_null_safety);

    iui_rect_t bounds = {0, 0, 100, 50};
    iui_draw_shadow(NULL, bounds, 8.f, IUI_ELEVATION_3);
    iui_draw_elevated_box(NULL, bounds, 8.f, IUI_ELEVATION_2, 0xFFFFFFFF);

    PASS();
}

/* TextField Icons Tests */

static void test_textfield_basic(void)
{
    TEST(textfield_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static char text[64] = "Hello";
    static iui_edit_state cursor = {.cursor = 5};

    iui_textfield_result result =
        iui_textfield(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_FALSE(result.value_changed);
    ASSERT_FALSE(result.submitted);
    ASSERT_FALSE(result.leading_icon_clicked);
    ASSERT_FALSE(result.trailing_icon_clicked);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_textfield_with_icons(void)
{
    TEST(textfield_with_icons);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static char text[64] = "";
    static iui_edit_state cursor = {0};

    iui_textfield_options opts = {
        .style = IUI_TEXTFIELD_FILLED,
        .placeholder = "Search...",
        .leading_icon = IUI_TEXTFIELD_ICON_SEARCH,
        .trailing_icon = IUI_TEXTFIELD_ICON_CLEAR,
    };

    iui_textfield_result result =
        iui_textfield(ctx, text, sizeof(text), &cursor, &opts);
    ASSERT_FALSE(result.value_changed);
    ASSERT_FALSE(result.leading_icon_clicked);
    ASSERT_FALSE(result.trailing_icon_clicked);

    ASSERT_TRUE(g_draw_box_calls > 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_textfield_password_mode(void)
{
    TEST(textfield_password_mode);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static char password[64] = "secret123";
    static iui_edit_state cursor = {.cursor = 9};

    iui_textfield_options opts = {
        .style = IUI_TEXTFIELD_OUTLINED,
        .placeholder = "Password",
        .trailing_icon = IUI_TEXTFIELD_ICON_VISIBILITY_OFF,
        .password_mode = true,
    };

    iui_textfield_result result =
        iui_textfield(ctx, password, sizeof(password), &cursor, &opts);
    ASSERT_FALSE(result.value_changed);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_textfield_null_safety(void)
{
    TEST(textfield_null_safety);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_edit_state cursor = {0};
    iui_textfield_result result = iui_textfield(ctx, NULL, 64, &cursor, NULL);
    ASSERT_FALSE(result.value_changed);

    char text[64] = "test";
    result = iui_textfield(ctx, text, sizeof(text), NULL, NULL);
    ASSERT_FALSE(result.value_changed);

    result = iui_textfield(ctx, text, 0, &cursor, NULL);
    ASSERT_FALSE(result.value_changed);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Menu Component Tests */

static void test_menu_open_close(void)
{
    TEST(menu_open_close);

    iui_menu_state menu = {0};

    ASSERT_FALSE(menu.open);
    ASSERT_FALSE(menu.open);

    iui_menu_open(&menu, 100.f, 50.f);
    ASSERT_TRUE(menu.open);
    ASSERT_TRUE(menu.open);
    ASSERT_NEAR(menu.x, 100.f, 0.1f);
    ASSERT_NEAR(menu.y, 50.f, 0.1f);

    iui_menu_close(&menu);
    ASSERT_FALSE(menu.open);
    ASSERT_FALSE(menu.open);

    PASS();
}

static void test_menu_null_safety(void)
{
    TEST(menu_null_safety);

    iui_menu_open(NULL, 0, 0);
    iui_menu_close(NULL);

    PASS();
}

static void test_menu_begin_end(void)
{
    TEST(menu_begin_end);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);

    iui_menu_state menu = {0};

    ASSERT_FALSE(iui_menu_begin(ctx, &menu, NULL));

    iui_menu_open(&menu, 10.f, 20.f);
    ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));
    ASSERT_TRUE(iui_is_modal_active(ctx));
    iui_menu_end(ctx, &menu);
    ASSERT_TRUE(menu.open);

    iui_end_frame(ctx);
    free(buffer);

    PASS();
}

static void test_menu_item_basic(void)
{
    TEST(menu_item_basic);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);

    iui_menu_state menu = {0};
    iui_menu_open(&menu, 10.f, 20.f);
    ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));

    float initial_height = menu.height;

    iui_menu_item item = {.text = "Test Item"};
    bool clicked = iui_menu_add_item(ctx, &menu, &item);
    ASSERT_FALSE(clicked);

    ASSERT_TRUE(menu.height > initial_height);

    iui_menu_end(ctx, &menu);
    iui_end_frame(ctx);
    free(buffer);

    PASS();
}

/* Closing a menu from an item handler (or externally) must release the modal it
 * entered; otherwise the modal and its input layer leak and block every widget
 * for the rest of the session.
 */
static void test_menu_close_releases_modal(void)
{
    TEST(menu_close_releases_modal);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    iui_menu_open(&menu, 10.f, 20.f);

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));
    ASSERT_TRUE(iui_is_modal_active(ctx));
    /* Simulate an item handler closing the menu mid-frame */
    iui_menu_close(&menu);
    iui_menu_end(ctx, &menu);
    ASSERT_FALSE(iui_is_modal_active(ctx));
    ASSERT_EQ(ctx->modal.depth, 0);
    iui_end_frame(ctx);

    /* Closed between frames: the next begin releases the modal */
    iui_menu_open(&menu, 10.f, 20.f);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));
    iui_menu_end(ctx, &menu);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    iui_menu_close(&menu);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_FALSE(iui_menu_begin(ctx, &menu, NULL));
    ASSERT_FALSE(iui_is_modal_active(ctx));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_menu_replacement_owns_modal(void)
{
    TEST(menu_replacement_owns_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state old = {0}, replacement = {0};
    iui_menu_open(&old, 10.f, 20.f);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_menu_begin(ctx, &old, NULL));
    iui_menu_end(ctx, &old);
    iui_end_frame(ctx);

    iui_menu_close(&old);
    iui_menu_open(&replacement, 20.f, 30.f);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_menu_begin(ctx, &replacement, NULL));
    iui_menu_end(ctx, &replacement);
    ASSERT_FALSE(iui_menu_begin(ctx, &old, NULL));
    ASSERT_TRUE(iui_is_modal_active(ctx));
    ASSERT_EQ(ctx->modal.depth, 1);
    ASSERT_FALSE(
        iui_should_process_input(ctx, (iui_rect_t) {250, 250, 40, 40}));

    iui_menu_close(&replacement);
    ASSERT_FALSE(iui_menu_begin(ctx, &replacement, NULL));
    ASSERT_FALSE(iui_is_modal_active(ctx));
    ASSERT_EQ(ctx->modal.depth, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_menu_item_ignores_opening_press(void)
{
    TEST(menu_item_ignores_opening_press);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    iui_menu_item item = {.text = "Item"};
    iui_menu_open(&menu, 10.f, 20.f);
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));
        iui_update_mouse_pos(ctx, menu.x + 5.f, menu.y + menu.height + 5.f);
        iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        ASSERT_EQ(iui_menu_add_item(ctx, &menu, &item), frame == 1);
        if (frame == 1) {
            iui_menu_close(&menu);
            ASSERT_EQ(ctx->mouse_pressed, 0);
            ASSERT_EQ(ctx->mouse_released, 0);
        }
        iui_menu_end(ctx, &menu);
        iui_end_frame(ctx);
    }

    ASSERT_FALSE(iui_is_modal_active(ctx));
    free(buffer);
    PASS();
}

static void test_menu_consumes_dismissal_click(void)
{
    TEST(menu_consumes_dismissal_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_menu_state menu = {0};

    /* Exercise both separate button edges and edges delivered together. */
    for (int batched = 0; batched <= 1; batched++) {
        iui_menu_open(&menu, 200.f, 100.f);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));
        iui_menu_end(ctx, &menu);
        iui_end_frame(ctx);

        iui_update_mouse_pos(ctx, 10.f, 10.f);
        iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT,
                                 batched ? IUI_MOUSE_LEFT : 0);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_menu_begin(ctx, &menu, NULL));
        iui_menu_end(ctx, &menu);
        ASSERT_FALSE(menu.open);
        ASSERT_FALSE(iui_is_modal_active(ctx));
        ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_RIGHT);
        ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_RIGHT);
        ASSERT_EQ(ctx->mouse_released, 0);
        ASSERT_EQ(
            iui_get_component_state(ctx, (iui_rect_t) {0, 0, 50, 50}, false),
            IUI_STATE_HOVERED);
        iui_end_frame(ctx);

        if (!batched) {
            iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT);
            iui_begin_frame(ctx, 0.016f);
            ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_RIGHT);
            iui_end_frame(ctx);
        }
    }

    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Dialog Component Tests */

static void test_dialog_show_close(void)
{
    TEST(dialog_show_close);

    iui_dialog_state dialog = {0};

    ASSERT_FALSE(dialog.open);

    iui_dialog_show(&dialog, "Title", "Message", "OK");
    ASSERT_TRUE(dialog.open);
    ASSERT_NOT_NULL(dialog.title);
    ASSERT_NOT_NULL(dialog.message);
    ASSERT_NOT_NULL(dialog.buttons);
    ASSERT_EQ(dialog.button_count, 1);
    ASSERT_EQ(dialog.selected_button, -1);

    iui_dialog_close(&dialog);
    ASSERT_FALSE(dialog.open);
    ASSERT_NULL(dialog.title);
    ASSERT_NULL(dialog.message);
    ASSERT_NULL(dialog.buttons);
    ASSERT_EQ(dialog.button_count, 0);

    PASS();
}

static void test_dialog_button_count(void)
{
    TEST(dialog_button_count);

    iui_dialog_state dialog = {0};

    iui_dialog_show(&dialog, "T", "M", "OK");
    ASSERT_EQ(dialog.button_count, 1);
    iui_dialog_close(&dialog);

    iui_dialog_show(&dialog, "T", "M", "Cancel;OK");
    ASSERT_EQ(dialog.button_count, 2);
    iui_dialog_close(&dialog);

    iui_dialog_show(&dialog, "T", "M", "Cancel;Discard;Save");
    ASSERT_EQ(dialog.button_count, 3);
    iui_dialog_close(&dialog);

    iui_dialog_show(&dialog, "T", "M", "");
    ASSERT_EQ(dialog.button_count, 0);
    iui_dialog_close(&dialog);

    iui_dialog_show(&dialog, "T", "M", NULL);
    ASSERT_EQ(dialog.button_count, 0);
    iui_dialog_close(&dialog);

    PASS();
}

static void test_dialog_null_safety(void)
{
    TEST(dialog_null_safety);

    iui_dialog_show(NULL, "Title", "Message", "OK");
    iui_dialog_close(NULL);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);

    int result = iui_dialog(ctx, NULL, 800.f, 600.f);
    ASSERT_EQ(result, -1);

    iui_dialog_state dialog = {0};
    iui_dialog_show(&dialog, "T", "M", "OK");
    result = iui_dialog(NULL, &dialog, 800.f, 600.f);
    ASSERT_EQ(result, -1);

    iui_dialog_close(&dialog);
    result = iui_dialog(ctx, &dialog, 800.f, 600.f);
    ASSERT_EQ(result, -1);

    iui_end_frame(ctx);
    free(buffer);

    PASS();
}

static void test_dialog_render(void)
{
    TEST(dialog_render);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_dialog_state dialog = {0};
    iui_dialog_show(&dialog, "Confirm", "Are you sure?", "Cancel;OK");

    iui_begin_frame(ctx, 0.016f);

    reset_counters();
    int result = iui_dialog(ctx, &dialog, 800.f, 600.f);

    ASSERT_EQ(result, -1);

    ASSERT_TRUE(g_draw_box_calls >= 8);

    iui_end_frame(ctx);
    iui_dialog_close(&dialog);
    free(buffer);

    PASS();
}

/* Whether every text drawn so far ended on a complete UTF-8 sequence */
static bool g_text_utf8_ok;
static void check_utf8_text(float x,
                            float y,
                            const char *text,
                            uint32_t color,
                            void *user)
{
    (void) x, (void) y, (void) color, (void) user;
    size_t len = strlen(text);
    for (size_t i = 0; i < len;) {
        size_t n = iui_utf8_codepoint_len((unsigned char) text[i]);
        if (i + n > len)
            g_text_utf8_ok = false;
        i += n;
    }
}

/* A button label too long for the label buffer is cut between code points,
 * never inside one, and the buttons keep their order: the last is the rightmost
 * and primary
 */
static void test_dialog_long_utf8_button_label(void)
{
    TEST(dialog_long_utf8_button_label);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = check_utf8_text;

    /* "No" and then 40 two-byte code points (80 bytes) */
    static char buttons[96] = "No;";
    for (int i = 0; i < 40; i++)
        strcat(buttons, "\xC3\xA9");
    iui_dialog_state dialog = {0};
    iui_dialog_show(&dialog, "Title", "Message", buttons);
    g_text_utf8_ok = true;
    iui_begin_frame(ctx, 0.016f);
    iui_dialog(ctx, &dialog, 800.f, 600.f);
    iui_end_frame(ctx);
    ASSERT_TRUE(g_text_utf8_ok);

    free(buffer);
    PASS();
}

/* Clip in effect when the last text starting with 'm' was drawn */
static uint16_t g_msg_clip_max_x;
static void capture_msg_clip(float x,
                             float y,
                             const char *text,
                             uint32_t color,
                             void *user)
{
    (void) x, (void) y, (void) color, (void) user;
    if (text[0] == 'm')
        g_msg_clip_max_x = g_last_clip_max_x;
}

/* A message wider than the largest dialog is clipped to the dialog's content
 * area instead of running past its right edge
 */
static void test_dialog_clips_long_message(void)
{
    TEST(dialog_clips_long_message);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = capture_msg_clip;

    static char message[128];
    memset(message, 'm', 100); /* 800px at 8px per character */
    message[100] = '\0';
    iui_dialog_state dialog = {0};
    iui_dialog_show(&dialog, "Title", message, "OK");
    g_msg_clip_max_x = 0;
    iui_begin_frame(ctx, 0.016f);
    iui_dialog(ctx, &dialog, 800.f, 600.f);
    iui_end_frame(ctx);

    float right = (800.f + IUI_DIALOG_MAX_WIDTH) * 0.5f - IUI_DIALOG_PADDING;
    ASSERT_TRUE(g_msg_clip_max_x > 0);
    ASSERT_TRUE(g_msg_clip_max_x <= (uint16_t) (right + 1.f));

    free(buffer);
    PASS();
}

static void test_dialog_close_releases_modal(void)
{
    TEST(dialog_close_releases_modal);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_dialog_state dialog = {0};
    iui_dialog_show(&dialog, "Confirm", "Are you sure?", "Cancel;OK");

    iui_begin_frame(ctx, 0.016f);
    iui_dialog(ctx, &dialog, 800.f, 600.f);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    /* Dismissed by the application rather than a button click */
    iui_dialog_close(&dialog);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(iui_dialog(ctx, &dialog, 800.f, 600.f), -1);
    ASSERT_FALSE(iui_is_modal_active(ctx));
    ASSERT_EQ(ctx->modal.depth, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Input Layer System Tests */

static void test_input_layer_initial_state(void)
{
    TEST(input_layer_initial_state);
    void *buffer = malloc(iui_min_memory_size());
    const iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    /* Initial state: no active layers, no modal */
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);
    ASSERT_EQ(ctx->modal.depth, 0);

    free(buffer);
    PASS();
}

/* Layers are removed by ID, wherever they sit in the stack */
static void test_input_layer_push_remove(void)
{
    TEST(input_layer_push_remove);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);

    int layer1 = 0, layer2 = 0;
    ASSERT_TRUE(iui_push_layer(ctx, &layer1));
    ASSERT_TRUE(layer1 > 0);
    ASSERT_TRUE(iui_push_layer(ctx, &layer2));
    ASSERT_TRUE(layer2 > 0 && layer2 != layer1);
    ASSERT_EQ(ctx->input_layer.layer_depth, 2);

    /* Removing the lower layer keeps the one above it */
    iui_remove_layer(ctx, layer1);
    ASSERT_EQ(ctx->input_layer.layer_depth, 1);
    ASSERT_EQ(ctx->input_layer.layer_stack[0], layer2);

    /* Unknown IDs are ignored */
    iui_remove_layer(ctx, layer1);
    iui_remove_layer(ctx, 0);
    ASSERT_EQ(ctx->input_layer.layer_depth, 1);

    iui_remove_layer(ctx, layer2);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);

    /* The ID belongs to the surface and is reused on the next push */
    int kept = layer1;
    ASSERT_TRUE(iui_push_layer(ctx, &layer1));
    ASSERT_EQ(layer1, kept);
    iui_remove_layer(ctx, layer1);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* A surface's region blocks other content (including the base layer) under it
 * in the next frame, but not the surface's own content.
 */
static void test_input_layer_blocks_underneath(void)
{
    TEST(input_layer_blocks_underneath);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    int sheet = 0;
    iui_rect_t region = {100, 100, 200, 150};
    iui_rect_t widget = {150, 125, 50, 30};
    iui_rect_t outside = {10, 10, 50, 30};

    for (int frame = 0; frame < 3; frame++) {
        iui_update_mouse_pos(ctx, 160.f, 130.f);
        iui_begin_frame(ctx, 0.016f);

        /* Base content drawn before the sheet: blocked once the sheet has
         * registered its region in an earlier frame.
         */
        ASSERT_EQ(iui_should_process_input(ctx, widget), frame == 0);
        ASSERT_EQ(iui_get_component_state(ctx, widget, false),
                  frame == 0 ? IUI_STATE_HOVERED : IUI_STATE_DEFAULT);
        ASSERT_TRUE(iui_should_process_input(ctx, outside));

        ASSERT_TRUE(iui_push_layer(ctx, &sheet));
        ASSERT_TRUE(iui_register_blocking_region(ctx, region));
        /* The sheet's own content is never blocked by its region */
        ASSERT_TRUE(iui_should_process_input(ctx, widget));
        ASSERT_EQ(iui_get_component_state(ctx, widget, false),
                  IUI_STATE_HOVERED);
        iui_remove_layer(ctx, sheet);
        iui_end_frame(ctx);
    }

    /* Once the sheet stops registering, its region expires after a frame */
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_should_process_input(ctx, widget));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_input_layer_stack_overflow_guard(void)
{
    TEST(input_layer_stack_overflow_guard);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);

    int layers[IUI_MAX_INPUT_LAYERS + 2] = {0};
    int pushed = 0;
    for (int i = 0; i < IUI_MAX_INPUT_LAYERS + 2; i++) {
        if (iui_push_layer(ctx, &layers[i]))
            pushed++;
    }
    ASSERT_EQ(pushed, IUI_MAX_INPUT_LAYERS);

    for (int i = 0; i < IUI_MAX_INPUT_LAYERS + 2; i++)
        iui_remove_layer(ctx, layers[i]);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_input_layer_with_modal_compat(void)
{
    TEST(input_layer_with_modal_compat);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_begin_modal(ctx, "test_modal");
    iui_end_modal(ctx);

    /* Widget outside modal should be blocked */
    iui_rect_t widget_bounds = {50, 50, 100, 30};
    ASSERT_FALSE(iui_should_process_input(ctx, widget_bounds));

    iui_close_modal(ctx);
    ASSERT_TRUE(iui_should_process_input(ctx, widget_bounds));

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* Regions registered by modal content are not stored as surface regions; a
 * press inside one counts as a click inside the modal instead.
 */
static void test_input_layer_modal_region(void)
{
    TEST(input_layer_modal_region);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_rect_t region = {100, 100, 200, 150};
    iui_update_mouse_pos(ctx, 150.f, 150.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_begin_modal(ctx, "m");
    ASSERT_TRUE(iui_register_blocking_region(ctx, region));
    ASSERT_TRUE(ctx->modal.stack[0].clicked_inside);
    iui_end_modal(ctx);
    ASSERT_EQ(ctx->input_layer.region_count[ctx->input_layer.current_buffer],
              0);
    iui_close_modal(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Nested Overlay Tests */

static const char *g_nested_options[] = {"A", "B", "C", "D"};

/* One frame of a dropdown drawn inside a full-screen dialog */
static bool fullscreen_dropdown_frame(iui_context *ctx,
                                      iui_fullscreen_dialog_state *dialog,
                                      int *selected)
{
    bool changed = false;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    if (iui_fullscreen_dialog_begin(ctx, dialog, 800.f, 600.f)) {
        iui_dropdown_options options = {
            .options = g_nested_options,
            .option_count = 4,
            .selected_index = selected,
        };
        changed = iui_dropdown(ctx, &options);
        iui_fullscreen_dialog_end(ctx, dialog);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return changed;
}

/* A dropdown opened inside a full-screen dialog must stay open while the dialog
 * re-enters its own modal every frame, and must block the dialog's own controls
 * until it closes.
 */
static void test_dropdown_inside_fullscreen_dialog(void)
{
    TEST(dropdown_inside_fullscreen_dialog);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_fullscreen_dialog_state dialog = {0};
    int selected = 0;
    iui_fullscreen_dialog_open(&dialog, "Edit");
    for (int i = 0; i < 2; i++)
        fullscreen_dropdown_frame(ctx, &dialog, &selected);

    /* The dialog lays its content out below the header */
    float field_x = IUI_FULLSCREEN_DIALOG_PADDING + 10.f;
    float field_y = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT +
                    IUI_FULLSCREEN_DIALOG_PADDING + 10.f;
    iui_update_mouse_pos(ctx, field_x, field_y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 3; i++)
        fullscreen_dropdown_frame(ctx, &dialog, &selected);

    /* Pick "C" from the menu that is still open three frames later */
    float option_y = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT +
                     IUI_FULLSCREEN_DIALOG_PADDING + IUI_DROPDOWN_HEIGHT +
                     2.5f * IUI_DROPDOWN_ITEM_HEIGHT;
    iui_update_mouse_pos(ctx, field_x, option_y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    ASSERT_TRUE(fullscreen_dropdown_frame(ctx, &dialog, &selected));
    ASSERT_EQ(selected, 2);
    ASSERT_TRUE(dialog.open);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    /* Reopen, then press the dialog's close button: the dropdown on top takes
     * the click (closing itself) and the dialog stays open.
     */
    iui_update_mouse_pos(ctx, field_x, field_y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    iui_update_mouse_pos(ctx, IUI_FULLSCREEN_DIALOG_PADDING + 24.f,
                         IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT * 0.5f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    ASSERT_TRUE(dialog.open);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    /* Closing the dialog from the application releases everything */
    iui_fullscreen_dialog_close(&dialog);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* One frame of a dropdown and a menu drawn inside a modal side sheet.
 * Returns true if the first menu item was clicked.
 */
static bool side_sheet_frame(iui_context *ctx,
                             iui_side_sheet_state *sheet,
                             iui_menu_state *menu,
                             int *selected)
{
    bool clicked = false;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    if (iui_side_sheet_begin(ctx, sheet, 800.f, 600.f)) {
        iui_dropdown_options options = {
            .options = g_nested_options,
            .option_count = 4,
            .selected_index = selected,
        };
        iui_dropdown(ctx, &options);
        if (iui_menu_begin(ctx, menu, NULL)) {
            clicked =
                iui_menu_add_item(ctx, menu, &(iui_menu_item) {.text = "Item"});
            iui_menu_end(ctx, menu);
        }
        iui_side_sheet_end(ctx, sheet);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Overlays opened inside a modal side sheet nest above it instead of evicting
 * it (and being evicted by it the next frame).
 */
static void test_overlays_inside_modal_side_sheet(void)
{
    TEST(overlays_inside_modal_side_sheet);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_side_sheet_state sheet = {.modal = true, .anim_progress = 1.f};
    iui_menu_state menu = {0};
    int selected = 0;
    iui_side_sheet_open(&sheet);
    for (int i = 0; i < 2; i++)
        side_sheet_frame(ctx, &sheet, &menu, &selected);

    /* Open the dropdown, wait a few frames, then pick "D" */
    float field_x = 800.f - IUI_SIDE_SHEET_WIDTH + IUI_SIDE_SHEET_PADDING;
    float field_y = IUI_SIDE_SHEET_PADDING;
    test_simulate_click(ctx, field_x + 10.f, field_y + 10.f);
    for (int i = 0; i < 3; i++)
        side_sheet_frame(ctx, &sheet, &menu, &selected);
    test_simulate_click(
        ctx, field_x + 10.f,
        field_y + IUI_DROPDOWN_HEIGHT + 3.5f * IUI_DROPDOWN_ITEM_HEIGHT);
    side_sheet_frame(ctx, &sheet, &menu, &selected);
    ASSERT_EQ(selected, 3);
    ASSERT_TRUE(sheet.open);

    /* A menu inside the sheet works the same way */
    iui_menu_open(&menu, 600.f, 300.f);
    for (int i = 0; i < 3; i++)
        ASSERT_FALSE(side_sheet_frame(ctx, &sheet, &menu, &selected));
    ASSERT_TRUE(menu.open);
    test_simulate_click(
        ctx, 610.f, 300.f + IUI_MENU_PADDING_V + IUI_MENU_ITEM_HEIGHT * 0.5f);
    ASSERT_TRUE(side_sheet_frame(ctx, &sheet, &menu, &selected));

    /* The sheet keeps its modal after the nested overlays go away */
    iui_menu_close(&menu);
    side_sheet_frame(ctx, &sheet, &menu, &selected);
    ASSERT_TRUE(sheet.open);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* Orphaned Modal Tests */

/* A dropdown that stops being drawn while open (the application switched views)
 * must not keep blocking input.
 */
static void test_orphaned_dropdown_releases_modal(void)
{
    TEST(orphaned_dropdown_releases_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int selected = 0, clicks = 0;
    bool show_dropdown = true;
    for (int frame = 0; frame < 8; frame++) {
        if (frame == 1 || frame == 6)
            test_simulate_click(ctx, 30.f, 50.f);
        if (frame == 4)
            show_dropdown = false;
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
        if (show_dropdown) {
            iui_dropdown_options options = {
                .options = g_nested_options,
                .option_count = 4,
                .selected_index = &selected,
            };
            iui_dropdown(ctx, &options);
        } else if (iui_button(ctx, "Button", IUI_ALIGN_LEFT)) {
            clicks++;
        }
        iui_end_window(ctx);
        iui_end_frame(ctx);
        if (frame == 2)
            ASSERT_TRUE(iui_is_modal_active(ctx));
    }

    ASSERT_FALSE(iui_is_modal_active(ctx));
    ASSERT_EQ(clicks, 1);
    free(buffer);
    PASS();
}

/* The documented guard `if (menu.open) iui_menu_begin(...)` never calls the
 * menu again after iui_menu_close(); its modal must still be released.
 */
static void test_guarded_menu_close_releases_modal(void)
{
    TEST(guarded_menu_close_releases_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    iui_menu_open(&menu, 10.f, 20.f);
    for (int frame = 0; frame < 4; frame++) {
        if (frame == 2)
            iui_menu_close(&menu);
        iui_begin_frame(ctx, 0.016f);
        if (menu.open && iui_menu_begin(ctx, &menu, NULL))
            iui_menu_end(ctx, &menu);
        iui_end_frame(ctx);
        ASSERT_EQ(iui_is_modal_active(ctx), frame < 2);
    }

    free(buffer);
    PASS();
}

/* Overlays closed through their ctx-less close functions and then no longer
 * drawn release their modal at the end of the next frame, and so does a user
 * modal whose begin call stops.
 */
static void test_closed_overlays_release_modal(void)
{
    TEST(closed_overlays_release_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_dialog_state dialog = {0};
    iui_date_picker_state picker = {0};
    iui_search_view_state search = {0};
    iui_dialog_show(&dialog, "Title", "Message", "OK");
    iui_date_picker_show(&picker, 2026, 1, 1);
    iui_search_view_open(&search);

    iui_begin_frame(ctx, 0.016f);
    iui_dialog(ctx, &dialog, 800.f, 600.f);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));
    iui_dialog_close(&dialog);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_begin_frame(ctx, 0.016f);
    iui_date_picker(ctx, &picker, 800.f, 600.f);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));
    iui_date_picker_close(&picker);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_begin_frame(ctx, 0.016f);
    if (iui_search_view_begin(ctx, &search, 800.f, 600.f, "Search"))
        iui_search_view_end(ctx, &search);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));
    iui_search_view_close(&search);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    iui_begin_frame(ctx, 0.016f);
    iui_begin_modal(ctx, "user");
    iui_end_modal(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_is_modal_active(ctx));
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* User Modal Dismissal Tests */

/* One frame of an application that opens a user modal from a button. The modal
 * hosts a window; it closes when iui_modal_should_close() says so.
 */
static void user_modal_frame(iui_context *ctx, bool *open, iui_rect_t *btn)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    *btn = iui_get_layout_rect(ctx);
    if (iui_button(ctx, "Open", IUI_ALIGN_LEFT))
        *open = true;
    iui_end_window(ctx);
    if (*open) {
        iui_begin_modal(ctx, "user_modal");
        iui_begin_window(ctx, "Modal", 200, 200, 300, 200, 0);
        iui_text(ctx, IUI_ALIGN_LEFT, "Content");
        iui_end_window(ctx);
        iui_end_modal(ctx);
        if (iui_modal_should_close(ctx)) {
            iui_close_modal(ctx);
            *open = false;
        }
    }
    iui_end_frame(ctx);
}

/* A button that acts on press opens the modal one frame before the release of
 * that press; the release must not dismiss the modal.
 */
static void test_user_modal_ignores_opening_release(void)
{
    TEST(user_modal_ignores_opening_release);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool open = false;
    iui_rect_t btn = {0};
    user_modal_frame(ctx, &open, &btn);

    iui_update_mouse_pos(ctx, btn.x + 5.f, btn.y + 5.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);

    /* A real click outside still dismisses it */
    iui_update_mouse_pos(ctx, 50.f, 500.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_FALSE(open);
    ASSERT_FALSE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* A click on empty background of a window drawn inside the modal is a click
 * inside the modal, not a dismissal.
 */
static void test_user_modal_window_background_click(void)
{
    TEST(user_modal_window_background_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool open = true;
    iui_rect_t btn = {0};
    for (int i = 0; i < 2; i++)
        user_modal_frame(ctx, &open, &btn);

    iui_update_mouse_pos(ctx, 350.f, 350.f); /* inside "Modal", no widget */
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* Dismissal needs both ends of the click outside: a press outside dragged onto
 * the modal's empty background and released there keeps it open.
 */
static void test_user_modal_release_inside_keeps_open(void)
{
    TEST(user_modal_release_inside_keeps_open);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool open = true;
    iui_rect_t btn = {0};
    for (int i = 0; i < 2; i++)
        user_modal_frame(ctx, &open, &btn);

    iui_update_mouse_pos(ctx, 50.f, 500.f); /* outside "Modal" */
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    iui_update_mouse_pos(ctx, 350.f, 350.f); /* inside "Modal", no widget */
    user_modal_frame(ctx, &open, &btn);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    ASSERT_TRUE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* A user modal that does not fit on the owner stack reports it, so the caller
 * can skip its content and its iui_end_modal(); the scopes of the modals
 * already open stay balanced.
 */
static void test_modal_stack_overflow_reported(void)
{
    TEST(modal_stack_overflow_reported);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    char name[16];
    for (int i = 0; i < IUI_MODAL_STACK_DEPTH; i++) {
        snprintf(name, sizeof(name), "m%d", i);
        ASSERT_TRUE(iui_begin_modal(ctx, name));
    }
    ASSERT_EQ(ctx->modal.rendering, IUI_MODAL_STACK_DEPTH);
    ASSERT_FALSE(iui_begin_modal(ctx, "overflow"));
    ASSERT_EQ(ctx->modal.rendering, IUI_MODAL_STACK_DEPTH);
    ASSERT_EQ(ctx->modal.depth, IUI_MODAL_STACK_DEPTH);
    for (int i = IUI_MODAL_STACK_DEPTH; i > 0; i--) {
        ASSERT_EQ(ctx->modal.rendering, i);
        iui_end_modal(ctx);
    }
    ASSERT_EQ(ctx->modal.rendering, 0);
    ASSERT_FALSE(iui_begin_modal(NULL, "m0"));
    ASSERT_FALSE(iui_begin_modal(ctx, NULL));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Re-entering an open owner from the content of one nested in it links the two
 * owners' saved drawing slots into a loop. Closing the outer owner, which also
 * removes the nested one, must still finish and leave no modal drawing.
 */
static void test_modal_reentry_cycle_closes(void)
{
    TEST(modal_reentry_cycle_closes);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_begin_modal(ctx, "a"));
    ASSERT_TRUE(iui_begin_modal(ctx, "b")); /* nested in a */
    ASSERT_TRUE(iui_begin_modal(ctx, "a")); /* a again, inside b */
    iui_close_modal(ctx);
    ASSERT_EQ(ctx->modal.depth, 0);
    ASSERT_EQ(ctx->modal.rendering, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A full-screen dialog begun inside a scroll region lays its rows out from its
 * own left edge, and the scroll region resumes after the dialog ends.
 */
static void test_fullscreen_dialog_inside_scroll(void)
{
    TEST(fullscreen_dialog_inside_scroll);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_fullscreen_dialog_state dialog = {0};
    iui_fullscreen_dialog_open(&dialog, "Edit");
    iui_scroll_state scroll = {.scroll_x = 30.f};

    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Test", 100, 100, 400, 300, 0);
        iui_scroll_begin(ctx, &scroll, 0.f, 100.f);
        ASSERT_TRUE(iui_fullscreen_dialog_begin(ctx, &dialog, 800.f, 600.f));
        float row_x = ctx->layout.x;
        iui_newline(ctx);
        ASSERT_NEAR(ctx->layout.x, row_x, 0.01f);
        iui_fullscreen_dialog_end(ctx, &dialog);
        ASSERT_TRUE(ctx->active_scroll == &scroll);
        iui_scroll_end(ctx, &scroll);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    free(buffer);
    PASS();
}

/* Overlay Action Blocking Tests */

/* Click a snackbar action at x on the bar's centre line, optionally with a user
 * modal open.
 *
 * Returns the iui_snackbar() result.
 */
static bool snackbar_click_at(iui_context *ctx, float x, bool with_modal)
{
    iui_snackbar_state bar = {0};
    iui_snackbar_show(&bar, "Saved", 10.f, "Undo");
    iui_update_mouse_pos(ctx, x, 600.f - 16.f - 24.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    if (with_modal) {
        iui_begin_modal(ctx, "blocker");
        iui_end_modal(ctx);
    }
    bool clicked = iui_snackbar(ctx, &bar, 800.f, 600.f);
    if (with_modal)
        iui_close_modal(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Click a banner action at x on the banner's centre line.
 *
 * Returns the iui_banner() result.
 */
static int banner_click_at(iui_context *ctx, float x, bool with_modal)
{
    iui_banner_options options = {.message = "Offline", .action1 = "Retry"};
    iui_begin_frame(ctx, 0.016f);
    if (with_modal) {
        iui_begin_modal(ctx, "blocker");
        iui_end_modal(ctx);
    }
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    iui_rect_t row = iui_get_layout_rect(ctx);
    float height = fmaxf(IUI_BANNER_MIN_HEIGHT,
                         ctx->font_height * 2 + IUI_BANNER_PADDING * 2);
    iui_update_mouse_pos(ctx, x, row.y + height * 0.5f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    int result = iui_banner(ctx, &options);
    iui_end_window(ctx);
    if (with_modal)
        iui_close_modal(ctx);
    iui_end_frame(ctx);
    return result;
}

/* Click a rich tooltip action at (x, y) in a window of height @win_h whose
 * first row is the anchor. A short window clamps the tooltip over the anchor
 * row, which is the only way its action can be under the pointer while the
 * anchor is hovered.
 */
static bool tooltip_click_at(iui_context *ctx,
                             float win_h,
                             float x,
                             float y,
                             bool with_modal)
{
    iui_update_mouse_pos(ctx, x, y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    if (with_modal) {
        iui_begin_modal(ctx, "blocker");
        iui_end_modal(ctx);
    }
    iui_begin_window(ctx, "Tip", 0, 0, 400, win_h, IUI_WINDOW_PINNED);
    bool clicked = iui_tooltip_rich(ctx, NULL, "Body", "Act");
    iui_end_window(ctx);
    if (with_modal)
        iui_close_modal(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Snackbar, banner and rich tooltip actions are hit-tested like other widgets,
 * so an open modal blocks them.
 */
static void test_modal_blocks_overlay_actions(void)
{
    TEST(modal_blocks_overlay_actions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    float snackbar_x = -1.f;
    for (float x = 0.f; x < 800.f && snackbar_x < 0.f; x += 4.f) {
        if (snackbar_click_at(ctx, x, false))
            snackbar_x = x;
    }
    ASSERT_TRUE(snackbar_x >= 0.f);
    ASSERT_FALSE(snackbar_click_at(ctx, snackbar_x, true));
    ASSERT_TRUE(snackbar_click_at(ctx, snackbar_x, false));

    /* A press that starts off the action and is released on it is no click */
    {
        iui_snackbar_state bar = {0};
        iui_snackbar_show(&bar, "Saved", 10.f, "Undo");
        iui_update_mouse_pos(ctx, 5.f, 5.f);
        iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_FALSE(iui_snackbar(ctx, &bar, 800.f, 600.f));
        iui_end_frame(ctx);
        iui_update_mouse_pos(ctx, snackbar_x, 600.f - 16.f - 24.f);
        iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_FALSE(iui_snackbar(ctx, &bar, 800.f, 600.f));
        iui_end_frame(ctx);

        /* The release of a press elsewhere, delivered in the frame of a new
         * press on the action, does not click it before its own release
         */
        iui_update_mouse_pos(ctx, 5.f, 5.f);
        iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        iui_end_frame(ctx);
        iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_update_mouse_pos(ctx, snackbar_x, 600.f - 16.f - 24.f);
        iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_FALSE(iui_snackbar(ctx, &bar, 800.f, 600.f));
        iui_end_frame(ctx);
        iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_snackbar(ctx, &bar, 800.f, 600.f));
        iui_end_frame(ctx);
    }

    float banner_x = -1.f;
    for (float x = 0.f; x < 800.f && banner_x < 0.f; x += 4.f) {
        if (banner_click_at(ctx, x, false) == 1)
            banner_x = x;
    }
    ASSERT_TRUE(banner_x >= 0.f);
    ASSERT_EQ(banner_click_at(ctx, banner_x, true), 0);
    ASSERT_EQ(banner_click_at(ctx, banner_x, false), 1);

    /* Search for a window height and pointer position where the rich tooltip
     * action is clickable at all, then block it with a modal.
     */
    float tip_h = -1.f, tip_x = 0.f, tip_y = 0.f;
    for (float h = 40.f; h < 200.f && tip_h < 0.f; h += 4.f) {
        /* Windows keep their first size: start over for every height */
        ctx = create_test_context(buffer, false);
        ASSERT_NOT_NULL(ctx);
        for (float y = 0.f; y < h && tip_h < 0.f; y += 2.f) {
            for (float x = 0.f; x < 400.f && tip_h < 0.f; x += 8.f) {
                if (tooltip_click_at(ctx, h, x, y, false)) {
                    tip_h = h;
                    tip_x = x;
                    tip_y = y;
                }
            }
        }
    }
    ASSERT_TRUE(tip_h > 0.f);
    ASSERT_FALSE(tooltip_click_at(ctx, tip_h, tip_x, tip_y, true));
    ASSERT_TRUE(tooltip_click_at(ctx, tip_h, tip_x, tip_y, false));

    free(buffer);
    PASS();
}

/* Full-screen dialog content lays out like a window: widgets render and take
 * clicks outside any window, and a dialog begun inside a window hands the
 * window and its layout back unchanged.
 */
static void test_fullscreen_dialog_content_layout(void)
{
    TEST(fullscreen_dialog_content_layout);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_fullscreen_dialog_state dialog = {0};
    iui_fullscreen_dialog_open(&dialog, "Edit");
    bool clicked = false;
    for (int frame = 0; frame < 3; frame++) {
        if (frame == 2) {
            /* First content row, left aligned below the 56dp header */
            iui_update_mouse_pos(ctx, IUI_FULLSCREEN_DIALOG_PADDING + 10.f,
                                 IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT +
                                     IUI_FULLSCREEN_DIALOG_PADDING + 12.f);
            iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        if (iui_fullscreen_dialog_begin(ctx, &dialog, 800.f, 600.f)) {
            int texts = g_draw_text_calls;
            clicked = iui_button(ctx, "Content", IUI_ALIGN_LEFT);
            ASSERT_TRUE(g_draw_text_calls > texts);
            iui_fullscreen_dialog_end(ctx, &dialog);
        }
        ASSERT_NULL(ctx->current_window);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(clicked);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_rect_t before = iui_get_layout_rect(ctx);
    iui_rect_t window = iui_get_window_rect(ctx);
    int clip_depth = ctx->clip.depth;
    if (iui_fullscreen_dialog_begin(ctx, &dialog, 800.f, 600.f)) {
        iui_text(ctx, IUI_ALIGN_LEFT, "row");
        iui_newline(ctx);
        iui_fullscreen_dialog_end(ctx, &dialog);
    }
    iui_rect_t after = iui_get_layout_rect(ctx);
    iui_rect_t window_after = iui_get_window_rect(ctx);
    ASSERT_NEAR(after.x, before.x, 0.001f);
    ASSERT_NEAR(after.y, before.y, 0.001f);
    ASSERT_NEAR(after.width, before.width, 0.001f);
    ASSERT_NEAR(window_after.width, window.width, 0.001f);
    ASSERT_EQ(ctx->clip.depth, clip_depth);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static float g_dial_cx, g_dial_cy;
static void capture_hand(float x0,
                         float y0,
                         float x1,
                         float y1,
                         float width,
                         uint32_t color,
                         void *user)
{
    (void) x1, (void) y1, (void) width, (void) color, (void) user;
    g_dial_cx = x0, g_dial_cy = y0;
}

/* Open a 24H time picker at 09:30 and click the dial at @radius from its
 * center, @pos twelfths of a turn clockwise from the top.
 *
 * Returns the hour.
 */
static int pick_24h_hour(iui_context *ctx, float radius, int pos)
{
    iui_time_picker_state picker = {0};
    iui_time_picker_show(&picker, 9, 30, true);
    for (int frame = 0; frame < 3; frame++) {
        if (frame == 2) {
            float angle = (float) (pos - 3) * (2.f * IUI_PI / 12.f);
            iui_update_mouse_pos(ctx, g_dial_cx + radius * cosf(angle),
                                 g_dial_cy + radius * sinf(angle));
            iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_time_picker(ctx, &picker, 800.f, 800.f);
        iui_end_frame(ctx);
    }
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_update_mouse_pos(ctx, 0.f, 0.f);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_end_frame(ctx);
    return picker.hour;
}

/* The 24H dial reaches every hour: 12 and 1-11 on the outer ring, 00 and 13-23
 * on the inner one.
 */
static void test_time_picker_24h_inner_ring(void)
{
    TEST(time_picker_24h_inner_ring);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_line = capture_hand;

    float outer = IUI_TIME_PICKER_DIAL_SIZE * 0.5f * 0.75f;
    float inner = outer - IUI_TIME_PICKER_SELECTOR_SIZE;
    g_dial_cx = g_dial_cy = -1.f;
    pick_24h_hour(ctx, outer, 0); /* locate the dial */
    ASSERT_TRUE(g_dial_cx > 0.f);

    ASSERT_EQ(pick_24h_hour(ctx, outer, 0), 12);
    ASSERT_EQ(pick_24h_hour(ctx, outer, 3), 3);
    ASSERT_EQ(pick_24h_hour(ctx, inner, 0), 0);
    ASSERT_EQ(pick_24h_hour(ctx, inner, 3), 15);
    ASSERT_EQ(pick_24h_hour(ctx, inner, 11), 23);

    free(buffer);
    PASS();
}

/* Test Suite Runners */

void run_input_layer_tests(void)
{
    SECTION_BEGIN("Input Layer System");
    test_input_layer_initial_state();
    test_input_layer_push_remove();
    test_input_layer_blocks_underneath();
    test_input_layer_stack_overflow_guard();
    test_input_layer_with_modal_compat();
    test_input_layer_modal_region();
    SECTION_END();
}

void run_modal_tests(void)
{
    SECTION_BEGIN("Modal Blocking");
    test_modal_blocking_state();
    test_modal_input_blocking();
    test_modal_inside_interaction();
    test_modal_clicked_inside_tracking();
    test_modal_close_preserves_other_layers();
    test_modal_blocks_background_keyboard();
    test_modal_nested_guard();
    test_modal_extended_functions();
    test_dropdown_inside_fullscreen_dialog();
    test_overlays_inside_modal_side_sheet();
    test_orphaned_dropdown_releases_modal();
    test_guarded_menu_close_releases_modal();
    test_closed_overlays_release_modal();
    test_user_modal_ignores_opening_release();
    test_user_modal_window_background_click();
    test_user_modal_release_inside_keeps_open();
    test_modal_stack_overflow_reported();
    test_modal_reentry_cycle_closes();
    test_fullscreen_dialog_inside_scroll();
    test_fullscreen_dialog_content_layout();
    test_time_picker_24h_inner_ring();
    SECTION_END();
}

void run_snackbar_tests(void)
{
    SECTION_BEGIN("Snackbar");
    test_snackbar_show_close();
    test_snackbar_with_action();
    test_snackbar_auto_dismiss();
    test_snackbar_persistent();
    test_snackbar_null_safety();
    test_modal_blocks_overlay_actions();
    SECTION_END();
}

void run_elevation_tests(void)
{
    SECTION_BEGIN("Elevation/Shadow");
    test_elevation_enum_values();
    test_draw_shadow_level_zero();
    test_draw_shadow_multi_layer();
    test_draw_elevated_box();
    test_IUI_CARD_ELEVATED_has_shadow();
    test_shadow_null_safety();
    SECTION_END();
}

void run_textfield_icon_tests(void)
{
    SECTION_BEGIN("TextField Icons");
    test_textfield_basic();
    test_textfield_with_icons();
    test_textfield_password_mode();
    test_textfield_null_safety();
    SECTION_END();
}

/* Draw @menu with one item for two frames; returns its width */
static float menu_width_for(iui_context *ctx,
                            iui_menu_state *menu,
                            const iui_menu_item *item)
{
    iui_menu_open(menu, 10.f, 10.f);
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        if (iui_menu_begin(ctx, menu, NULL)) {
            iui_menu_add_item(ctx, menu, item);
            iui_menu_end(ctx, menu);
        }
        iui_end_frame(ctx);
    }
    iui_menu_close(menu);
    iui_begin_frame(ctx, 0.016f);
    if (iui_menu_begin(ctx, menu, NULL))
        iui_menu_end(ctx, menu);
    iui_end_frame(ctx);
    return menu->width;
}

/* A menu widens to fit its widest item (label and shortcut), within the max
 * width, so long labels do not run past the surface
 */
static void test_menu_width_fits_items(void)
{
    TEST(menu_width_fits_items);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    /* Short items keep the minimum width */
    ASSERT_NEAR(menu_width_for(ctx, &menu, &(iui_menu_item) {.text = "Open"}),
                IUI_MENU_MIN_WIDTH, 0.01f);

    /* 16 + 6 characters at 8px, padding on both sides and between them */
    iui_menu_item wide = {
        .text = "Export as PDF...",
        .trailing_text = "Ctrl+E",
    };
    float expect = 8.f * 22.f + IUI_MENU_PADDING_H * 3.f;
    ASSERT_NEAR(menu_width_for(ctx, &menu, &wide), expect, 0.01f);

    /* Never past the max width */
    iui_menu_item huge = {
        .text = "A label much longer than any menu should ever be shown",
        .leading_icon = "add",
    };
    ASSERT_NEAR(menu_width_for(ctx, &menu, &huge), IUI_MENU_MAX_WIDTH, 0.01f);

    free(buffer);
    PASS();
}

void run_menu_tests(void)
{
    SECTION_BEGIN("Menu Component");
    test_menu_open_close();
    test_menu_null_safety();
    test_menu_begin_end();
    test_menu_item_basic();
    test_menu_close_releases_modal();
    test_menu_replacement_owns_modal();
    test_menu_consumes_dismissal_click();
    test_menu_item_ignores_opening_press();
    test_menu_width_fits_items();
    SECTION_END();
}

void run_dialog_tests(void)
{
    SECTION_BEGIN("Dialog Component");
    test_dialog_show_close();
    test_dialog_button_count();
    test_dialog_null_safety();
    test_dialog_render();
    test_dialog_close_releases_modal();
    test_dialog_long_utf8_button_label();
    test_dialog_clips_long_message();
    SECTION_END();
}
