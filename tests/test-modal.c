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

    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "test_modal"});
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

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

    test_mouse_pos(ctx, 50, 50);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_rect_t test_bounds = {40, 40, 100, 30};
    iui_state_t state_before = iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state_before, IUI_STATE_PRESSED);

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "blocking_test"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    iui_state_t state_blocked =
        iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state_blocked, IUI_STATE_DEFAULT);

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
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

    test_mouse_pos(ctx, 50, 50);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_rect_t test_bounds = {40, 40, 100, 30};

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "interaction_test"});

    iui_state_t state_inside = iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state_inside, IUI_STATE_PRESSED);

    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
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

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "click_test"});

    test_mouse_pos(ctx, 50, 50);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_rect_t test_bounds = {40, 40, 100, 30};

    iui_state_t state = iui_get_component_state(ctx, test_bounds, false);
    ASSERT_EQ(state, IUI_STATE_PRESSED);

    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    ASSERT_FALSE(iui_overlay_dismissed(ctx));
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_FALSE(iui_overlay_dismissed(ctx));
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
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
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "modal"});
    ASSERT_TRUE(iui_register_blocking_region(ctx, bounds));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);

    test_mouse_pos(ctx, 50.f, 50.f);
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "modal"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    int other_layer = 0;
    ASSERT_TRUE(iui_push_layer(ctx, &other_layer));
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_EQ(ctx->input_layer.layer_depth, 1);
    ASSERT_EQ(ctx->input_layer.layer_stack[0].id, other_layer);
    ASSERT_TRUE(iui_pointer_in(ctx, bounds));
    iui_remove_layer(ctx, other_layer);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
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
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "modal"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    test_key(ctx, IUI_KEY_ENTER);
    ASSERT_FALSE(
        iui_button(ctx, &(iui_button_options) {.label = "Button",
                                               .alignment = IUI_ALIGN_LEFT}));
    ASSERT_EQ(ctx->key_pressed, IUI_KEY_ENTER);

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_pop_id(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* With the modal gone, the focused button takes Enter again */
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Background", 0, 0, 400, 300, 0);
    ASSERT_TRUE(iui_push_id(ctx, "window", sizeof("window")));
    test_key(ctx, IUI_KEY_ENTER);
    ASSERT_TRUE(
        iui_button(ctx, &(iui_button_options) {.label = "Button",
                                               .alignment = IUI_ALIGN_LEFT}));
    iui_pop_id(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

static void test_modal_nested_guard(void)
{
    TEST(modal_nested_guard);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_TRUE(ctx != NULL);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "first_modal"});
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "second_modal"});
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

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
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Test modal functions */
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "test_modal"});
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Test modal should close (should be false initially) */
    ASSERT_FALSE(iui_overlay_dismissed(ctx));

    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Snackbar Tests */

#if defined(CONFIG_MODULE_CONTAINER)
static void test_snackbar_show_close(void)
{
    TEST(snackbar_show_close);

    iui_snackbar_state snackbar = {0};

    ASSERT_FALSE(snackbar.open);

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                  .state = &snackbar,
                                                  .message = "Test message",
                                                  .duration = 3.f,
                                                  .buttons = NULL});
    ASSERT_TRUE(snackbar.open);
    ASSERT_TRUE(!strcmp(snackbar.message, "Test message"));
    ASSERT_NEAR(snackbar.duration, 3.f, 0.001f);
    ASSERT_NEAR(snackbar.timer, 3.f, 0.001f);
    ASSERT_TRUE(snackbar.action_label == NULL);

    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                   .state = &snackbar});
    ASSERT_FALSE(snackbar.open);
    ASSERT_NEAR(snackbar.timer, 0.f, 0.001f);

    PASS();
}

static void test_snackbar_with_action(void)
{
    TEST(snackbar_with_action);

    iui_snackbar_state snackbar = {0};

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                  .state = &snackbar,
                                                  .message = "Item deleted",
                                                  .duration = 5.f,
                                                  .buttons = "Undo"});
    ASSERT_TRUE(snackbar.open);
    ASSERT_TRUE(!strcmp(snackbar.action_label, "Undo"));
    ASSERT_NEAR(snackbar.duration, 5.f, 0.001f);

    PASS();
}
#endif

static void test_snackbar_auto_dismiss(void)
{
    TEST(snackbar_auto_dismiss);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_snackbar_state snackbar = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &snackbar,
                                                 .message = "Timed message",
                                                 .duration = 1.f,
                                                 .buttons = NULL});

    for (int i = 0; i < 50; i++) {
        iui_begin_frame(ctx, 0.05f);
        bool result = iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &snackbar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f});
        iui_end_frame(ctx);
        (void) result;
        if (!snackbar.open)
            break;
    }

    ASSERT_FALSE(snackbar.open);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER)
static void test_snackbar_persistent(void)
{
    TEST(snackbar_persistent);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_snackbar_state snackbar = {0};

    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                            .state = &snackbar,
                                            .message = "Persistent message",
                                            .duration = 0.f,
                                            .buttons = NULL});
    ASSERT_TRUE(snackbar.open);

    for (int i = 0; i < 100; i++) {
        iui_begin_frame(ctx, 0.05f);
        iui_overlay_begin(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &snackbar,
                                                 .screen_w = 800.f,
                                                 .screen_h = 600.f});
        iui_end_frame(ctx);
    }

    ASSERT_TRUE(snackbar.open);

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                  .state = &snackbar});
    ASSERT_FALSE(snackbar.open);

    free(buffer);
    PASS();
}
#endif

static void test_snackbar_null_safety(void)
{
    TEST(snackbar_null_safety);

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                  .state = NULL,
                                                  .message = "Test",
                                                  .duration = 1.f,
                                                  .buttons = NULL});
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                   .state = NULL});

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);
    bool result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                    .state = NULL,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f});
    iui_end_frame(ctx);
    ASSERT_FALSE(result);

    iui_snackbar_state snackbar = {0};
    iui_begin_frame(ctx, 0.016f);
    result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                    .state = &snackbar,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f});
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

#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_EQ(g_draw_box_calls, 5);
#else
    ASSERT_EQ(g_draw_box_calls, 0); /* the shadow is a no-op */
#endif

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

#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_EQ(g_draw_box_calls, 6);
#else
    ASSERT_EQ(g_draw_box_calls, 1); /* the box alone */
#endif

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

#if defined(CONFIG_MODULE_CONTAINER)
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

#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_TRUE(g_draw_box_calls >= 6);
#else
    ASSERT_TRUE(g_draw_box_calls >= 1);
#endif

    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

static void test_shadow_null_safety(void)
{
    TEST(shadow_null_safety);

    iui_rect_t bounds = {0, 0, 100, 50};
    iui_draw_shadow(NULL, bounds, 8.f, IUI_ELEVATION_3);
    iui_draw_elevated_box(NULL, bounds, 8.f, IUI_ELEVATION_2, 0xFFFFFFFF);

    PASS();
}

/* TextField Icons Tests */

#if defined(CONFIG_MODULE_INPUT)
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

    iui_value_result result =
        iui_textfield(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_FALSE(result.changed);
    ASSERT_FALSE(result.committed);
    ASSERT_FALSE(cursor.leading_icon_clicked);
    ASSERT_FALSE(cursor.trailing_icon_clicked);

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

    iui_value_result result =
        iui_textfield(ctx, text, sizeof(text), &cursor, &opts);
    ASSERT_FALSE(result.changed);
    ASSERT_FALSE(cursor.leading_icon_clicked);
    ASSERT_FALSE(cursor.trailing_icon_clicked);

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

    iui_value_result result =
        iui_textfield(ctx, password, sizeof(password), &cursor, &opts);
    ASSERT_FALSE(result.changed);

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
    iui_value_result result = iui_textfield(ctx, NULL, 64, &cursor, NULL);
    ASSERT_FALSE(result.changed);

    char text[64] = "test";
    result = iui_textfield(ctx, text, sizeof(text), NULL, NULL);
    ASSERT_FALSE(result.changed);

    result = iui_textfield(ctx, text, 0, &cursor, NULL);
    ASSERT_FALSE(result.changed);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

/* Menu Component Tests */

static void test_menu_open_close(void)
{
    TEST(menu_open_close);

    iui_menu_state menu = {0};

    ASSERT_FALSE(menu.open);
    ASSERT_FALSE(menu.open);

    iui_overlay_open(
        NULL,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 100.f, .y = 50.f});
    ASSERT_TRUE(menu.open);
    ASSERT_TRUE(menu.open);
    ASSERT_NEAR(menu.x, 100.f, 0.1f);
    ASSERT_NEAR(menu.y, 50.f, 0.1f);

    iui_overlay_close(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    ASSERT_FALSE(menu.open);
    ASSERT_FALSE(menu.open);

    PASS();
}

static void test_menu_null_safety(void)
{
    TEST(menu_null_safety);

    iui_overlay_open(
        NULL, &(iui_overlay_opts_t) {
                  .kind = IUI_OVERLAY_MENU, .state = NULL, .x = 0, .y = 0});
    iui_overlay_close(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = NULL});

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

    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));

    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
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
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));

    float initial_height = menu.height;

    iui_overlay_item_t item = {.text = "Test Item"};
    bool clicked = iui_overlay_item(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu},
        &item);
    ASSERT_FALSE(clicked);

    ASSERT_TRUE(menu.height > initial_height);

    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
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
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    /* Simulate an item handler closing the menu mid-frame */
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    ASSERT_EQ(ctx->modal.depth, 0);
    iui_end_frame(ctx);

    /* Closed between frames: the next begin releases the modal */
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    iui_begin_frame(ctx, 0.016f);
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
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
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &old, .x = 10.f, .y = 20.f});
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &old}));
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &old});
    iui_end_frame(ctx);

    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &old});
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                 .state = &replacement,
                                                 .x = 20.f,
                                                 .y = 30.f});
    test_mouse_pos(ctx, 260.f, 260.f);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = &replacement}));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                .state = &replacement});
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &old}));
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    ASSERT_EQ(ctx->modal.depth, 1);
    ASSERT_FALSE(iui_pointer_in(ctx, (iui_rect_t) {250, 250, 40, 40}));

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                  .state = &replacement});
    ASSERT_FALSE(
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = &replacement}));
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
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
    iui_overlay_item_t item = {.text = "Item"};
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_overlay_begin(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
        test_mouse_pos(ctx, menu.x + 5.f, menu.y + menu.height + 5.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        ASSERT_EQ(
            iui_overlay_item(ctx,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &menu},
                             &item),
            frame == 1);
        if (frame == 1) {
            iui_overlay_close(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &menu});
            ASSERT_EQ(ctx->mouse_pressed, 0);
            ASSERT_EQ(ctx->mouse_released, 0);
        }
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &menu});
        iui_end_frame(ctx);
    }

    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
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
        iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &menu,
                                                     .x = 200.f,
                                                     .y = 100.f});
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_overlay_begin(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &menu});
        iui_end_frame(ctx);

        test_mouse_pos(ctx, 10.f, 10.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT,
                           batched ? IUI_MOUSE_LEFT : 0);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_overlay_begin(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &menu});
        ASSERT_FALSE(menu.open);
        ASSERT_FALSE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
        ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_RIGHT);
        ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_RIGHT);
        ASSERT_EQ(ctx->mouse_released, 0);
        ASSERT_EQ(
            iui_get_component_state(ctx, (iui_rect_t) {0, 0, 50, 50}, false),
            IUI_STATE_HOVERED);
        iui_end_frame(ctx);

        if (!batched) {
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT);
            iui_begin_frame(ctx, 0.016f);
            ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_RIGHT);
            iui_end_frame(ctx);
        }
    }

    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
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

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .title = "Title",
                                                  .message = "Message",
                                                  .buttons = "OK"});
    ASSERT_TRUE(dialog.open);
    ASSERT_NOT_NULL(dialog.title);
    ASSERT_NOT_NULL(dialog.message);
    ASSERT_NOT_NULL(dialog.buttons);
    ASSERT_EQ(dialog.button_count, 1);
    ASSERT_EQ(dialog.selected_button, -1);

    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = &dialog});
    ASSERT_FALSE(dialog.open);
    ASSERT_NULL(dialog.title);
    ASSERT_NULL(dialog.message);
    ASSERT_NULL(dialog.buttons);
    ASSERT_EQ(dialog.button_count, 0);

    PASS();
}

#if defined(CONFIG_MODULE_PICKER)
/* Alpha of the full-screen scrim box of the last frame, or -1 if none */
static int logged_scrim_alpha(float w, float h)
{
    int alpha = -1;
    for (int i = 0; i < g_box_log_count; i++) {
        iui_rect_t r = g_box_log[i].rect;
        if (r.x == 0.f && r.y == 0.f && r.width >= w && r.height >= h &&
            (g_box_log[i].color & 0x00FFFFFFu) == 0)
            alpha = (int) (g_box_log[i].color >> 24);
    }
    return alpha;
}

/* One frame of an open dialog or picker over a 400x300 screen; returns the
 * scrim alpha drawn
 */
static int surface_scrim_frame(iui_context *ctx,
                               iui_overlay_kind_t kind,
                               void *state)
{
    iui_overlay_opts_t o = {.kind = kind,
                            .state = state,
                            .screen_w = 400.f,
                            .screen_h = 300.f,
                            .title = "T",
                            .message = "M",
                            .buttons = "OK"};
    g_box_log_count = 0;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_overlay_begin(ctx, &o);
    iui_overlay_end(ctx, &o);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return logged_scrim_alpha(400.f, 300.f);
}

/* The scrim of a dialog and of the pickers fades in from the frame they open
 * instead of appearing at full strength, and its strength follows the alpha of
 * the theme's scrim color
 */
static void test_modal_surface_scrim_fade_and_theme_alpha(void)
{
    TEST(modal_surface_scrim_fade_and_theme_alpha);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    for (int half = 0; half < 2; half++) {
        if (half) {
            iui_theme_t theme = *iui_get_theme(ctx);
            theme.scrim = 0x40000000u; /* alpha 0x40: a quarter */
            iui_set_theme(ctx, &theme);
        }
        int full = IUI_SCRIM_ALPHA * (half ? 0x40 : 0xFF) / 0xFF;

        iui_dialog_state dialog = {0};
        iui_date_picker_state date = {0};
        iui_time_picker_state time = {0};
        iui_overlay_opts_t dlg = {.kind = IUI_OVERLAY_DIALOG,
                                  .state = &dialog,
                                  .title = "T",
                                  .message = "M",
                                  .buttons = "OK"};
        iui_overlay_open(ctx, &dlg);
        iui_overlay_open(ctx,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                                .state = &date,
                                                .year = 2026,
                                                .month = 6,
                                                .day = 15});
        iui_overlay_open(ctx,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                                .state = &time,
                                                .hour = 10,
                                                .minute = 30});
        struct {
            iui_overlay_kind_t kind;
            void *state;
        } surfaces[] = {{IUI_OVERLAY_DIALOG, &dialog},
                        {IUI_OVERLAY_DATE_PICKER, &date},
                        {IUI_OVERLAY_TIME_PICKER, &time}};
        for (int i = 0; i < 3; i++) {
            int first =
                surface_scrim_frame(ctx, surfaces[i].kind, surfaces[i].state);
            ASSERT_TRUE(first > 0 && first < full);
            int last = first;
            for (int f = 0; f < 20; f++)
                last = surface_scrim_frame(ctx, surfaces[i].kind,
                                           surfaces[i].state);
            ASSERT_EQ(last, full);
            /* Opening a visible surface again does not restart the fade */
            iui_overlay_open(ctx,
                             &(iui_overlay_opts_t) {.kind = surfaces[i].kind,
                                                    .state = surfaces[i].state,
                                                    .year = 2026,
                                                    .month = 6,
                                                    .day = 15,
                                                    .hour = 10,
                                                    .minute = 30,
                                                    .title = "T",
                                                    .message = "M",
                                                    .buttons = "OK"});
            ASSERT_EQ(
                surface_scrim_frame(ctx, surfaces[i].kind, surfaces[i].state),
                full);
            /* Close it so that the next surface starts alone */
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = surfaces[i].kind,
                                            .state = surfaces[i].state});
        }
    }

    free(buffer);
    PASS();
}

/* Closing a dialog or picker fades its scrim out over the next frames, as
 * opening fades it in, instead of removing it at once; a closed one whose scrim
 * is gone draws none
 */
static void test_modal_surface_scrim_fades_out(void)
{
    TEST(modal_surface_scrim_fades_out);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    int full = IUI_SCRIM_ALPHA;

    iui_dialog_state dialog = {0};
    iui_date_picker_state date = {0};
    iui_time_picker_state time = {0};
    struct {
        iui_overlay_kind_t kind;
        void *state;
    } surfaces[] = {{IUI_OVERLAY_DIALOG, &dialog},
                    {IUI_OVERLAY_DATE_PICKER, &date},
                    {IUI_OVERLAY_TIME_PICKER, &time}};
    for (int i = 0; i < 3; i++) {
        iui_overlay_opts_t o = {.kind = surfaces[i].kind,
                                .state = surfaces[i].state,
                                .year = 2026,
                                .month = 6,
                                .day = 15,
                                .hour = 10,
                                .minute = 30,
                                .title = "T",
                                .message = "M",
                                .buttons = "OK"};
        iui_overlay_open(ctx, &o);
        int alpha = 0;
        for (int f = 0; f < 30; f++)
            alpha = surface_scrim_frame(ctx, o.kind, o.state);
        ASSERT_EQ(alpha, full);

        iui_overlay_close(ctx, &o);
        int prev = full, frames = 0;
        for (; frames < 60; frames++) {
            alpha = surface_scrim_frame(ctx, o.kind, o.state);
            if (alpha < 0)
                break;
            /* Each frame is fainter than the last, none is at full strength */
            ASSERT_TRUE(alpha < prev);
            prev = alpha;
        }
        ASSERT_TRUE(frames > 1 && frames < 60);

        /* Closed by Escape: the scrim is there on that very frame, once */
        iui_overlay_open(ctx, &o);
        for (int f = 0; f < 30; f++)
            surface_scrim_frame(ctx, o.kind, o.state);
        test_key(ctx, IUI_KEY_ESCAPE);
        alpha = surface_scrim_frame(ctx, o.kind, o.state);
        ASSERT_TRUE(alpha > 0 && alpha <= full);
        int boxes = 0;
        for (int b = 0; b < g_box_log_count; b++)
            boxes += g_box_log[b].rect.width >= 400.f &&
                     g_box_log[b].rect.height >= 300.f &&
                     (g_box_log[b].color & 0x00FFFFFFu) == 0;
        ASSERT_EQ(boxes, 1);
        while (surface_scrim_frame(ctx, o.kind, o.state) >= 0)
            ;

        /* Reopened after the fade, it fades in from nothing again */
        iui_overlay_open(ctx, &o);
        alpha = surface_scrim_frame(ctx, o.kind, o.state);
        ASSERT_TRUE(alpha > 0 && alpha < full);
        for (int f = 0; f < 30; f++)
            surface_scrim_frame(ctx, o.kind, o.state);

        /* Closed and reopened with no frame between, whose fade-out never ran,
         * it still fades in
         */
        iui_overlay_close(ctx, &o);
        iui_overlay_open(ctx, &o);
        alpha = surface_scrim_frame(ctx, o.kind, o.state);
        ASSERT_TRUE(alpha > 0 && alpha < full);
        iui_overlay_close(ctx, &o);
        while (surface_scrim_frame(ctx, o.kind, o.state) >= 0)
            ;
    }

    free(buffer);
    PASS();
}
#endif

static void test_dialog_button_count(void)
{
    TEST(dialog_button_count);

    iui_dialog_state dialog = {0};

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .title = "T",
                                                  .message = "M",
                                                  .buttons = "OK"});
    ASSERT_EQ(dialog.button_count, 1);
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = &dialog});

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .title = "T",
                                                  .message = "M",
                                                  .buttons = "Cancel;OK"});
    ASSERT_EQ(dialog.button_count, 2);
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = &dialog});

    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                            .state = &dialog,
                                            .title = "T",
                                            .message = "M",
                                            .buttons = "Cancel;Discard;Save"});
    ASSERT_EQ(dialog.button_count, 3);
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = &dialog});

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .title = "T",
                                                  .message = "M",
                                                  .buttons = ""});
    ASSERT_EQ(dialog.button_count, 0);
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = &dialog});

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .title = "T",
                                                  .message = "M",
                                                  .buttons = NULL});
    ASSERT_EQ(dialog.button_count, 0);
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = &dialog});

    PASS();
}

static void test_dialog_null_safety(void)
{
    TEST(dialog_null_safety);

    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = NULL,
                                                  .title = "Title",
                                                  .message = "Message",
                                                  .buttons = "OK"});
    iui_overlay_close(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                   .state = NULL});

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 0.016f);

    int result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                    .state = NULL,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f});
    ASSERT_EQ(result, -1);

    iui_dialog_state dialog = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "T",
                                                 .message = "M",
                                                 .buttons = "OK"});
    result = iui_overlay_begin(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                     .state = &dialog,
                                     .screen_w = 800.f,
                                     .screen_h = 600.f});
    ASSERT_EQ(result, -1);

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog});
    result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f});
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
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Confirm",
                                                 .message = "Are you sure?",
                                                 .buttons = "Cancel;OK"});

    iui_begin_frame(ctx, 0.016f);

    reset_counters();
    int result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f});

    ASSERT_EQ(result, -1);

#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_TRUE(g_draw_box_calls >= 8);
#else
    ASSERT_TRUE(g_draw_box_calls >= 2); /* scrim and container */
#endif

    iui_end_frame(ctx);
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog});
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
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = "Message",
                                                 .buttons = buttons});
    g_text_utf8_ok = true;
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    iui_end_frame(ctx);
    ASSERT_TRUE(g_text_utf8_ok);

    free(buffer);
    PASS();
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
    ctx->renderer.draw_text = test_capture_text_clip;
    g_text_clip_first = 'm';

    static char message[128];
    memset(message, 'm', 100); /* 800px at 8px per character */
    message[100] = '\0';
    iui_dialog_state dialog = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = message,
                                                 .buttons = "OK"});
    g_text_clip[2] = 0;
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    iui_end_frame(ctx);

    float right = (800.f + IUI_DIALOG_MAX_WIDTH) * 0.5f - IUI_DIALOG_PADDING;
    ASSERT_TRUE(g_text_clip[2] > 0);
    ASSERT_TRUE(g_text_clip[2] <= (uint16_t) (right + 1.f));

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
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Confirm",
                                                 .message = "Are you sure?",
                                                 .buttons = "Cancel;OK"});

    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Dismissed by the application rather than a button click */
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog});
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                              .state = &dialog,
                                              .screen_w = 800.f,
                                              .screen_h = 600.f}),
              -1);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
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
    ASSERT_EQ(ctx->input_layer.layer_stack[0].id, layer2);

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

    for (int frame = 0; frame < 3; frame++) {
        test_mouse_pos(ctx, 160.f, 130.f);
        iui_begin_frame(ctx, 0.016f);

        /* Base content drawn before the sheet: blocked once the sheet has
         * registered its region in an earlier frame.
         */
        ASSERT_EQ(iui_pointer_in(ctx, widget), frame == 0);
        ASSERT_EQ(iui_get_component_state(ctx, widget, false),
                  frame == 0 ? IUI_STATE_HOVERED : IUI_STATE_DEFAULT);
        ASSERT_FALSE(iui_layer_blocks_point(ctx, (iui_vec2) {20.f, 20.f}));

        ASSERT_TRUE(iui_push_layer(ctx, &sheet));
        ASSERT_TRUE(iui_register_blocking_region(ctx, region));
        /* The sheet's own content is never blocked by its region */
        ASSERT_TRUE(iui_pointer_in(ctx, widget));
        ASSERT_EQ(iui_get_component_state(ctx, widget, false),
                  IUI_STATE_HOVERED);
        iui_remove_layer(ctx, sheet);
        iui_end_frame(ctx);
    }

    /* Once the sheet stops registering, its region expires after a frame */
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_pointer_in(ctx, widget));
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
    test_mouse_pos(ctx, 60.f, 60.f);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_end_window(ctx);

    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "test_modal"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    /* Widget outside modal should be blocked */
    iui_rect_t widget_bounds = {50, 50, 100, 30};
    ASSERT_FALSE(iui_pointer_in(ctx, widget_bounds));

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_TRUE(iui_pointer_in(ctx, widget_bounds));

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
    test_simulate_click(ctx, 150.f, 150.f);
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "m"});
    ASSERT_TRUE(iui_register_blocking_region(ctx, region));
    ASSERT_TRUE(ctx->modal.stack[0].pressed_inside);
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_EQ(ctx->input_layer.region_count[ctx->input_layer.current_buffer],
              0);
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Nested Overlay Tests */

#if defined(CONFIG_MODULE_INPUT)
static const char *g_nested_options[] = {"A", "B", "C", "D"};

/* One frame of a dropdown drawn inside a full-screen dialog */
static bool fullscreen_dropdown_frame(iui_context *ctx,
                                      iui_fullscreen_dialog_state *dialog,
                                      int *selected)
{
    bool changed = false;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = dialog,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f})) {
        iui_dropdown_options options = {
            .options = g_nested_options,
            .option_count = 4,
            .selected_index = selected,
        };
        changed = iui_dropdown(ctx, &options).changed;
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = dialog});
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
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});
    for (int i = 0; i < 2; i++)
        fullscreen_dropdown_frame(ctx, &dialog, &selected);

    /* The dialog lays its content out below the header */
    float field_x = IUI_FULLSCREEN_DIALOG_PADDING + 10.f;
    float field_y = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT +
                    IUI_FULLSCREEN_DIALOG_PADDING + 10.f;
    test_mouse_pos(ctx, field_x, field_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 3; i++)
        fullscreen_dropdown_frame(ctx, &dialog, &selected);

    /* Pick "C" from the menu that is still open three frames later */
    float option_y = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT +
                     IUI_FULLSCREEN_DIALOG_PADDING + IUI_DROPDOWN_HEIGHT +
                     2.5f * IUI_DROPDOWN_ITEM_HEIGHT;
    test_mouse_pos(ctx, field_x, option_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    ASSERT_TRUE(fullscreen_dropdown_frame(ctx, &dialog, &selected));
    ASSERT_EQ(selected, 2);
    ASSERT_TRUE(dialog.open);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Reopen, then press the dialog's close button: the dropdown on top takes
     * the click (closing itself) and the dialog stays open.
     */
    test_mouse_pos(ctx, field_x, field_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    test_mouse_pos(ctx, IUI_FULLSCREEN_DIALOG_PADDING + 24.f,
                   IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT * 0.5f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    ASSERT_TRUE(dialog.open);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Closing the dialog from the application releases everything */
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    fullscreen_dropdown_frame(ctx, &dialog, &selected);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_NAVIGATION)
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
    if (iui_overlay_begin(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                                 .state = sheet,
                                                 .screen_w = 800.f,
                                                 .screen_h = 600.f})) {
        iui_dropdown_options options = {
            .options = g_nested_options,
            .option_count = 4,
            .selected_index = selected,
        };
        iui_dropdown(ctx, &options);
        if (iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = menu})) {
            clicked = iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu},
                &(iui_overlay_item_t) {.text = "Item"});
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_MENU, .state = menu});
        }
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                               .state = sheet});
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
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                                 .state = &sheet});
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
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 600.f, .y = 300.f});
    for (int i = 0; i < 3; i++)
        ASSERT_FALSE(side_sheet_frame(ctx, &sheet, &menu, &selected));
    ASSERT_TRUE(menu.open);
    test_simulate_click(
        ctx, 610.f, 300.f + IUI_MENU_PADDING_V + IUI_MENU_ITEM_HEIGHT * 0.5f);
    ASSERT_TRUE(side_sheet_frame(ctx, &sheet, &menu, &selected));

    /* The sheet keeps its modal after the nested overlays go away */
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    side_sheet_frame(ctx, &sheet, &menu, &selected);
    ASSERT_TRUE(sheet.open);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}
#endif

/* Orphaned Modal Tests */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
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
        } else if (iui_button(ctx, &(iui_button_options) {
                                       .label = "Button",
                                       .alignment = IUI_ALIGN_LEFT})) {
            clicks++;
        }
        iui_end_window(ctx);
        iui_end_frame(ctx);
        if (frame == 2)
            ASSERT_TRUE(iui_overlay_is_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    }

    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    ASSERT_EQ(clicks, 1);
    free(buffer);
    PASS();
}
#endif

/* The documented guard `if (menu.open) iui_overlay_begin(...)` never calls the
 * menu again after iui_overlay_close(); its modal must still be released.
 */
static void test_guarded_menu_close_releases_modal(void)
{
    TEST(guarded_menu_close_releases_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    for (int frame = 0; frame < 4; frame++) {
        if (frame == 2)
            iui_overlay_close(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &menu});
        iui_begin_frame(ctx, 0.016f);
        if (menu.open && iui_overlay_begin(ctx, &(iui_overlay_opts_t) {
                                                    .kind = IUI_OVERLAY_MENU,
                                                    .state = &menu}))
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_MENU, .state = &menu});
        iui_end_frame(ctx);
        ASSERT_EQ(iui_overlay_is_open(
                      ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}),
                  frame < 2);
    }

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_PICKER) && defined(CONFIG_MODULE_SEARCH)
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
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = "Message",
                                                 .buttons = "OK"});
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &picker,
                                            .year = 2026,
                                            .month = 1,
                                            .day = 1});
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search});

    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog});
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                             .state = &picker,
                                             .screen_w = 800.f,
                                             .screen_h = 600.f});
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    iui_overlay_close(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                             .state = &picker});
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_begin_frame(ctx, 0.016f);
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                        .state = &search,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f,
                                        .placeholder = "Search"}))
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                               .state = &search});
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    iui_overlay_close(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                             .state = &search});
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "user"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}
#endif

/* User Modal Dismissal Tests */

/* One frame of an application that opens a user modal from a button. The modal
 * hosts a window; it closes when iui_overlay_dismissed() says so.
 */
static void user_modal_frame(iui_context *ctx, bool *open, iui_rect_t *btn)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    *btn = iui_get_layout_rect(ctx);
    if (iui_button(ctx, &(iui_button_options) {.label = "Open",
                                               .alignment = IUI_ALIGN_LEFT}))
        *open = true;
    iui_end_window(ctx);
    if (*open) {
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                      .id = "user_modal"});
        iui_begin_window(ctx, "Modal", 200, 200, 300, 200, 0);
        iui_text(ctx, IUI_ALIGN_LEFT, "Content");
        iui_end_window(ctx);
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
        if (iui_overlay_dismissed(ctx)) {
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
            *open = false;
        }
    }
    iui_end_frame(ctx);
}

#if defined(CONFIG_MODULE_BASIC)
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

    test_mouse_pos(ctx, btn.x + 5.f, btn.y + 5.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);

    /* A real click outside still dismisses it */
    test_mouse_pos(ctx, 50.f, 500.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_FALSE(open);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}
#endif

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

    test_mouse_pos(ctx, 350.f, 350.f); /* inside "Modal", no widget */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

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

    test_mouse_pos(ctx, 50.f, 500.f); /* outside "Modal" */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    user_modal_frame(ctx, &open, &btn);
    test_mouse_pos(ctx, 350.f, 350.f); /* inside "Modal", no widget */
    user_modal_frame(ctx, &open, &btn);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    user_modal_frame(ctx, &open, &btn);
    user_modal_frame(ctx, &open, &btn);
    ASSERT_TRUE(open);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}

/* A user modal that does not fit on the owner stack reports it, so the caller
 * can skip its content and its iui_overlay_end(); the scopes of the modals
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
        ASSERT_TRUE(iui_overlay_begin(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = name}));
    }
    ASSERT_EQ(ctx->modal.rendering, IUI_MODAL_STACK_DEPTH);
    ASSERT_FALSE(iui_overlay_begin(
        ctx,
        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "overflow"}));
    ASSERT_EQ(ctx->modal.rendering, IUI_MODAL_STACK_DEPTH);
    ASSERT_EQ(ctx->modal.depth, IUI_MODAL_STACK_DEPTH);
    for (int i = IUI_MODAL_STACK_DEPTH; i > 0; i--) {
        ASSERT_EQ(ctx->modal.rendering, i);
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    }
    ASSERT_EQ(ctx->modal.rendering, 0);
    ASSERT_FALSE(iui_overlay_begin(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "m0"}));
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = NULL}));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A built-in overlay that does not fit on a full owner stack draws nothing: its
 * begin reports false, so its content neither runs as part of the owner below
 * nor unbalances that owner's drawing scope.
 */
static void test_overlay_skips_content_on_full_stack(void)
{
    TEST(overlay_skips_content_on_full_stack);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    iui_bottom_sheet_state sheet = {
        .height = 200.f, .open = true, .modal = true, .anim_progress = 1.f};

    iui_begin_frame(ctx, 0.016f);
    char name[16];
    for (int i = 0; i < IUI_MODAL_STACK_DEPTH; i++) {
        snprintf(name, sizeof(name), "m%d", i);
        ASSERT_TRUE(iui_overlay_begin(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = name}));
    }
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    ASSERT_EQ(ctx->modal.rendering, IUI_MODAL_STACK_DEPTH);
    ASSERT_EQ(ctx->modal.depth, IUI_MODAL_STACK_DEPTH);
    for (int i = IUI_MODAL_STACK_DEPTH; i > 0; i--)
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_EQ(ctx->modal.rendering, 0);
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
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "a"}));
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                    .id = "b"})); /* nested in a */
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                    .id = "a"})); /* a again, inside b */
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_EQ(ctx->modal.depth, 0);
    ASSERT_EQ(ctx->modal.rendering, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER)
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
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});
    iui_scroll_state scroll = {.scroll_x = 30.f};

    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Test", 100, 100, 400, 300, 0);
        iui_scroll_begin(ctx, &scroll, 0.f, 100.f, NULL);
        ASSERT_TRUE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        float row_x = ctx->layout.x;
        iui_newline(ctx);
        ASSERT_NEAR(ctx->layout.x, row_x, 0.01f);
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog});
        ASSERT_TRUE(ctx->active_scroll == &scroll);
        iui_scroll_end(ctx, &scroll);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    free(buffer);
    PASS();
}
#endif

/* Overlay Action Blocking Tests */

#if defined(CONFIG_MODULE_CONTAINER)
/* Click a snackbar action at x on the bar's centre line, optionally with a user
 * modal open.
 *
 * Returns the snackbar iui_overlay_begin() result.
 */
static bool snackbar_click_at(iui_context *ctx, float x, bool with_modal)
{
    iui_snackbar_state bar = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &bar,
                                                 .message = "Saved",
                                                 .duration = 10.f,
                                                 .buttons = "Undo"});
    test_mouse_pos(ctx, x, 600.f - 16.f - 24.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    if (with_modal) {
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                      .id = "blocker"});
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    }
    bool clicked = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                    .state = &bar,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f});
    if (with_modal)
        iui_overlay_close(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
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
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                      .id = "blocker"});
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    }
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    iui_rect_t row = iui_get_layout_rect(ctx);
    float height = fmaxf(IUI_BANNER_MIN_HEIGHT,
                         ctx->font_height * 2 + IUI_BANNER_PADDING * 2);
    test_mouse_pos(ctx, x, row.y + height * 0.5f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    int result = iui_banner(ctx, &options);
    iui_end_window(ctx);
    if (with_modal)
        iui_overlay_close(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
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
    test_mouse_pos(ctx, x, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    if (with_modal) {
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                      .id = "blocker"});
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    }
    iui_begin_window(ctx, "Tip", 0, 0, 400, win_h, IUI_WINDOW_PINNED);
    bool clicked = iui_tooltip_rich(ctx, NULL, "Body", "Act");
    iui_end_window(ctx);
    if (with_modal)
        iui_overlay_close(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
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
        iui_overlay_open(ctx,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                .state = &bar,
                                                .message = "Saved",
                                                .duration = 10.f,
                                                .buttons = "Undo"});
        test_mouse_pos(ctx, 5.f, 5.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_FALSE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &bar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        iui_end_frame(ctx);
        test_mouse_pos(ctx, snackbar_x, 600.f - 16.f - 24.f);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_FALSE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &bar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        iui_end_frame(ctx);

        /* The release of a press elsewhere, delivered in the frame of a new
         * press on the action, does not click it before its own release
         */
        test_mouse_pos(ctx, 5.f, 5.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        iui_end_frame(ctx);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        test_mouse_pos(ctx, snackbar_x, 600.f - 16.f - 24.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_FALSE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &bar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        iui_end_frame(ctx);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &bar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        iui_end_frame(ctx);
    }

    /* The click is judged by where it was released, not by where the pointer
     * moved on to before the frame ran.
     */
    {
        float action_y = 600.f - 16.f - 24.f;
        iui_snackbar_state bar = {0};
        iui_overlay_open(ctx,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                .state = &bar,
                                                .message = "Saved",
                                                .duration = 10.f,
                                                .buttons = "Undo"});
        test_mouse_pos(ctx, snackbar_x, action_y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        iui_overlay_begin(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &bar,
                                                 .screen_w = 800.f,
                                                 .screen_h = 600.f});
        iui_end_frame(ctx);
        /* Released outside, then back over the action */
        test_mouse_pos(ctx, 5.f, 5.f);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        test_mouse_pos(ctx, snackbar_x, action_y);
        iui_begin_frame(ctx, 0.016f);
        bool outside = iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &bar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f});
        iui_end_frame(ctx);

        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 0.016f);
        iui_overlay_begin(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &bar,
                                                 .screen_w = 800.f,
                                                 .screen_h = 600.f});
        iui_end_frame(ctx);
        /* Released on the action, then away from it */
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        test_mouse_pos(ctx, 5.f, 5.f);
        iui_begin_frame(ctx, 0.016f);
        bool inside = iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                        .state = &bar,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f});
        iui_end_frame(ctx);
        ASSERT_FALSE(outside);
        ASSERT_TRUE(inside);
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
#endif

#if defined(CONFIG_MODULE_BASIC)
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
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});
    bool clicked = false;
    for (int frame = 0; frame < 3; frame++) {
        if (frame == 2) {
            /* First content row, left aligned below the 56dp header */
            test_mouse_pos(ctx, IUI_FULLSCREEN_DIALOG_PADDING + 10.f,
                           IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT +
                               IUI_FULLSCREEN_DIALOG_PADDING + 12.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {
                                       .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = &dialog,
                                       .screen_w = 800.f,
                                       .screen_h = 600.f})) {
            int texts = g_draw_text_calls;
            clicked = iui_button(
                ctx, &(iui_button_options) {.label = "Content",
                                            .alignment = IUI_ALIGN_LEFT});
            ASSERT_TRUE(g_draw_text_calls > texts);
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                     .state = &dialog});
        }
        ASSERT_NULL(ctx->current_window);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(clicked);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_rect_t before = iui_get_layout_rect(ctx);
    iui_rect_t window = iui_get_window_rect(ctx);
    int clip_depth = ctx->clip.depth;
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f})) {
        iui_text(ctx, IUI_ALIGN_LEFT, "row");
        iui_newline(ctx);
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog});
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
#endif

#if defined(CONFIG_MODULE_CONTAINER)
/* Draw a button row and a rich tooltip anchored to it */
static bool rich_tooltip_frame(iui_context *ctx)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, 0);
    iui_button(ctx, &(iui_button_options) {.label = "Anchor",
                                           .alignment = IUI_ALIGN_LEFT});
    bool clicked = iui_tooltip_rich(ctx, "Title", "Body", "Undo");
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* The pointer leaves the anchor to reach the action below it: the tooltip must
 * stay open so the action can be pressed and released.
 */
static void test_rich_tooltip_action_reachable(void)
{
    TEST(rich_tooltip_action_reachable);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    /* Hover the anchor row to show the tooltip */
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, 0);
    iui_rect_t row = iui_get_layout_rect(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_pos(ctx, row.x + 10.f, row.y + 5.f);
    g_text_log_count = 0;
    ASSERT_FALSE(rich_tooltip_frame(ctx));
    const test_text_entry *action = test_find_logged_text("Undo");
    ASSERT_NOT_NULL(action);
    float action_x = action->x, action_y = action->y;
    ASSERT_TRUE(action_y > row.y + row.height);

    /* Move through the gap onto the action, then press and release */
    test_mouse_pos(ctx, action_x + 4.f, row.y + row.height + 2.f);
    ASSERT_FALSE(rich_tooltip_frame(ctx));
    test_mouse_pos(ctx, action_x + 4.f, action_y + 4.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_FALSE(rich_tooltip_frame(ctx));
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_TRUE(rich_tooltip_frame(ctx));

    /* Leaving both anchor and tooltip closes it */
    test_mouse_pos(ctx, 390.f, 390.f);
    g_text_log_count = 0;
    rich_tooltip_frame(ctx);
    ASSERT_NULL(test_find_logged_text("Undo"));

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_PICKER)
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
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &picker,
                                            .hour = 9,
                                            .minute = 30,
                                            .use_24h = true});
    for (int frame = 0; frame < 3; frame++) {
        if (frame == 2) {
            float angle = (float) (pos - 3) * (2.f * IUI_PI / 12.f);
            test_mouse_pos(ctx, g_dial_cx + radius * cosf(angle),
                           g_dial_cy + radius * sinf(angle));
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                        .state = &picker,
                                        .screen_w = 800.f,
                                        .screen_h = 800.f});
        iui_end_frame(ctx);
    }
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 0.f, 0.f);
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
#endif

/* Overlay Click Consumption Tests
 *
 * A control on an overlay that closes it (dialog button, picker Cancel/OK,
 * search view back, ...) acts on the press. The overlay drops its modal in that
 * same call, so a widget drawn later in the frame underneath the pointer is no
 * longer blocked: only iui_consume_left_click() keeps the press, and the
 * release that follows it, from reaching that widget.
 */

#define OVERLAY_SW 800.f
#define OVERLAY_SH 600.f

/* Where overlay_settle() last saw its label drawn */
#if defined(CONFIG_MODULE_BASIC) || defined(CONFIG_MODULE_CONTAINER)
static float g_find_x, g_find_y;
static bool g_found;
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Draw a pinned window placed so its first button covers (x, y), and report
 * whether that button was clicked. Each @name keeps its first placement.
 */
static bool under_button(iui_context *ctx, const char *name, float x, float y)
{
    /* iui_begin_window() starts rows two paddings in and one title row plus two
     * paddings down; aim 8px into the button.
     */
    float ox = ctx->padding * 2.f + 8.f;
    float oy = ctx->padding * 2.f + ctx->row_height + 8.f;
    iui_begin_window(ctx, name, x - ox, y - oy, 240, 120, IUI_WINDOW_PINNED);
    bool clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Underneath",
                                               .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    return clicked;
}
#endif

/* Draws one overlay for a frame and returns its per-call result */
typedef int (*overlay_draw_fn)(iui_context *ctx, void *state);

/* What one frame of an overlay plus a button underneath observed */
typedef struct {
    int result;         /* overlay_draw_fn result */
    uint8_t pressed;    /* left edges left after the overlay drew */
    uint8_t released;   /* ... */
    uint8_t held;       /* ... */
    bool under_clicked; /* the button drawn later underneath fired */
    bool modal_after;   /* a modal is still open after the frame */
} overlay_obs;

#if defined(CONFIG_MODULE_BASIC)
static overlay_obs overlay_frame(iui_context *ctx,
                                 overlay_draw_fn draw,
                                 void *state,
                                 const char *under,
                                 float x,
                                 float y)
{
    overlay_obs o = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    o.result = draw(ctx, state);
    o.pressed = ctx->mouse_pressed & IUI_MOUSE_LEFT;
    o.released = ctx->mouse_released & IUI_MOUSE_LEFT;
    o.held = ctx->mouse_held & IUI_MOUSE_LEFT;
    o.under_clicked = under_button(ctx, under, x, y);
    iui_end_frame(ctx);
    o.modal_after = iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    return o;
}
#endif

/* Results of clicking (x, y) on an open overlay */
typedef struct {
    overlay_obs press;   /* frame carrying the press (and batched release) */
    overlay_obs release; /* next frame, carrying the deferred release */
    overlay_obs control; /* a fresh click at the same spot afterwards */
} overlay_click;

#if defined(CONFIG_MODULE_BASIC)
/* Click (x, y) on an overlay that has passed its open-protection frame. With
 * @deferred the release arrives in the frame after the press. A final click at
 * the same spot checks that the button underneath does work once the overlay is
 * gone, so a quiet button proves consumption, not bad geometry.
 */
static overlay_click overlay_click_at(iui_context *ctx,
                                      overlay_draw_fn draw,
                                      void *state,
                                      const char *under,
                                      float x,
                                      float y,
                                      bool deferred)
{
    overlay_click c;

    /* Each click is on its own "under" window: forget the earlier ones, so the
     * windows table (IUI_MAX_WINDOWS may be 2) never fills
     */
    ctx->num_windows = 0;
    test_mouse_pos(ctx, x, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, deferred ? 0 : IUI_MOUSE_LEFT);
    c.press = overlay_frame(ctx, draw, state, under, x, y);
    if (deferred)
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    c.release = overlay_frame(ctx, draw, state, under, x, y);
    test_simulate_click(ctx, x, y);
    c.control = overlay_frame(ctx, draw, state, under, x, y);
    return c;
}
#endif

/* Common checks on an overlay_click whose press closed the overlay */
#define ASSERT_CLICK_CONSUMED(c)                  \
    do {                                          \
        ASSERT_EQ((c).press.pressed, 0);          \
        ASSERT_EQ((c).press.released, 0);         \
        ASSERT_EQ((c).press.held, 0);             \
        ASSERT_FALSE((c).press.under_clicked);    \
        ASSERT_FALSE((c).press.modal_after);      \
        ASSERT_EQ((c).release.released, 0);       \
        ASSERT_FALSE((c).release.under_clicked);  \
        ASSERT_FALSE(ctx->suppress_left_release); \
        ASSERT_TRUE((c).control.under_clicked);   \
    } while (0)

#if defined(CONFIG_MODULE_BASIC) || defined(CONFIG_MODULE_CONTAINER)
/* Draw the overlay for two quiet frames (past its open protection) with the
 * text locator active, and leave the label's position in g_find_x/y.
 */
static void overlay_settle(iui_context *ctx,
                           overlay_draw_fn draw,
                           void *state,
                           const char *label)
{
    void (*saved)(float, float, const char *, uint32_t, void *) =
        ctx->renderer.draw_text;
    ctx->renderer.draw_text = test_log_draw_text;
    g_found = false;
    test_mouse_pos(ctx, -100.f, -100.f);
    for (int i = 0; i < 2; i++) {
        g_text_log_count = 0;
        iui_begin_frame(ctx, 1.f / 60.f);
        draw(ctx, state);
        iui_end_frame(ctx);
        const test_text_entry *e = test_find_logged_text(label);
        if (e) {
            g_find_x = e->x, g_find_y = e->y;
            g_found = true;
        }
    }
    ctx->renderer.draw_text = saved;
}

static int draw_dialog(iui_context *ctx, void *state)
{
    return iui_overlay_begin(ctx,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                    .state = state,
                                                    .screen_w = OVERLAY_SW,
                                                    .screen_h = OVERLAY_SH});
}
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Dialog buttons close the dialog on press and consume the click, with the
 * release batched or delivered a frame later.
 */
static void test_dialog_button_consumes_click(void)
{
    TEST(dialog_button_consumes_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static const char *labels[] = {"Cancel", "OK"};
    for (int i = 0; i < 4; i++) {
        int button = i & 1;
        bool deferred = i >= 2;
        iui_dialog_state dialog = {0};
        iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = &dialog,
                                                     .title = "Title",
                                                     .message = "Message",
                                                     .buttons = "Cancel;OK"});
        overlay_settle(ctx, draw_dialog, &dialog, labels[button]);
        ASSERT_TRUE(g_found);
        ASSERT_TRUE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

        char name[16];
        snprintf(name, sizeof(name), "Under%d", i);
        overlay_click c =
            overlay_click_at(ctx, draw_dialog, &dialog, name, g_find_x + 2.f,
                             g_find_y + ctx->font_height * 0.5f, deferred);
        ASSERT_EQ(c.press.result, button);
        ASSERT_EQ(dialog.selected_button, button);
        ASSERT_FALSE(dialog.open);
        ASSERT_EQ(c.release.result, -1);
        ASSERT_CLICK_CONSUMED(c);
    }

    free(buffer);
    PASS();
}

/* Full-screen dialog: the close button closes it; an action handler that closes
 * it behaves the same way.
 */
static int draw_fullscreen(iui_context *ctx, void *state)
{
    iui_fullscreen_dialog_state *dialog = state;
    int result = 0;
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = dialog,
                                        .screen_w = OVERLAY_SW,
                                        .screen_h = OVERLAY_SH})) {
        if (iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = dialog},
                &(iui_overlay_item_t) {.text = "Save"})) {
            result = 1;
            iui_overlay_close(ctx, &(iui_overlay_opts_t) {
                                       .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = dialog});
        }
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = dialog});
    }
    return result;
}

static void test_fullscreen_dialog_consumes_click(void)
{
    TEST(fullscreen_dialog_consumes_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    for (int i = 0; i < 4; i++) {
        bool action = i & 1, deferred = i >= 2;
        iui_fullscreen_dialog_state dialog = {0};
        iui_overlay_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog,
                                        .title = "Edit"});
        overlay_settle(ctx, draw_fullscreen, &dialog, "Save");
        ASSERT_TRUE(g_found);
        ASSERT_TRUE(dialog.open);

        float x = IUI_FULLSCREEN_DIALOG_PADDING + 24.f;
        float y = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT * 0.5f;
        if (action)
            x = g_find_x + 2.f, y = g_find_y + ctx->font_height * 0.5f;

        char name[16];
        snprintf(name, sizeof(name), "Under%d", i);
        overlay_click c = overlay_click_at(ctx, draw_fullscreen, &dialog, name,
                                           x, y, deferred);
        ASSERT_EQ(c.press.result, action ? 1 : 0);
        ASSERT_FALSE(dialog.open);
        ASSERT_CLICK_CONSUMED(c);
    }

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_PICKER)
static int draw_date_picker(iui_context *ctx, void *state)
{
    return iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                    .state = state,
                                    .screen_w = OVERLAY_SW,
                                    .screen_h = OVERLAY_SH});
}

static int draw_time_picker(iui_context *ctx, void *state)
{
    return iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                    .state = state,
                                    .screen_w = OVERLAY_SW,
                                    .screen_h = OVERLAY_SH});
}

/* Picker Cancel and OK close the picker on press and consume the click */
static void test_pickers_consume_confirm_click(void)
{
    TEST(pickers_consume_confirm_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static const char *labels[] = {"Cancel", "OK"};
    int under = 0;
    for (int i = 0; i < 8; i++) {
        bool ok = i & 1, deferred = i & 2, time = i & 4;
        iui_date_picker_state date = {0};
        iui_time_picker_state clock = {0};
        void *state = time ? (void *) &clock : (void *) &date;
        overlay_draw_fn draw = time ? draw_time_picker : draw_date_picker;
        if (time)
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &clock,
                                            .hour = 10,
                                            .minute = 15,
                                            .use_24h = false});
        else
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &date,
                                            .year = 2026,
                                            .month = 3,
                                            .day = 14});

        overlay_settle(ctx, draw, state, labels[ok]);
        ASSERT_TRUE(g_found);

        char name[16];
        snprintf(name, sizeof(name), "Under%d", under++);
        overlay_click c =
            overlay_click_at(ctx, draw, state, name, g_find_x + 2.f,
                             g_find_y + ctx->font_height * 0.5f, deferred);
        ASSERT_EQ(c.press.result, ok ? 1 : 0);
        if (time) {
            ASSERT_FALSE(clock.open);
            ASSERT_EQ(clock.confirmed, ok);
        } else {
            ASSERT_FALSE(date.open);
            ASSERT_EQ(date.confirmed, ok);
            ASSERT_EQ(date.day, 14);
        }
        ASSERT_CLICK_CONSUMED(c);
    }

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_SEARCH)
/* Search view: the back arrow closes it, and so does a suggestion handler */
static int draw_search_view(iui_context *ctx, void *state)
{
    iui_search_view_state *search = state;
    int result = 0;
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                        .state = search,
                                        .screen_w = OVERLAY_SW,
                                        .screen_h = OVERLAY_SH,
                                        .placeholder = "Find"})) {
        if (iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                       .state = search},
                &(iui_overlay_item_t) {.leading_icon = "history",
                                       .text = "Apple"})) {
            result = 1;
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = search});
        }
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                               .state = search});
    }
    return result;
}

static void test_search_view_consumes_click(void)
{
    TEST(search_view_consumes_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    for (int i = 0; i < 4; i++) {
        bool suggestion = i & 1, deferred = i >= 2;
        iui_search_view_state search = {0};
        iui_overlay_open(ctx,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                                .state = &search});
        overlay_settle(ctx, draw_search_view, &search, "Apple");
        ASSERT_TRUE(g_found);

        float x = IUI_SEARCH_VIEW_PADDING + 24.f;
        float y = IUI_SEARCH_VIEW_HEADER_HEIGHT * 0.5f;
        if (suggestion)
            x = g_find_x + 2.f, y = g_find_y + ctx->font_height * 0.5f;

        char name[16];
        snprintf(name, sizeof(name), "Under%d", i);
        overlay_click c = overlay_click_at(ctx, draw_search_view, &search, name,
                                           x, y, deferred);
        ASSERT_EQ(c.press.result, suggestion ? 1 : 0);
        ASSERT_FALSE(search.open);
        ASSERT_CLICK_CONSUMED(c);
    }

    free(buffer);
    PASS();
}
#endif

/* Drag Cancellation Tests
 *
 * Window moves, window resizes and scrollbar drags end on the left release.
 * iui_consume_left_click() hides that release, so it must end them itself:
 * otherwise the drag stays armed and follows the pointer on the next, unrelated
 * press anywhere on screen.
 */

#define DRAG_VIEW_W 160.f
#define DRAG_VIEW_H 100.f

#if defined(CONFIG_MODULE_CONTAINER)
/* A resizable window at (x, y) holding a scroll region with tall content.
 * Returns the window's content origin (its first layout row).
 */
static iui_vec2 drag_window(iui_context *ctx,
                            const char *name,
                            float x,
                            float y,
                            iui_scroll_state *scroll)
{
    iui_begin_window(ctx, name, x, y, 220, 200, IUI_WINDOW_RESIZABLE);
    iui_rect_t row = iui_get_layout_rect(ctx);
    iui_scroll_begin(ctx, scroll, DRAG_VIEW_W, DRAG_VIEW_H, NULL);
    for (int i = 0; i < 20; i++)
        iui_newline(ctx);
    iui_scroll_end(ctx, scroll);
    iui_end_window(ctx);
    return (iui_vec2) {row.x, row.y};
}
#endif

/* Window position for which the point (x, y) hits a given part of it */
typedef enum {
    DRAG_TITLE,
    DRAG_RESIZE,
    DRAG_THUMB,
} drag_part;

#if defined(CONFIG_MODULE_CONTAINER)
static iui_vec2 drag_window_pos(const iui_context *ctx,
                                drag_part part,
                                float x,
                                float y)
{
    float ox = ctx->padding * 2.f, oy = ctx->padding * 2.f + ctx->row_height;
    switch (part) {
    case DRAG_TITLE:
        return (iui_vec2) {x - 60.f, y - ctx->padding - ctx->row_height * .5f};
    case DRAG_RESIZE:
        return (iui_vec2) {x - 220.f + ctx->corner * .5f,
                           y - 200.f + ctx->corner * .5f};
    case DRAG_THUMB:
    default:
        return (iui_vec2) {x + IUI_SCROLLBAR_W * .5f - DRAG_VIEW_W - ox,
                           y - 5.f - oy};
    }
}

/* Press at (x, y) in one frame that draws the window and then calls
 * iui_consume_left_click() (standing in for an overlay control on top). Then
 * press far from the window, below and right of it, hold, and move down-left: a
 * drag still armed would move, grow or scroll the window.
 */
static void drag_then_consume(iui_context *ctx,
                              const char *name,
                              iui_vec2 pos,
                              float x,
                              float y,
                              iui_scroll_state *scroll,
                              bool *drag_started,
                              bool *drag_ended)
{
    test_mouse_pos(ctx, x, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.f / 60.f);
    drag_window(ctx, name, pos.x, pos.y, scroll);
    *drag_started =
        ctx->dragging_window || ctx->resizing_window || ctx->scroll_dragging;
    iui_consume_left_click(ctx);
    *drag_ended =
        !ctx->dragging_window && !ctx->resizing_window && !ctx->scroll_dragging;
    iui_end_frame(ctx);

    /* The consumed release arrives, then an unrelated press-drag elsewhere */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.f / 60.f);
    drag_window(ctx, name, pos.x, pos.y, scroll);
    iui_end_frame(ctx);
    test_mouse_pos(ctx, 780.f, 560.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    for (int i = 1; i <= 2; i++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        drag_window(ctx, name, pos.x, pos.y, scroll);
        iui_end_frame(ctx);
        test_mouse_pos(ctx, 780.f - 40.f * i, 560.f + 10.f * i);
    }
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.f / 60.f);
    drag_window(ctx, name, pos.x, pos.y, scroll);
    iui_end_frame(ctx);
}

/* A window drag, a window resize and a scrollbar drag each start on the press,
 * and iui_consume_left_click() in the same frame ends them: the next press-drag
 * elsewhere moves, resizes and scrolls nothing.
 */
static void test_consume_left_click_ends_drags(void)
{
    TEST(consume_left_click_ends_drags);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static const char *names[] = {"DragTitle", "DragResize", "DragThumb"};
    const float x = 400.f, y = 300.f;
    for (int part = DRAG_TITLE; part <= DRAG_THUMB; part++) {
        iui_scroll_state scroll = {0};
        ctx->num_windows =
            0; /* one window per part, IUI_MAX_WINDOWS may be 2 */
        iui_vec2 pos = drag_window_pos(ctx, part, x, y);

        /* Settle: the scroll region learns its content height */
        test_mouse_pos(ctx, 780.f, 20.f);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_vec2 origin = drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        iui_end_frame(ctx);
        ASSERT_TRUE(scroll.content_h > DRAG_VIEW_H);

        bool started = false, ended = false;
        drag_then_consume(ctx, names[part], pos, x, y, &scroll, &started,
                          &ended);
        ASSERT_TRUE(started);
        ASSERT_TRUE(ended);
        ASSERT_FALSE(ctx->suppress_left_release);

        iui_begin_frame(ctx, 1.f / 60.f);
        iui_vec2 now = drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        iui_window *w = ctx->windows + ctx->num_windows - 1;
        iui_end_frame(ctx);
        ASSERT_EQ(now.x, origin.x);
        ASSERT_EQ(now.y, origin.y);
        ASSERT_EQ(w->width, 220.f);
        ASSERT_EQ(w->height, 200.f);
        ASSERT_EQ(scroll.scroll_y, 0.f);
    }

    free(buffer);
    PASS();
}

/* A window move, a window resize and a scrollbar drag grab where they were
 * pressed: motion delivered with the press already moves, grows or scrolls.
 */
static void test_drags_from_press_point(void)
{
    TEST(drags_from_press_point);
    void *buffer = malloc(iui_min_memory_size());
    static const char *names[] = {"FromTitle", "FromResize", "FromThumb"};
    const float x = 400.f, y = 300.f;
    for (int part = DRAG_TITLE; part <= DRAG_THUMB; part++) {
        iui_context *ctx = create_test_context(buffer, false);
        ASSERT_NOT_NULL(ctx);
        iui_scroll_state scroll = {0};
        iui_vec2 pos = drag_window_pos(ctx, part, x, y);
        test_mouse_pos(ctx, 780.f, 20.f);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_vec2 origin = drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        iui_end_frame(ctx);

        /* Pressed, then moved by (30, 20) before the frame */
        test_mouse_pos(ctx, x, y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        test_mouse_pos(ctx, x + 30.f, y + 20.f);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_vec2 now = drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        iui_window *w = ctx->windows + ctx->num_windows - 1;
        iui_end_frame(ctx);

        if (part == DRAG_TITLE) {
            ASSERT_NEAR(now.x, origin.x + 30.f, 0.01f);
            ASSERT_NEAR(now.y, origin.y + 20.f, 0.01f);
        } else if (part == DRAG_RESIZE) {
            ASSERT_NEAR(w->width, 250.f, 0.01f);
            ASSERT_NEAR(w->height, 220.f, 0.01f);
        } else {
            ASSERT_TRUE(scroll.scroll_y > 0.f);
        }
    }
    free(buffer);
    PASS();
}

/* Same as above through an overlay: a window under a dialog's OK button starts
 * a drag on the press (windows do not check the modal), and the dialog, drawn
 * after it, consumes the press. Whether or not the drag starts, the window must
 * not follow a later press-drag elsewhere.
 */
static void test_dialog_click_ends_window_drag(void)
{
    TEST(dialog_click_ends_window_drag);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_dialog_state dialog = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = "Message",
                                                 .buttons = "OK"});
    overlay_settle(ctx, draw_dialog, &dialog, "OK");
    ASSERT_TRUE(g_found);
    float x = g_find_x + 2.f, y = g_find_y + ctx->font_height * 0.5f;

    for (int part = DRAG_TITLE; part <= DRAG_THUMB; part++) {
        static const char *names[] = {"DlgTitle", "DlgResize", "DlgThumb"};
        iui_scroll_state scroll = {0};
        ctx->num_windows =
            0; /* one window per part, IUI_MAX_WINDOWS may be 2 */
        iui_vec2 pos = drag_window_pos(ctx, part, x, y);
        if (part > DRAG_TITLE)
            iui_overlay_open(ctx,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                    .state = &dialog,
                                                    .title = "Title",
                                                    .message = "Message",
                                                    .buttons = "OK"});

        test_mouse_pos(ctx, 780.f, 20.f);
        iui_vec2 origin = {0};
        for (int i = 0; i < 2; i++) {
            iui_begin_frame(ctx, 1.f / 60.f);
            origin = drag_window(ctx, names[part], pos.x, pos.y, &scroll);
            iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = &dialog,
                                                     .screen_w = OVERLAY_SW,
                                                     .screen_h = OVERLAY_SH});
            iui_end_frame(ctx);
        }

        test_mouse_pos(ctx, x, y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 1.f / 60.f);
        drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        ASSERT_EQ(iui_overlay_begin(
                      ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = OVERLAY_SW,
                                                  .screen_h = OVERLAY_SH}),
                  0);
        iui_end_frame(ctx);
        ASSERT_FALSE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

        /* Release (consumed), then press-drag in empty space below */
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 1.f / 60.f);
        drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        iui_end_frame(ctx);
        test_mouse_pos(ctx, 780.f, 560.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        for (int i = 1; i <= 3; i++) {
            iui_begin_frame(ctx, 1.f / 60.f);
            drag_window(ctx, names[part], pos.x, pos.y, &scroll);
            iui_end_frame(ctx);
            test_mouse_pos(ctx, 780.f - 40.f * i, 560.f + 10.f * i);
        }

        iui_begin_frame(ctx, 1.f / 60.f);
        iui_vec2 now = drag_window(ctx, names[part], pos.x, pos.y, &scroll);
        iui_window *w = ctx->windows + ctx->num_windows - 1;
        iui_end_frame(ctx);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        ASSERT_EQ(now.x, origin.x);
        ASSERT_EQ(now.y, origin.y);
        ASSERT_EQ(w->width, 220.f);
        ASSERT_EQ(w->height, 200.f);
        ASSERT_EQ(scroll.scroll_y, 0.f);
    }

    free(buffer);
    PASS();
}

/* One frame of a background window (drawn outside the modal) and an open
 * dialog.
 *
 * Returns the window's content origin.
 */
static iui_vec2 blocked_window_frame(iui_context *ctx,
                                     iui_dialog_state *dialog,
                                     iui_scroll_state *scroll)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_vec2 origin = drag_window(ctx, "Background", 20.f, 20.f, scroll);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = dialog,
                                                  .screen_w = OVERLAY_SW,
                                                  .screen_h = OVERLAY_SH});
    iui_end_frame(ctx);
    return origin;
}

/* An open modal blocks windows and scroll regions outside it: no move or resize
 * from a press on a background window's title bar or resize handle, and no
 * scrollbar drag or wheel scrolling of its scroll region.
 */
static void test_modal_blocks_window_drag_and_scroll(void)
{
    TEST(modal_blocks_window_drag_and_scroll);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_dialog_state dialog = {0};
    iui_scroll_state scroll = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = "Message",
                                                 .buttons = "OK"});
    test_mouse_pos(ctx, 790.f, 590.f);
    iui_vec2 origin = blocked_window_frame(ctx, &dialog, &scroll);
    blocked_window_frame(ctx, &dialog, &scroll);
    ASSERT_TRUE(scroll.content_h > DRAG_VIEW_H);

    /* Press-drag on the window title */
    test_mouse_pos(ctx, 80.f, 20.f + ctx->padding + 4.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    blocked_window_frame(ctx, &dialog, &scroll);
    test_mouse_pos(ctx, 120.f, 80.f);
    blocked_window_frame(ctx, &dialog, &scroll);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_vec2 now = blocked_window_frame(ctx, &dialog, &scroll);
    ASSERT_TRUE(dialog.open);
    ASSERT_EQ(now.x, origin.x);
    ASSERT_EQ(now.y, origin.y);

    /* Wheel over the scroll region */
    test_mouse_pos(ctx, origin.x + 20.f, origin.y + 20.f);
    test_scroll(ctx, 0.f, -40.f);
    blocked_window_frame(ctx, &dialog, &scroll);
    ASSERT_EQ(scroll.scroll_y, 0.f);

    /* Press-drag on the scrollbar thumb */
    test_mouse_pos(ctx, origin.x + DRAG_VIEW_W - 2.f, origin.y + 5.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    blocked_window_frame(ctx, &dialog, &scroll);
    test_mouse_pos(ctx, origin.x + DRAG_VIEW_W - 2.f, origin.y + 80.f);
    blocked_window_frame(ctx, &dialog, &scroll);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    blocked_window_frame(ctx, &dialog, &scroll);
    ASSERT_EQ(scroll.scroll_y, 0.f);
    ASSERT_TRUE(dialog.open);

    free(buffer);
    PASS();
}
#endif

/* One frame of the drag window, a window with a slider, and the dialog when
 * open (drawn last, as an overlay opened by application code would be).
 */
typedef struct {
    iui_scroll_state scroll;
    iui_dialog_state dialog;
    float value;
    iui_rect_t slider_row;
    iui_vec2 origin; /* drag window's content origin */
} drag_app;

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
static void drag_app_frame(iui_context *ctx, drag_app *app)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    app->origin = drag_window(ctx, "Background", 20.f, 20.f, &app->scroll);
    iui_begin_window(ctx, "Slider", 300, 300, 300, 150, IUI_WINDOW_PINNED);
    app->slider_row = iui_get_layout_rect(ctx);
    iui_slider(ctx, &app->value, 0.f, 100.f, 1.f, NULL);
    iui_end_window(ctx);
    if (app->dialog.open)
        iui_overlay_begin(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &app->dialog,
                                                 .screen_w = OVERLAY_SW,
                                                 .screen_h = OVERLAY_SH});
    iui_end_frame(ctx);
}

/* A drag already under way when a modal opens (the application shows a dialog
 * while the button is held) stops: moving the pointer no longer moves or
 * resizes the window, scrolls the region, or changes the slider.
 */
static void test_modal_stops_drag_in_progress(void)
{
    TEST(modal_stops_drag_in_progress);
    void *buffer = malloc(iui_min_memory_size());

    for (int part = 0; part < 4; part++) {
        iui_context *ctx = create_test_context(buffer, false);
        ASSERT_NOT_NULL(ctx);
        drag_app app = {.value = 50.f};
        test_mouse_pos(ctx, 790.f, 590.f);
        drag_app_frame(ctx, &app);
        drag_app_frame(ctx, &app);
        iui_window *w = NULL;
        for (int i = 0; i < IUI_MAX_WINDOWS; i++) {
            if (ctx->windows[i].id == iui_hash_str("Background"))
                w = &ctx->windows[i];
        }
        ASSERT_NOT_NULL(w);

        iui_vec2 at;
        float dx = 10.f, dy = 10.f;
        if (part == 0) { /* title bar */
            at = (iui_vec2) {80.f, 20.f + ctx->padding + 4.f};
        } else if (part == 1) { /* resize handle */
            at = (iui_vec2) {w->pos.x + w->width - ctx->corner * 0.5f,
                             w->pos.y + w->height - ctx->corner * 0.5f};
        } else if (part == 2) { /* scrollbar thumb */
            at = (iui_vec2) {app.origin.x + DRAG_VIEW_W - 2.f,
                             app.origin.y + 5.f};
            dx = 0.f;
        } else { /* slider thumb at 50 */
            at = (iui_vec2) {app.slider_row.x + app.slider_row.width * 0.5f,
                             app.slider_row.y + app.slider_row.height * 0.5f};
            dy = 0.f;
        }

        /* Start the drag and check that it follows the pointer */
        test_mouse_pos(ctx, at.x, at.y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        drag_app_frame(ctx, &app);
        test_mouse_pos(ctx, at.x + dx, at.y + dy);
        drag_app_frame(ctx, &app);
        iui_vec2 pos = w->pos;
        float width = w->width, scroll_y = app.scroll.scroll_y;
        float value = app.value;
        bool moved = part == 0   ? pos.x != 20.f
                     : part == 1 ? width != 220.f
                     : part == 2 ? scroll_y > 0.f
                                 : value != 50.f;
        ASSERT_TRUE(moved);

        /* A dialog opens while the button is held */
        iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = &app.dialog,
                                                     .title = "Title",
                                                     .message = "Message",
                                                     .buttons = "OK"});
        drag_app_frame(ctx, &app);
        pos = w->pos;
        width = w->width;
        scroll_y = app.scroll.scroll_y;
        value = app.value;
        test_mouse_pos(ctx, at.x + 3.f * dx, at.y + 3.f * dy);
        drag_app_frame(ctx, &app);
        drag_app_frame(ctx, &app);
        ASSERT_TRUE(app.dialog.open);
        ASSERT_EQ(w->pos.x, pos.x);
        ASSERT_EQ(w->pos.y, pos.y);
        ASSERT_EQ(w->width, width);
        ASSERT_EQ(app.scroll.scroll_y, scroll_y);
        ASSERT_EQ(app.value, value);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        drag_app_frame(ctx, &app);
    }

    free(buffer);
    PASS();
}
#endif

/* Overlay Nesting Tests */

#if defined(CONFIG_MODULE_BASIC)
/* Step one frame of an overlay draw function with no new input */
static int overlay_step(iui_context *ctx, overlay_draw_fn draw, void *state)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    int result = draw(ctx, state);
    iui_end_frame(ctx);
    return result;
}

/* Click the text @label located by overlay_settle() and step one frame */
static int overlay_click_label(iui_context *ctx,
                               overlay_draw_fn draw,
                               void *state,
                               const char *label)
{
    overlay_settle(ctx, draw, state, label);
    if (!g_found)
        return -100;
    test_simulate_click(ctx, g_find_x + 2.f,
                        g_find_y + ctx->font_height * 0.5f);
    return overlay_step(ctx, draw, state);
}
#endif

/* A full-screen dialog with a "Save" header action and a "More" button that
 * opens a menu inside its content.
 */
typedef struct {
    iui_fullscreen_dialog_state dialog;
    iui_menu_state menu;
    int saves, picks;
} fs_menu_app;

#if defined(CONFIG_MODULE_BASIC)
static int draw_fs_menu(iui_context *ctx, void *state)
{
    fs_menu_app *app = state;
    if (!iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &app->dialog,
                                        .screen_w = OVERLAY_SW,
                                        .screen_h = OVERLAY_SH}))
        return 0;
    if (iui_overlay_item(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                   .state = &app->dialog},
            &(iui_overlay_item_t) {.text = "Save"}))
        app->saves++;
    if (iui_button(ctx, &(iui_button_options) {.label = "More",
                                               .alignment = IUI_ALIGN_LEFT}))
        iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &app->menu,
                                                     .x = 300.f,
                                                     .y = 200.f});
    if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = &app->menu})) {
        if (iui_overlay_item(ctx,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &app->menu},
                             &(iui_overlay_item_t) {.text = "Rename"})) {
            app->picks++;
            iui_overlay_close(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &app->menu});
        }
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &app->menu});
    }
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &app->dialog});
    return 0;
}

/* A menu opened inside a full-screen dialog nests above it: it blocks the
 * dialog's own header action, an outside press closes only the menu (and does
 * not reach the action under it), and once the menu is gone the dialog takes
 * input again.
 */
static void test_menu_inside_fullscreen_dialog(void)
{
    TEST(menu_inside_fullscreen_dialog);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    fs_menu_app app = {0};
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &app.dialog,
                                    .title = "Edit"});
    overlay_click_label(ctx, draw_fs_menu, &app, "More");
    ASSERT_TRUE(app.menu.open);
    overlay_step(ctx, draw_fs_menu, &app);
    ASSERT_TRUE(app.menu.open);
    ASSERT_EQ(ctx->modal.depth, 2);
    ASSERT_TRUE(ctx->modal.stack[0].owner == &app.dialog);
    ASSERT_TRUE(ctx->modal.stack[1].owner == &app.menu);

    /* A press on the dialog's action closes the menu, not the dialog */
    overlay_click_label(ctx, draw_fs_menu, &app, "Save");
    ASSERT_EQ(app.saves, 0);
    ASSERT_FALSE(app.menu.open);
    ASSERT_TRUE(app.dialog.open);
    ASSERT_EQ(ctx->modal.depth, 1);

    /* Reopen and pick the item */
    overlay_click_label(ctx, draw_fs_menu, &app, "More");
    ASSERT_TRUE(app.menu.open);
    overlay_click_label(ctx, draw_fs_menu, &app, "Rename");
    ASSERT_EQ(app.picks, 1);
    ASSERT_FALSE(app.menu.open);
    ASSERT_TRUE(app.dialog.open);
    ASSERT_EQ(ctx->modal.depth, 1);
    ASSERT_EQ(app.saves, 0);

    /* Input is back with the dialog */
    overlay_click_label(ctx, draw_fs_menu, &app, "Save");
    ASSERT_EQ(app.saves, 1);
    ASSERT_TRUE(app.dialog.open);

    /* Closing the dialog leaves no modal behind */
    test_simulate_click(ctx, IUI_FULLSCREEN_DIALOG_PADDING + 24.f,
                        IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT * 0.5f);
    overlay_step(ctx, draw_fs_menu, &app);
    ASSERT_FALSE(app.dialog.open);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}
#endif

/* A date or time picker opened from inside a search view or a full-screen
 * dialog. The picker call is made every frame, open or not.
 */
typedef struct {
    bool fullscreen, time;
    iui_fullscreen_dialog_state dialog;
    iui_search_view_state search;
    iui_date_picker_state date;
    iui_time_picker_state clock;
    int opens, confirms;
} picker_app;

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_PICKER) && \
    defined(CONFIG_MODULE_SEARCH)
static int draw_picker_app(iui_context *ctx, void *state)
{
    picker_app *app = state;
    bool in =
        app->fullscreen
            ? iui_overlay_begin(
                  ctx,
                  &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                         .state = &app->dialog,
                                         .screen_w = OVERLAY_SW,
                                         .screen_h = OVERLAY_SH})
            : iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                              .state = &app->search,
                                              .screen_w = OVERLAY_SW,
                                              .screen_h = OVERLAY_SH,
                                              .placeholder = "Find"});
    if (!in)
        return 0;

    bool pick =
        app->fullscreen
            ? iui_button(ctx,
                         &(iui_button_options) {.label = "Pick",
                                                .alignment = IUI_ALIGN_LEFT})
            : iui_overlay_item(
                  ctx,
                  &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                         .state = &app->search},
                  &(iui_overlay_item_t) {.leading_icon = NULL, .text = "Pick"});
    if (pick) {
        app->opens++;
        if (app->time)
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &app->clock,
                                            .hour = 9,
                                            .minute = 41,
                                            .use_24h = false});
        else
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &app->date,
                                            .year = 2026,
                                            .month = 5,
                                            .day = 20});
    }

    bool confirmed =
        app->time
            ? iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                              .state = &app->clock,
                                              .screen_w = OVERLAY_SW,
                                              .screen_h = OVERLAY_SH})
            : iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                              .state = &app->date,
                                              .screen_w = OVERLAY_SW,
                                              .screen_h = OVERLAY_SH});
    if (confirmed)
        app->confirms++;

    if (app->fullscreen)
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &app->dialog});
    else
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                               .state = &app->search});
    return 0;
}

static bool picker_app_parent_open(const picker_app *app)
{
    return app->fullscreen ? app->dialog.open : app->search.open;
}

static bool picker_app_picker_open(const picker_app *app)
{
    return app->time ? app->clock.open : app->date.open;
}

/* Pickers nest above a search view or full-screen dialog: the parent's own
 * controls are blocked while the picker is open, Cancel and OK close only the
 * picker, and input then returns to the parent, whose close control finally
 * releases everything.
 */
static void test_pickers_inside_fullscreen_overlays(void)
{
    TEST(pickers_inside_fullscreen_overlays);
    void *buffer = malloc(iui_min_memory_size());

    for (int i = 0; i < 8; i++) {
        iui_context *ctx = create_test_context(buffer, false);
        ASSERT_NOT_NULL(ctx);
        picker_app app = {.fullscreen = i & 1, .time = i & 2};
        bool ok = i & 4;
        const void *picker =
            app.time ? (const void *) &app.clock : (const void *) &app.date;
        if (app.fullscreen)
            iui_overlay_open(ctx, &(iui_overlay_opts_t) {
                                      .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                      .state = &app.dialog,
                                      .title = "Edit"});
        else
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &app.search});

        overlay_click_label(ctx, draw_picker_app, &app, "Pick");
        ASSERT_EQ(app.opens, 1);
        ASSERT_TRUE(picker_app_picker_open(&app));
        ASSERT_EQ(ctx->modal.depth, 2);
        ASSERT_TRUE(ctx->modal.stack[1].owner == picker);

        /* The parent's controls under the scrim are blocked */
        overlay_click_label(ctx, draw_picker_app, &app, "Pick");
        ASSERT_EQ(app.opens, 1);
        float close_x = app.fullscreen ? IUI_FULLSCREEN_DIALOG_PADDING + 24.f
                                       : IUI_SEARCH_VIEW_PADDING + 24.f;
        float close_y = app.fullscreen
                            ? IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT * 0.5f
                            : IUI_SEARCH_VIEW_HEADER_HEIGHT * 0.5f;
        test_simulate_click(ctx, close_x, close_y);
        overlay_step(ctx, draw_picker_app, &app);
        ASSERT_TRUE(picker_app_parent_open(&app));
        ASSERT_TRUE(picker_app_picker_open(&app));
        ASSERT_EQ(ctx->modal.depth, 2);

        /* Cancel or OK closes the picker only */
        overlay_click_label(ctx, draw_picker_app, &app, ok ? "OK" : "Cancel");
        ASSERT_FALSE(picker_app_picker_open(&app));
        ASSERT_EQ(app.confirms, ok ? 1 : 0);
        ASSERT_TRUE(picker_app_parent_open(&app));
        ASSERT_EQ(ctx->modal.depth, 1);

        /* The parent takes input again */
        overlay_click_label(ctx, draw_picker_app, &app, "Pick");
        ASSERT_EQ(app.opens, 2);
        ASSERT_TRUE(picker_app_picker_open(&app));
        if (app.time)
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &app.clock});
        else
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &app.date});
        overlay_step(ctx, draw_picker_app, &app);
        ASSERT_EQ(ctx->modal.depth, 1);

        test_simulate_click(ctx, close_x, close_y);
        overlay_step(ctx, draw_picker_app, &app);
        ASSERT_FALSE(picker_app_parent_open(&app));
        overlay_step(ctx, draw_picker_app, &app);
        ASSERT_FALSE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    }

    free(buffer);
    PASS();
}
#endif

/* Every modal overlay kind, for table-driven tests */
typedef enum {
    OV_MENU,
    OV_DIALOG,
    OV_FULLSCREEN,
    OV_SEARCH,
    OV_DATE,
    OV_TIME,
    OV_SIDE_SHEET,
    OV_BOTTOM_SHEET,
    OV_DRAWER,
    OV_COUNT,
} overlay_kind;

typedef struct {
    iui_menu_state menu;
    iui_dialog_state dialog;
    iui_fullscreen_dialog_state fullscreen;
    iui_search_view_state search;
    iui_date_picker_state date;
    iui_time_picker_state clock;
    iui_side_sheet_state side;
    iui_bottom_sheet_state bottom;
    iui_nav_drawer_state drawer;
} overlay_set;

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_NAVIGATION) && \
    defined(CONFIG_MODULE_PICKER) && defined(CONFIG_MODULE_SEARCH)
static const void *overlay_owner(const overlay_set *s, overlay_kind k)
{
    switch (k) {
    case OV_MENU:
        return &s->menu;
    case OV_DIALOG:
        return &s->dialog;
    case OV_FULLSCREEN:
        return &s->fullscreen;
    case OV_SEARCH:
        return &s->search;
    case OV_DATE:
        return &s->date;
    case OV_TIME:
        return &s->clock;
    case OV_SIDE_SHEET:
        return &s->side;
    case OV_BOTTOM_SHEET:
        return &s->bottom;
    case OV_DRAWER:
    default:
        return &s->drawer;
    }
}

static void overlay_open(overlay_set *s, overlay_kind k)
{
    switch (k) {
    case OV_MENU:
        iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = &s->menu,
                                                      .x = 300.f,
                                                      .y = 200.f});
        break;
    case OV_DIALOG:
        iui_overlay_open(NULL,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                .state = &s->dialog,
                                                .title = "Title",
                                                .message = "Message",
                                                .buttons = "OK"});
        break;
    case OV_FULLSCREEN:
        iui_overlay_open(
            NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                         .state = &s->fullscreen,
                                         .title = "Edit"});
        break;
    case OV_SEARCH:
        iui_overlay_open(NULL,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                                .state = &s->search});
        break;
    case OV_DATE:
        iui_overlay_open(NULL,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                                .state = &s->date,
                                                .year = 2026,
                                                .month = 1,
                                                .day = 2});
        break;
    case OV_TIME:
        iui_overlay_open(NULL,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                                .state = &s->clock,
                                                .hour = 8,
                                                .minute = 0,
                                                .use_24h = true});
        break;
    case OV_SIDE_SHEET:
        s->side.modal = true;
        s->side.anim_progress = 1.f;
        iui_overlay_open(NULL,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                                .state = &s->side});
        break;
    case OV_BOTTOM_SHEET:
        s->bottom.modal = true;
        s->bottom.anim_progress = 1.f;
        iui_overlay_open(
            NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                         .state = &s->bottom});
        break;
    case OV_DRAWER:
    default:
        s->drawer.modal = true;
        s->drawer.anim_progress = 1.f;
        iui_overlay_open(NULL,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_NAV_DRAWER,
                                                .state = &s->drawer});
        break;
    }
}

static bool overlay_is_open(const overlay_set *s, overlay_kind k)
{
    switch (k) {
    case OV_MENU:
        return s->menu.open;
    case OV_DIALOG:
        return s->dialog.open;
    case OV_FULLSCREEN:
        return s->fullscreen.open;
    case OV_SEARCH:
        return s->search.open;
    case OV_DATE:
        return s->date.open;
    case OV_TIME:
        return s->clock.open;
    case OV_SIDE_SHEET:
        return s->side.open;
    case OV_BOTTOM_SHEET:
        return s->bottom.open;
    case OV_DRAWER:
    default:
        return s->drawer.open;
    }
}

/* Draw one overlay the way an application does every frame */
static void overlay_draw(iui_context *ctx, overlay_set *s, overlay_kind k)
{
    switch (k) {
    case OV_MENU:
        if (iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &s->menu})) {
            iui_overlay_item(ctx,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &s->menu},
                             &(iui_overlay_item_t) {.text = "Item"});
            iui_overlay_end(ctx,
                            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                   .state = &s->menu});
        }
        break;
    case OV_DIALOG:
        iui_overlay_begin(ctx,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &s->dialog,
                                                 .screen_w = OVERLAY_SW,
                                                 .screen_h = OVERLAY_SH});
        break;
    case OV_FULLSCREEN:
        if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {
                                       .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = &s->fullscreen,
                                       .screen_w = OVERLAY_SW,
                                       .screen_h = OVERLAY_SH}))
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                     .state = &s->fullscreen});
        break;
    case OV_SEARCH:
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &s->search,
                                            .screen_w = OVERLAY_SW,
                                            .screen_h = OVERLAY_SH,
                                            .placeholder = "Find"}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &s->search});
        break;
    case OV_DATE:
        iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                        .state = &s->date,
                                        .screen_w = OVERLAY_SW,
                                        .screen_h = OVERLAY_SH});
        break;
    case OV_TIME:
        iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                        .state = &s->clock,
                                        .screen_w = OVERLAY_SW,
                                        .screen_h = OVERLAY_SH});
        break;
    case OV_SIDE_SHEET:
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &s->side,
                                            .screen_w = OVERLAY_SW,
                                            .screen_h = OVERLAY_SH}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &s->side});
        break;
    case OV_BOTTOM_SHEET:
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &s->bottom,
                                            .screen_w = OVERLAY_SW,
                                            .screen_h = OVERLAY_SH}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &s->bottom});
        break;
    case OV_DRAWER:
    default:
        if (iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                  .state = &s->drawer,
                                                  .x = 0.f,
                                                  .y = 0.f,
                                                  .size = OVERLAY_SH}))
            iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                .state = &s->drawer});
        break;
    }
}

/* A closed overlay of another kind, still drawn every frame before or after the
 * open one (the usual unguarded call), must not release the modal the open
 * overlay holds.
 */
static void test_stale_overlay_keeps_other_owner(void)
{
    TEST(stale_overlay_keeps_other_owner);
    void *buffer = malloc(iui_min_memory_size());

    for (int owner = 0; owner < OV_COUNT; owner++) {
        for (int after = 0; after <= 1; after++) {
            iui_context *ctx = create_test_context(buffer, false);
            ASSERT_NOT_NULL(ctx);
            overlay_set s = {0};
            overlay_open(&s, owner);
            test_mouse_pos(ctx, 790.f, 590.f);

            for (int frame = 0; frame < 3; frame++) {
                iui_begin_frame(ctx, 1.f / 60.f);
                for (int k = 0; k < OV_COUNT; k++) {
                    if (k != owner && !after)
                        overlay_draw(ctx, &s, k);
                }
                overlay_draw(ctx, &s, owner);
                for (int k = 0; k < OV_COUNT; k++) {
                    if (k != owner && after)
                        overlay_draw(ctx, &s, k);
                }
                /* Still blocking a widget drawn outside it */
                bool blocked = !iui_pointer_in(
                    ctx, (iui_rect_t) {780.f, 580.f, 20.f, 20.f});
                iui_end_frame(ctx);

                ASSERT_TRUE(blocked);
                ASSERT_TRUE(overlay_is_open(&s, owner));
                ASSERT_EQ(ctx->modal.depth, 1);
                ASSERT_TRUE(ctx->modal.stack[0].owner ==
                            overlay_owner(&s, owner));
            }
        }
    }

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) &&   \
    defined(CONFIG_MODULE_NAVIGATION) && defined(CONFIG_MODULE_PICKER) && \
    defined(CONFIG_MODULE_SEARCH)
/* An open overlay whose draw call simply stops (the application switched views)
 * releases its modal at the end of the first frame it is missing, and a button
 * behind it works again on the next frame.
 */
static void test_orphaned_overlays_release_modal(void)
{
    TEST(orphaned_overlays_release_modal);
    void *buffer = malloc(iui_min_memory_size());

    for (int kind = 0; kind < OV_COUNT; kind++) {
        iui_context *ctx = create_test_context(buffer, false);
        ASSERT_NOT_NULL(ctx);
        overlay_set s = {0};
        overlay_open(&s, kind);
        test_mouse_pos(ctx, 790.f, 590.f);
        for (int frame = 0; frame < 2; frame++) {
            iui_begin_frame(ctx, 1.f / 60.f);
            overlay_draw(ctx, &s, kind);
            iui_end_frame(ctx);
        }
        ASSERT_TRUE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
        ASSERT_TRUE(ctx->modal.stack[0].owner == overlay_owner(&s, kind));

        /* The view switches: the overlay is no longer drawn */
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_end_frame(ctx);
        ASSERT_FALSE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
        ASSERT_TRUE(overlay_is_open(&s, kind));

        char name[16];
        snprintf(name, sizeof(name), "Orphan%d", kind);
        test_simulate_click(ctx, 600.f, 400.f);
        iui_begin_frame(ctx, 1.f / 60.f);
        bool clicked = under_button(ctx, name, 600.f, 400.f);
        iui_end_frame(ctx);
        ASSERT_TRUE(clicked);
    }

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_PICKER) && \
    defined(CONFIG_MODULE_SEARCH)
/* A picker that stops being drawn inside a full-screen dialog or search view is
 * released alone: its parent keeps the modal and gets input back. When the
 * parent stops being drawn, both go.
 */
static void test_orphaned_nested_picker_releases_modal(void)
{
    TEST(orphaned_nested_picker_releases_modal);
    void *buffer = malloc(iui_min_memory_size());

    for (int i = 0; i < 4; i++) {
        iui_context *ctx = create_test_context(buffer, false);
        ASSERT_NOT_NULL(ctx);
        picker_app app = {.fullscreen = i & 1, .time = i & 2};
        if (app.fullscreen)
            iui_overlay_open(ctx, &(iui_overlay_opts_t) {
                                      .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                      .state = &app.dialog,
                                      .title = "Edit"});
        else
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &app.search});
        overlay_click_label(ctx, draw_picker_app, &app, "Pick");
        overlay_step(ctx, draw_picker_app, &app);
        ASSERT_EQ(ctx->modal.depth, 2);

        /* Draw the parent alone: the picker drops out, the parent stays */
        iui_begin_frame(ctx, 1.f / 60.f);
        bool in =
            app.fullscreen
                ? iui_overlay_begin(ctx,
                                    &(iui_overlay_opts_t) {
                                        .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &app.dialog,
                                        .screen_w = OVERLAY_SW,
                                        .screen_h = OVERLAY_SH})
                : iui_overlay_begin(ctx, &(iui_overlay_opts_t) {
                                             .kind = IUI_OVERLAY_SEARCH_VIEW,
                                             .state = &app.search,
                                             .screen_w = OVERLAY_SW,
                                             .screen_h = OVERLAY_SH,
                                             .placeholder = "Find"});
        ASSERT_TRUE(in);
        if (app.fullscreen)
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                     .state = &app.dialog});
        else
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &app.search});
        iui_end_frame(ctx);
        ASSERT_EQ(ctx->modal.depth, 1);
        ASSERT_TRUE(
            ctx->modal.stack[0].owner ==
            (app.fullscreen ? (void *) &app.dialog : (void *) &app.search));
        ASSERT_TRUE(picker_app_picker_open(&app));

        /* The parent's own control works again (the still-open picker is drawn
         * again first, so close it to keep it from re-nesting)
         */
        if (app.time)
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &app.clock});
        else
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &app.date});
        overlay_click_label(ctx, draw_picker_app, &app, "Pick");
        ASSERT_EQ(app.opens, 2);
        ASSERT_EQ(ctx->modal.depth, 2);

        /* Nothing drawn at all: parent and child both go */
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_end_frame(ctx);
        ASSERT_FALSE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    }

    free(buffer);
    PASS();
}
#endif

/* One frame of full-screen dialog @a whose content tries to begin dialog @b and
 * then hit-tests @probe.
 *
 * Returns the probe's state.
 */
static iui_state_t nested_fullscreen_frame(iui_context *ctx,
                                           iui_fullscreen_dialog_state *a,
                                           iui_fullscreen_dialog_state *b,
                                           iui_rect_t probe,
                                           bool *b_began)
{
    iui_state_t state = IUI_STATE_DEFAULT;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Main", 0, 0, 800, 600, 0);
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = a,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f})) {
        *b_began = iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = b,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f});
        if (*b_began)
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {
                         .kind = IUI_OVERLAY_FULLSCREEN_DIALOG, .state = b});
        state = iui_get_component_state(ctx, probe, false);
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = a});
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return state;
}

/* A full-screen dialog begun inside another cannot render (only one surface at
 * a time). Its failed begin must not keep a modal slot that blocks the dialog
 * it was begun from, frame after frame.
 */
static void test_failed_fullscreen_dialog_releases_modal(void)
{
    TEST(failed_fullscreen_dialog_releases_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_fullscreen_dialog_state a = {0}, b = {0};
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &a,
                                    .title = "Outer"});
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &b,
                                    .title = "Inner"});
    iui_rect_t probe = {300.f, 300.f, 40.f, 40.f};
    test_mouse_pos(ctx, 310.f, 310.f);

    for (int frame = 0; frame < 3; frame++) {
        bool b_began = true;
        iui_state_t state =
            nested_fullscreen_frame(ctx, &a, &b, probe, &b_began);
        ASSERT_FALSE(b_began);
        ASSERT_EQ(state, IUI_STATE_HOVERED);
        ASSERT_EQ(ctx->modal.depth, 1);
        ASSERT_TRUE(ctx->modal.stack[0].owner == &a);
    }

    /* Same when the clip stack is exhausted (after a frame without @a) */
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    iui_begin_frame(ctx, 1.f / 60.f);
    int pushed = 0;
    while (iui_push_clip(ctx, (iui_rect_t) {0, 0, 800.f, 600.f}))
        pushed++;
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &b,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    ASSERT_FALSE(iui_overlay_modal_owns(ctx, &b));
    ASSERT_TRUE(iui_pointer_in(ctx, probe));
    while (pushed--)
        iui_pop_clip(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_INPUT)
/* One frame of a short window holding a dropdown and an open-able menu, clipped
 * at the window's bottom edge.
 *
 * Returns the menu item click.
 */
static bool clipped_overlay_frame(iui_context *ctx,
                                  int *selected,
                                  iui_menu_state *menu,
                                  iui_rect_t *field,
                                  iui_rect_t *clip)
{
    bool clicked = false;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Short", 0, 0, 300, 120, IUI_WINDOW_PINNED);
    *clip = ctx->clip.stack[ctx->clip.depth - 1];
    *field = iui_get_layout_rect(ctx);
    iui_dropdown_options options = {
        .options = g_nested_options,
        .option_count = 4,
        .selected_index = selected,
    };
    iui_dropdown(ctx, &options);
    if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = menu})) {
        for (int i = 0; i < 4; i++)
            clicked |= iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu},
                &(iui_overlay_item_t) {.text = "Item"});
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = menu});
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Dropdown options and menu items cut off by the clip of the window they are
 * drawn in cannot be clicked where they are not shown; a press there is outside
 * the overlay and just closes it.
 */
static void test_overlay_hit_test_respects_clip(void)
{
    TEST(overlay_hit_test_respects_clip);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int selected = 0;
    iui_menu_state menu = {0};
    iui_rect_t field, clip;
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);

    /* Open the dropdown; its last option lies below the window's clip */
    test_simulate_click(ctx, field.x + 10.f, field.y + 10.f);
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    float last_y =
        field.y + IUI_DROPDOWN_HEIGHT + 3.5f * IUI_DROPDOWN_ITEM_HEIGHT;
    ASSERT_TRUE(last_y > clip.y + clip.height);
    test_simulate_click(ctx, field.x + 10.f, last_y);
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);
    ASSERT_EQ(selected, 0);
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Same for a menu whose lower items fall below the window */
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                            .state = &menu,
                                            .x = 20.f,
                                            .y = clip.y + clip.height - 40.f});
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);
    clipped_overlay_frame(ctx, &selected, &menu, &field, &clip);
    float item_y = clip.y + clip.height - 40.f + IUI_MENU_PADDING_V +
                   2.5f * IUI_MENU_ITEM_HEIGHT;
    ASSERT_TRUE(item_y > clip.y + clip.height);
    test_simulate_click(ctx, 40.f, item_y);
    ASSERT_FALSE(clipped_overlay_frame(ctx, &selected, &menu, &field, &clip));
    ASSERT_FALSE(menu.open);

    free(buffer);
    PASS();
}
#endif

/* A full-screen dialog begun inside a small window covers the whole screen: its
 * surface and content are not cut to the window's clip.
 */
static void test_fullscreen_dialog_escapes_window_clip(void)
{
    TEST(fullscreen_dialog_escapes_window_clip);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_fullscreen_dialog_state dialog = {0};
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Small", 300, 300, 100, 100, IUI_WINDOW_PINNED);
    int depth = ctx->clip.depth;
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_rect_t clip = ctx->clip.stack[ctx->clip.depth - 1];
    ASSERT_EQ(clip.x, 0.f);
    ASSERT_EQ(clip.y, 0.f);
    ASSERT_EQ(clip.width, 800.f);
    ASSERT_EQ(clip.height, 600.f);
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    ASSERT_EQ(ctx->clip.depth, depth);
    iui_end_window(ctx);
    iui_end_frame(ctx);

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
#if defined(CONFIG_MODULE_BASIC)
    test_modal_blocks_background_keyboard();
#endif
    test_modal_nested_guard();
    test_modal_extended_functions();
#if defined(CONFIG_MODULE_INPUT)
    test_dropdown_inside_fullscreen_dialog();
#endif
#if defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_NAVIGATION)
    test_overlays_inside_modal_side_sheet();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_orphaned_dropdown_releases_modal();
#endif
    test_guarded_menu_close_releases_modal();
#if defined(CONFIG_MODULE_PICKER) && defined(CONFIG_MODULE_SEARCH)
    test_closed_overlays_release_modal();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_user_modal_ignores_opening_release();
#endif
    test_user_modal_window_background_click();
    test_user_modal_release_inside_keeps_open();
    test_modal_stack_overflow_reported();
    test_modal_reentry_cycle_closes();
#if defined(CONFIG_MODULE_CONTAINER)
    test_fullscreen_dialog_inside_scroll();
#endif
    test_overlay_skips_content_on_full_stack();
#if defined(CONFIG_MODULE_BASIC)
    test_fullscreen_dialog_content_layout();
#endif
#if defined(CONFIG_MODULE_CONTAINER)
    test_rich_tooltip_action_reachable();
#endif
#if defined(CONFIG_MODULE_PICKER)
    test_time_picker_24h_inner_ring();
#endif
    SECTION_END();
}

#if defined(CONFIG_MODULE_CONTAINER)
/* One frame of a snackbar with an action; returns what its begin reports */
static int snackbar_action_frame(iui_context *ctx, iui_snackbar_state *sb)
{
    iui_begin_frame(ctx, 0.016f);
    int r = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                    .state = sb,
                                    .screen_w = 400.f,
                                    .screen_h = 300.f});
    iui_end_frame(ctx);
    return r;
}

/* A snackbar draws its message and its action, and reports the action when it
 * is pressed, not before
 */
static void test_snackbar_action_click(void)
{
    TEST(snackbar_action_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_snackbar_state sb = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &sb,
                                                 .message = "Item deleted",
                                                 .duration = 60.f,
                                                 .buttons = "Undo"});
    test_mouse_pos(ctx, 5.f, 5.f);
    g_text_log_count = 0;
    ASSERT_EQ(snackbar_action_frame(ctx, &sb), 0);
    ASSERT_NOT_NULL(test_find_logged_text("Item deleted"));
    const test_text_entry *undo = test_find_logged_text("Undo");
    ASSERT_NOT_NULL(undo);
    ASSERT_TRUE(sb.open);

    test_mouse_pos(ctx, undo->x + 4.f, undo->y + ctx->font_height * 0.5f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_EQ(snackbar_action_frame(ctx, &sb), 0); /* it fires on release */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(snackbar_action_frame(ctx, &sb), 1);

    free(buffer);
    PASS();
}
#endif

void run_snackbar_tests(void)
{
    SECTION_BEGIN("Snackbar");
#if defined(CONFIG_MODULE_CONTAINER)
    test_snackbar_show_close();
    test_snackbar_with_action();
    test_snackbar_action_click();
#endif
    test_snackbar_auto_dismiss();
#if defined(CONFIG_MODULE_CONTAINER)
    test_snackbar_persistent();
#endif
    test_snackbar_null_safety();
#if defined(CONFIG_MODULE_CONTAINER)
    test_modal_blocks_overlay_actions();
#endif
    SECTION_END();
}

void run_elevation_tests(void)
{
    SECTION_BEGIN("Elevation/Shadow");
    test_elevation_enum_values();
    test_draw_shadow_level_zero();
    test_draw_shadow_multi_layer();
    test_draw_elevated_box();
#if defined(CONFIG_MODULE_CONTAINER)
    test_IUI_CARD_ELEVATED_has_shadow();
#endif
    test_shadow_null_safety();
    SECTION_END();
}

/* Vector primitive log: kind and coordinates of each call, in order */
typedef struct {
    float kind; /* 'l' line or 'c' circle, as a float to leave no padding */
    float a, b, c, d;
} prim_entry;
static prim_entry g_prims[32];
static int g_prim_count;
static void log_line(float x0,
                     float y0,
                     float x1,
                     float y1,
                     float w,
                     uint32_t color,
                     void *user)
{
    (void) w, (void) color, (void) user;
    if (g_prim_count < 32)
        g_prims[g_prim_count++] = (prim_entry) {'l', x0, y0, x1, y1};
}
static void log_circle(float cx,
                       float cy,
                       float r,
                       uint32_t fill,
                       uint32_t stroke,
                       float w,
                       void *user)
{
    (void) fill, (void) stroke, (void) w, (void) user;
    if (g_prim_count < 32)
        g_prims[g_prim_count++] = (prim_entry) {'c', cx, cy, r, 0};
}

/* Text field search, clear and check icons are the named "search", "close" and
 * "check" icons, so one glyph looks the same in every widget
 */
static void test_textfield_icons_match_named_icons(void)
{
    TEST(textfield_icons_match_named_icons);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_line = log_line;
    ctx->renderer.draw_circle = log_circle;

    static const struct {
        iui_textfield_icon_t icon;
        const char *name;
    } pairs[] = {
        {IUI_TEXTFIELD_ICON_SEARCH, "search"},
        {IUI_TEXTFIELD_ICON_CLEAR, "close"},
        {IUI_TEXTFIELD_ICON_CHECK, "check"},
    };
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        prim_entry field[32];
        g_prim_count = 0;
        iui_draw_textfield_icon(ctx, pairs[i].icon, 50.f, 50.f, 20.f, 0);
        int n = g_prim_count;
        memcpy(field, g_prims, sizeof(field));
        g_prim_count = 0;
        iui_draw_icon(ctx, 50.f, 50.f, 20.f, pairs[i].name, 0);
        ASSERT_TRUE(n > 0);
        ASSERT_EQ(n, g_prim_count);
        ASSERT_TRUE(!memcmp(field, g_prims, sizeof(prim_entry) * (size_t) n));
    }

    free(buffer);
    PASS();
}

void run_textfield_icon_tests(void)
{
    SECTION_BEGIN("TextField Icons");
#if defined(CONFIG_MODULE_INPUT)
    test_textfield_basic();
    test_textfield_with_icons();
    test_textfield_password_mode();
    test_textfield_null_safety();
#endif
    test_textfield_icons_match_named_icons();
    SECTION_END();
}

/* Draw @menu with one item for two frames; returns its width */
static float menu_width_for(iui_context *ctx,
                            iui_menu_state *menu,
                            const iui_overlay_item_t *item)
{
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = menu, .x = 10.f, .y = 10.f});
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        if (iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = menu})) {
            iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu},
                item);
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_MENU, .state = menu});
        }
        iui_end_frame(ctx);
    }
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu});
    iui_begin_frame(ctx, 0.016f);
    if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = menu}))
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = menu});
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
    ASSERT_NEAR(
        menu_width_for(ctx, &menu, &(iui_overlay_item_t) {.text = "Open"}),
        IUI_MENU_MIN_WIDTH, 0.01f);

    /* 16 + 6 characters at 8px, padding on both sides and between them */
    iui_overlay_item_t wide = {
        .text = "Export as PDF...",
        .trailing_text = "Ctrl+E",
    };
    float expect = 8.f * 22.f + IUI_MENU_PADDING_H * 3.f;
    ASSERT_NEAR(menu_width_for(ctx, &menu, &wide), expect, 0.01f);

    /* Never past the max width */
    iui_overlay_item_t huge = {
        .text = "A label much longer than any menu should ever be shown",
        .leading_icon = "add",
    };
    ASSERT_NEAR(menu_width_for(ctx, &menu, &huge), IUI_MENU_MAX_WIDTH, 0.01f);

    free(buffer);
    PASS();
}

/* Open @menu with @item and draw it for two frames, leaving the draw logs of
 * the second; then close it.
 */
static void menu_settle(iui_context *ctx,
                        iui_menu_state *menu,
                        const iui_overlay_item_t *item)
{
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = menu, .x = 10.f, .y = 10.f});
    for (int frame = 0; frame < 2; frame++) {
        g_text_log_count = 0;
        g_text_clip[0] = g_text_clip[2] = 0;
        iui_begin_frame(ctx, 0.016f);
        if (iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = menu})) {
            iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu},
                item);
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_MENU, .state = menu});
        }
        iui_end_frame(ctx);
    }
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu});
}

/* In a menu capped at its max width, a label and a shortcut too long for it are
 * each cut to their own space: they do not overlap, and neither runs past the
 * menu.
 */
static void test_menu_long_label_and_shortcut(void)
{
    TEST(menu_long_label_and_shortcut);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* 30 and 25 characters at 8px: 240 and 200px, more than 280 holds */
    iui_overlay_item_t item = {
        .text = "Label that is much too long ..",
        .trailing_text = "Shortcut much too long ..",
    };
    iui_menu_state menu = {0};
    ctx->renderer.draw_text = test_log_draw_text;
    menu_settle(ctx, &menu, &item);
    const test_text_entry *sc =
        test_find_logged_text("Shortcut much too long ..");
    float shortcut_x = sc ? sc->x : -1.f;
    float left = menu.x, right = menu.x + menu.width;
    ctx->renderer.draw_text = test_capture_text_clip;
    g_text_clip_first = 'L';
    menu_settle(ctx, &menu, &item);
    float label_min = g_text_clip[0], label_max = g_text_clip[2];

    /* A shortcut wider than the menu holds starts at the label position and is
     * cut at the menu edge
     */
    item.trailing_text = "Shortcut far wider than the menu ..";
    g_text_clip_first = 'S';
    menu_settle(ctx, &menu, &item);
    float wide_min = g_text_clip[0], wide_max = g_text_clip[2];
    free(buffer);

    ASSERT_NEAR(menu.width, IUI_MENU_MAX_WIDTH, 0.01f);
    ASSERT_TRUE(shortcut_x + 200.f <= right - IUI_MENU_PADDING_H + 0.5f);
    ASSERT_TRUE(label_min >= left);
    ASSERT_TRUE(label_max <= shortcut_x);
    ASSERT_TRUE(wide_min >= left + IUI_MENU_PADDING_H - 1.f);
    ASSERT_TRUE(wide_max > wide_min && wide_max <= right);
    PASS();
}

/* One frame of a menu of an enabled item, a divider and a disabled item; the
 * menu is opened by the caller, and *@h receives its height
 */
static void menu_kinds_frame(iui_context *ctx,
                             iui_menu_state *menu,
                             bool *edit,
                             bool *del,
                             float *h)
{
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_MENU, .state = menu};
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &o);
    *edit = iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Edit"});
    iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.is_divider = true});
    *del = iui_overlay_item(
        ctx, &o, &(iui_overlay_item_t) {.text = "Delete", .disabled = true});
    *h = menu->height;
    iui_overlay_end(ctx, &o);
    iui_end_frame(ctx);
}

/* A menu lists its items top to bottom with a divider between, adds each one's
 * height, and reports a press on an enabled item but not on a disabled one
 */
static void test_menu_item_kinds(void)
{
    TEST(menu_item_kinds);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_menu_state menu = {0};
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 10.f, .y = 20.f});
    bool edit, del;
    float h;
    test_mouse_pos(ctx, 300.f, 250.f);
    g_text_log_count = 0;
    menu_kinds_frame(ctx, &menu, &edit, &del, &h);
    const test_text_entry *e = test_find_logged_text("Edit");
    const test_text_entry *d = test_find_logged_text("Delete");
    ASSERT_NOT_NULL(e);
    ASSERT_NOT_NULL(d);
    ASSERT_NEAR(d->y - e->y, IUI_MENU_ITEM_HEIGHT + IUI_MENU_DIVIDER_HEIGHT,
                0.5f);
    ASSERT_TRUE(h >= 2.f * IUI_MENU_ITEM_HEIGHT + IUI_MENU_DIVIDER_HEIGHT);

    /* A press on the disabled item reports nothing, on press or release */
    float ey = e->y + ctx->font_height * 0.5f,
          dy = d->y + ctx->font_height * 0.5f;
    test_mouse_pos(ctx, menu.x + 20.f, dy);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    menu_kinds_frame(ctx, &menu, &edit, &del, &h);
    ASSERT_FALSE(del);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    menu_kinds_frame(ctx, &menu, &edit, &del, &h);
    ASSERT_FALSE(del); /* nor on release */

    test_mouse_pos(ctx, menu.x + 20.f, ey);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    menu_kinds_frame(ctx, &menu, &edit, &del, &h);
    ASSERT_TRUE(edit);
    ASSERT_FALSE(del);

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
    test_menu_item_kinds();
    test_menu_close_releases_modal();
    test_menu_replacement_owns_modal();
    test_menu_consumes_dismissal_click();
    test_menu_item_ignores_opening_press();
    test_menu_width_fits_items();
    test_menu_long_label_and_shortcut();
    SECTION_END();
}

/* One frame of an open dialog; returns what its begin reports */
static int dialog_frame(iui_context *ctx, iui_dialog_state *dialog)
{
    iui_begin_frame(ctx, 0.016f);
    int r = iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = dialog,
                                                     .screen_w = 400.f,
                                                     .screen_h = 300.f});
    iui_end_frame(ctx);
    return r;
}

#if defined(CONFIG_MODULE_PICKER)
static void test_modal_surfaces_dim_the_screen(void)
{
    TEST(modal_surfaces_dim_the_screen);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    iui_dialog_state dialog = {0};
    iui_date_picker_state date = {0};
    iui_time_picker_state time = {0};
    const iui_overlay_opts_t opts[] = {
        {.kind = IUI_OVERLAY_DIALOG,
         .state = &dialog,
         .title = "T",
         .message = "M",
         .buttons = "OK"},
        {.kind = IUI_OVERLAY_DATE_PICKER,
         .state = &date,
         .year = 2026,
         .month = 6,
         .day = 15},
        {.kind = IUI_OVERLAY_TIME_PICKER,
         .state = &time,
         .hour = 10,
         .minute = 30},
    };
    for (size_t i = 0; i < sizeof(opts) / sizeof(opts[0]); i++) {
        iui_overlay_opts_t o = opts[i];
        o.screen_w = 400.f;
        o.screen_h = 600.f;
        iui_overlay_open(ctx, &o);
        g_box_log_count = 0;
        iui_begin_frame(ctx, 0.016f);
        iui_overlay_begin(ctx, &o);
        iui_end_frame(ctx);
        ASSERT_TRUE(test_scrim_logged(o.screen_w, o.screen_h));
        iui_overlay_close(ctx, &o);
    }

    free(buffer);
    PASS();
}
#endif

/* A dialog reports the index of the button pressed, and -1 until then */
static void test_dialog_button_click_index(void)
{
    TEST(dialog_button_click_index);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_dialog_state dialog = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Discard?",
                                                 .message = "Lost.",
                                                 .buttons = "Cancel;Discard"});
    test_mouse_pos(ctx, 5.f, 5.f);
    g_text_log_count = 0;
    ASSERT_EQ(dialog_frame(ctx, &dialog), -1);
    ASSERT_NOT_NULL(test_find_logged_text("Discard?"));
    ASSERT_NOT_NULL(test_find_logged_text("Lost."));
    const test_text_entry *cancel = test_find_logged_text("Cancel");
    const test_text_entry *discard = test_find_logged_text("Discard");
    ASSERT_NOT_NULL(cancel);
    ASSERT_NOT_NULL(discard);
    ASSERT_TRUE(cancel->x < discard->x); /* the primary action is rightmost */

    test_mouse_pos(ctx, discard->x + 4.f, discard->y + ctx->font_height * 0.5f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_EQ(dialog_frame(ctx, &dialog), 1);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    free(buffer);
    PASS();
}

void run_dialog_tests(void)
{
    SECTION_BEGIN("Dialog Component");
    test_dialog_show_close();
    test_dialog_button_count();
#if defined(CONFIG_MODULE_PICKER)
    test_modal_surface_scrim_fade_and_theme_alpha();
    test_modal_surface_scrim_fades_out();
#endif
    test_dialog_null_safety();
    test_dialog_render();
    test_dialog_button_click_index();
#if defined(CONFIG_MODULE_PICKER)
    test_modal_surfaces_dim_the_screen();
#endif
    test_dialog_close_releases_modal();
    test_dialog_long_utf8_button_label();
    test_dialog_clips_long_message();
    SECTION_END();
}

void run_overlay_click_tests(void)
{
    SECTION_BEGIN("Overlay Click Consumption");
#if defined(CONFIG_MODULE_BASIC)
    test_dialog_button_consumes_click();
    test_fullscreen_dialog_consumes_click();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_PICKER)
    test_pickers_consume_confirm_click();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_SEARCH)
    test_search_view_consumes_click();
#endif
#if defined(CONFIG_MODULE_CONTAINER)
    test_consume_left_click_ends_drags();
    test_drags_from_press_point();
    test_dialog_click_ends_window_drag();
    test_modal_blocks_window_drag_and_scroll();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
    test_modal_stops_drag_in_progress();
#endif
    SECTION_END();
}

void run_overlay_nesting_tests(void)
{
    SECTION_BEGIN("Overlay Nesting");
#if defined(CONFIG_MODULE_BASIC)
    test_menu_inside_fullscreen_dialog();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_PICKER) && \
    defined(CONFIG_MODULE_SEARCH)
    test_pickers_inside_fullscreen_overlays();
#endif
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_NAVIGATION) && \
    defined(CONFIG_MODULE_PICKER) && defined(CONFIG_MODULE_SEARCH)
    test_stale_overlay_keeps_other_owner();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) &&   \
    defined(CONFIG_MODULE_NAVIGATION) && defined(CONFIG_MODULE_PICKER) && \
    defined(CONFIG_MODULE_SEARCH)
    test_orphaned_overlays_release_modal();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_PICKER) && \
    defined(CONFIG_MODULE_SEARCH)
    test_orphaned_nested_picker_releases_modal();
#endif
    test_failed_fullscreen_dialog_releases_modal();
#if defined(CONFIG_MODULE_INPUT)
    test_overlay_hit_test_respects_clip();
#endif
    test_fullscreen_dialog_escapes_window_clip();
    SECTION_END();
}
