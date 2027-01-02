/*
 * Bottom Sheet Tests
 *
 * Tests for MD3 Bottom Sheet component:
 * - Standard bottom sheet
 * - Modal bottom sheet
 * - Open/close animations
 * - Drag handle interaction
 * - Height settings
 */

#include "common.h"

/* Basic bottom sheet functionality */

static void test_bottom_sheet_init_state(void)
{
    TEST(bottom_sheet_init_state);

    iui_bottom_sheet_state sheet = {0};

    /* Default state */
    ASSERT_FALSE(sheet.open);
    ASSERT_FALSE(sheet.modal);
    ASSERT_EQ(sheet.height, 0.f);
    ASSERT_EQ(sheet.anim_progress, 0.f);

    PASS();
}

static void test_bottom_sheet_open_close(void)
{
    TEST(bottom_sheet_open_close);

    iui_bottom_sheet_state sheet = {.height = 300.f};

    /* Initially closed */
    ASSERT_FALSE(sheet.open);

    /* Open the sheet */
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
    ASSERT_TRUE(sheet.open);

    /* Close the sheet */
    iui_overlay_close(NULL,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                             .state = &sheet});
    ASSERT_FALSE(sheet.open);

    PASS();
}

/* Opening a zero-initialized sheet must give it a usable height */
static void test_bottom_sheet_open_default_height(void)
{
    TEST(bottom_sheet_open_default_height);

    iui_bottom_sheet_state sheet = {0};
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
    ASSERT_TRUE(sheet.open);
    ASSERT_TRUE(sheet.height > 0.f);

    PASS();
}

static void test_bottom_sheet_null_safety(void)
{
    TEST(bottom_sheet_null_safety);

    /* NULL state - should not crash */
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = NULL});
    iui_overlay_close(NULL,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                             .state = NULL});

    PASS();
}

/* Bottom sheet rendering tests */

static void test_bottom_sheet_render_closed(void)
{
    TEST(bottom_sheet_render_closed);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    reset_counters();

    iui_bottom_sheet_state sheet = {.height = 300.f, .open = false};

    /* Closed sheet should return false and not render content */
    bool result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 400,
                                    .screen_h = 600});
    ASSERT_FALSE(result);
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_bottom_sheet_render_open(void)
{
    TEST(bottom_sheet_render_open);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    reset_counters();

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};

    bool result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 400,
                                    .screen_h = 600});

    if (result) {
        /* Sheet is open and rendering - add some content */
        iui_button(ctx, &(iui_button_options) {.label = "Sheet Button",
                                               .alignment = IUI_ALIGN_CENTER});
    }

    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    /* Open sheet should render (draw calls made) */
    ASSERT_TRUE(g_draw_box_calls > 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_bottom_sheet_modal(void)
{
    TEST(bottom_sheet_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    reset_counters();

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .modal = true, .anim_progress = 1.f};

    bool result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 400,
                                    .screen_h = 600});

    if (result) {
        iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER,
                        "Modal Content");
    }

    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    /* Modal sheet should render scrim + sheet */
    ASSERT_TRUE(g_draw_box_calls >= 2);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_bottom_sheet_types(void)
{
    TEST(bottom_sheet_types);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Test standard type (modal = false) */
    iui_bottom_sheet_state standard = {
        .height = 200.f, .open = true, .modal = false, .anim_progress = 1.f};

    /* Test modal type (modal = true) */
    iui_bottom_sheet_state modal = {
        .height = 200.f, .open = true, .modal = true, .anim_progress = 1.f};

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    /* Render standard */
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &standard,
                                        .screen_w = 400,
                                        .screen_h = 600})) {
        iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER,
                        "Standard");
    }
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &standard});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Start new frame for modal */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    /* Render modal */
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &modal,
                                        .screen_w = 400,
                                        .screen_h = 600})) {
        iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER, "Modal");
    }
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &modal});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Animation tests */

static void test_bottom_sheet_animation_progress(void)
{
    TEST(bottom_sheet_animation);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {.height = 300.f, .open = true};

    /* Simulate animation over multiple frames */
    for (int frame = 0; frame < 30; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

        iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 400,
                                        .screen_h = 600});
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                               .state = &sheet});

        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    /* Animation should have progressed */
    ASSERT_TRUE(sheet.anim_progress > 0.f);

    free(buffer);
    PASS();
}

static void test_bottom_sheet_close_animation(void)
{
    TEST(bottom_sheet_close_anim);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};

    /* Close and animate */
    iui_overlay_close(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                             .state = &sheet});

    for (int frame = 0; frame < 30; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

        iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 400,
                                        .screen_h = 600});
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                               .state = &sheet});

        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    /* Animation should progress toward 0 */
    ASSERT_TRUE(sheet.anim_progress < 1.f);

    free(buffer);
    PASS();
}

/* Interaction tests */

static void test_bottom_sheet_drag_handle(void)
{
    TEST(bottom_sheet_drag_handle);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    reset_counters();

    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 400,
                                        .screen_h = 600})) {
        /* Drag handle should be rendered */
    }
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    /* Verify draw calls include drag handle */
    ASSERT_TRUE(g_draw_box_calls > 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_bottom_sheet_scrim_click(void)
{
    TEST(bottom_sheet_scrim_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f,
        .open = true,
        .modal = true,
        .anim_progress = 1.f,
    };

    /* Click on scrim area (above the sheet) */
    test_mouse_pos(ctx, 200.f, 100.f); /* Top of screen, above sheet */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    iui_overlay_begin(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                             .state = &sheet,
                                             .screen_w = 400,
                                             .screen_h = 600});
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Scrim click may close the modal sheet (implementation dependent). Just
     * verify it doesn't crash
     */

    free(buffer);
    PASS();
}

static void test_bottom_sheet_content_scroll(void)
{
    TEST(bottom_sheet_content_scroll);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 200.f, .open = true, .anim_progress = 1.f};

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 400,
                                        .screen_h = 600})) {
        /* Add content that would need scrolling */
        for (int i = 0; i < 20; i++) {
            char label[32];
            snprintf(label, sizeof(label), "Item %d", i);
            iui_button(ctx, &(iui_button_options) {
                                .label = label, .alignment = IUI_ALIGN_LEFT});
            iui_newline(ctx);
        }
    }
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Should not crash with content overflow */

    free(buffer);
    PASS();
}

/* Edge cases */

static void test_bottom_sheet_zero_height(void)
{
    TEST(bottom_sheet_zero_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 0.f, .open = true, .anim_progress = 1.f};

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    /* Zero height sheet should handle gracefully */
    iui_overlay_begin(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                             .state = &sheet,
                                             .screen_w = 400,
                                             .screen_h = 600});
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    /* May or may not render, but shouldn't crash */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_bottom_sheet_full_height(void)
{
    TEST(bottom_sheet_full_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 600.f, /* Full screen height */
        .open = true,
        .anim_progress = 1.f,
    };

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    bool result = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 400,
                                    .screen_h = 600});
    if (result)
        iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER,
                        "Full Height Content");
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Overlay Blocking Regression Tests */

#if defined(CONFIG_MODULE_OVERLAY)
/* A modal dialog shown inside a standard sheet must not make the sheet's end
 * remove the wrong input layer (which leaked the sheet's layer every frame).
 */
static void test_bottom_sheet_dialog_inside_keeps_layers_balanced(void)
{
    TEST(bottom_sheet_dialog_inside_keeps_layers_balanced);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    iui_dialog_state dialog = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = "Message",
                                                 .buttons = "OK"});

    for (int frame = 0; frame < IUI_MAX_INPUT_LAYERS + 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f})) {
            iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = &dialog,
                                                     .screen_w = 800.f,
                                                     .screen_h = 600.f});
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
        }
        ASSERT_EQ(ctx->input_layer.layer_depth, 0);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}

/* A sheet drag under way when a dialog opens above the sheet stops: moving the
 * pointer no longer resizes the sheet.
 */
static void test_sheet_drag_stops_under_modal(void)
{
    TEST(sheet_drag_stops_under_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    iui_dialog_state dialog = {0};
    float ys[] = {310.f, 280.f, 280.f, 200.f, 200.f};
    float height_before = 0.f;
    for (int frame = 0; frame < 5; frame++) {
        test_mouse_pos(ctx, 400.f, ys[frame]);
        if (frame == 0)
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        if (frame == 2)
            iui_overlay_open(ctx,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                    .state = &dialog,
                                                    .title = "Title",
                                                    .message = "Message",
                                                    .buttons = "OK"});
        iui_begin_frame(ctx, 0.016f);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f})) {
            if (dialog.open)
                iui_overlay_begin(
                    ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                .state = &dialog,
                                                .screen_w = 800.f,
                                                .screen_h = 600.f});
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
        }
        iui_end_frame(ctx);
        if (frame == 1)
            ASSERT_NEAR(sheet.height, 330.f, 0.01f); /* drag follows */
        if (frame == 2)
            height_before = sheet.height;
    }
    ASSERT_NEAR(sheet.height, height_before, 0.01f);
    ASSERT_TRUE(sheet.open);

    free(buffer);
    PASS();
}
#endif

/* The sheet drag is anchored where the handle was pressed: motion delivered
 * with the press already resizes the sheet.
 */
static void test_sheet_drag_from_press_point(void)
{
    TEST(sheet_drag_from_press_point);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    test_mouse_pos(ctx, 400.f, 310.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_pos(ctx, 400.f, 260.f);
    iui_begin_frame(ctx, 0.016f);
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}))
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                               .state = &sheet});
    iui_end_frame(ctx);
    free(buffer);

    ASSERT_NEAR(sheet.height, 350.f, 0.01f);
    PASS();
}

/* Dragging a sheet down to dismiss it keeps its configured height: it reopens
 * at 300px, not at the minimum it was dragged to, and the closing animation
 * starts at the dragged height
 */
static void test_sheet_drag_dismiss_keeps_height(void)
{
    TEST(sheet_drag_dismiss_keeps_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    /* Press on the handle at y=310, drag to the bottom, release */
    float ys[] = {310.f, 600.f, 600.f};
    for (int frame = 0; frame < 3; frame++) {
        test_mouse_pos(ctx, 400.f, ys[frame]);
        if (frame == 0)
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        if (frame == 2)
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.f);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
        iui_end_frame(ctx);
    }
    ASSERT_FALSE(sheet.open);
    ASSERT_NEAR(sheet.height, 300.f, 0.01f);
    ASSERT_NEAR(sheet.height * sheet.anim_progress, sheet.min_height, 0.5f);

    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
    ASSERT_NEAR(sheet.height, 300.f, 0.01f);

    free(buffer);
    PASS();
}

/* Widgets drawn before a standard sheet and covered by it do not receive the
 * click; the sheet's own content does.
 */
static void test_standard_sheet_blocks_widgets_underneath(void)
{
    TEST(standard_sheet_blocks_widgets_underneath);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    iui_rect_t under = {100, 420, 200, 40}; /* inside sheet y 300..600 */
    iui_rect_t beside = {100, 100, 200, 40};

    for (int frame = 0; frame < 2; frame++) {
        test_mouse_pos(ctx, 150.f, frame ? 430.f : 110.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.016f);
        iui_state_t background =
            iui_get_component_state(ctx, frame ? under : beside, false);
        /* Only content outside the sheet is reachable */
        ASSERT_EQ(background, frame ? IUI_STATE_DEFAULT : IUI_STATE_PRESSED);
        ASSERT_TRUE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        if (frame)
            ASSERT_EQ(iui_get_component_state(ctx, under, false),
                      IUI_STATE_PRESSED);
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                               .state = &sheet});
        iui_end_frame(ctx);
    }

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_OVERLAY)
/* The same holds for a standard sheet drawn inside a modal's content (here a
 * full-screen dialog): a widget of that content under the sheet does not
 * receive the click the sheet's content takes.
 */
static void test_standard_sheet_inside_modal_blocks_underneath(void)
{
    TEST(standard_sheet_inside_modal_blocks_underneath);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_fullscreen_dialog_state dialog = {0};
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});
    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    iui_rect_t under = {100, 420, 200, 40}; /* inside sheet y 300..600 */
    iui_rect_t beside = {100, 100, 200, 40};

    for (int frame = 0; frame < 3; frame++) {
        test_mouse_pos(ctx, 150.f, frame ? 430.f : 110.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        iui_begin_frame(ctx, 0.016f);
        ASSERT_TRUE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        iui_state_t background =
            iui_get_component_state(ctx, frame ? under : beside, false);
        ASSERT_EQ(background, frame ? IUI_STATE_DEFAULT : IUI_STATE_PRESSED);
        ASSERT_TRUE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}));
        if (frame)
            ASSERT_EQ(iui_get_component_state(ctx, under, false),
                      IUI_STATE_PRESSED);
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                               .state = &sheet});
        iui_overlay_end(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog});
        iui_end_frame(ctx);
    }

    /* The sheet's region inside the dialog does not leak out of it: with the
     * dialog closed, a widget at the same place outside any modal is free.
     */
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                        .state = &dialog,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f});
        iui_state_t free_state = iui_get_component_state(ctx, under, false);
        iui_end_frame(ctx);
        if (frame)
            ASSERT_EQ(free_state, IUI_STATE_PRESSED);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    }

    free(buffer);
    PASS();
}
#endif

/* A standard sheet drawn in one modal belongs to that modal: when the modal
 * closes and a sibling opened after it moves down into its stack slot, the
 * sheet recorded last frame must not block the sibling's content.
 */
static void test_closed_modal_sheet_does_not_block_sibling(void)
{
    TEST(closed_modal_sheet_does_not_block_sibling);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .open = true, .anim_progress = 1.f};
    iui_rect_t under = {100, 420, 200, 40}; /* inside sheet y 300..600 */

    /* Modal A draws the sheet; sibling B opens after it from outside */
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "a"}));
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "b"}));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);

    /* A closes; B, now alone, takes a press where A's sheet was */
    test_mouse_pos(ctx, 150.f, 430.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "a"}));
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "b"}));
    ASSERT_EQ(iui_get_component_state(ctx, under, false), IUI_STATE_PRESSED);
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_INPUT)
/* A text field covered by a standard sheet does not take focus from a click on
 * the sheet.
 */
static void test_standard_sheet_blocks_textfield_underneath(void)
{
    TEST(standard_sheet_blocks_textfield_underneath);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 500.f, .open = true, .anim_progress = 1.f};
    char text[32] = "abc";
    iui_edit_state edit = {0};
    iui_rect_t field = {0};

    for (int frame = 0; frame < 3; frame++) {
        if (frame == 2) {
            test_mouse_pos(ctx, field.x + 20.f, field.y + field.height * 0.5f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        }
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Main", 0, 200, 400, 200, 0);
        field = iui_get_layout_rect(ctx);
        iui_textfield(ctx, text, sizeof(text), &edit, NULL);
        iui_end_window(ctx);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(field.y > 100.f); /* under the sheet (y 100..600) */
    ASSERT_TRUE(ctx->focused_edit != text);

    free(buffer);
    PASS();
}
#endif

/* A modal sheet blocks everything behind its scrim; a left press on the scrim
 * closes it and is consumed, other buttons do not close it.
 */
static void test_modal_sheet_blocks_and_consumes_scrim_click(void)
{
    TEST(modal_sheet_blocks_and_consumes_scrim_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 300.f, .modal = true, .open = true, .anim_progress = 1.f};
    iui_rect_t background = {100, 100, 200, 40};

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});
    iui_end_frame(ctx);

    /* Right press on the scrim: ignored */
    test_mouse_pos(ctx, 150.f, 110.f);
    test_mouse_buttons(ctx, IUI_MOUSE_RIGHT, IUI_MOUSE_RIGHT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(iui_get_component_state(ctx, background, false),
              IUI_STATE_DEFAULT);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});
    iui_end_frame(ctx);
    ASSERT_TRUE(sheet.open);

    /* Left press on the scrim: closes the sheet and is consumed */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(iui_get_component_state(ctx, background, false),
              IUI_STATE_DEFAULT);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    ASSERT_FALSE(sheet.open);
    ASSERT_EQ(ctx->mouse_pressed & IUI_MOUSE_LEFT, 0);
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A sheet begun inside a smaller window sits at the screen edge: its content
 * below the window takes the pointer
 */
static void test_sheet_in_window_not_clipped_to_it(void)
{
    TEST(sheet_in_window_not_clipped_to_it);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 200.f, .open = true, .anim_progress = 1.f};
    iui_rect_t item = {100.f, 500.f, 50.f, 30.f};
    test_mouse_pos(ctx, 120.f, 510.f);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &sheet,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_state_t state = iui_get_component_state(ctx, item, false);
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &sheet});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(state, IUI_STATE_HOVERED);

    free(buffer);
    PASS();
}

/* A sheet begun inside a window is dragged by its handle outside that window:
 * the handle takes the pointer under the sheet's own clip
 */
static void test_sheet_in_window_drags_by_handle(void)
{
    TEST(sheet_in_window_drags_by_handle);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_sheet_state sheet = {
        .height = 200.f, .open = true, .anim_progress = 1.f};
    /* The sheet top is at y=400, below the 300px window */
    test_mouse_pos(ctx, 100.f, 410.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_pos(ctx, 100.f, 360.f);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    if (iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                        .state = &sheet,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f}))
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                               .state = &sheet});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_NEAR(sheet.height, 250.f, 0.01f);

    free(buffer);
    PASS();
}

/* Runner function */
void run_bottom_sheet_tests(void)
{
    SECTION_BEGIN("Bottom Sheet Component");

    /* State management */
    test_bottom_sheet_init_state();
    test_bottom_sheet_open_close();
    test_bottom_sheet_open_default_height();
    test_bottom_sheet_null_safety();

    /* Rendering */
    test_bottom_sheet_render_closed();
    test_bottom_sheet_render_open();
    test_bottom_sheet_modal();
    test_bottom_sheet_types();

    /* Animation */
    test_bottom_sheet_animation_progress();
    test_bottom_sheet_close_animation();

    /* Interaction */
    test_bottom_sheet_drag_handle();
#if defined(CONFIG_MODULE_OVERLAY)
    test_sheet_drag_stops_under_modal();
#endif
    test_sheet_drag_dismiss_keeps_height();
    test_sheet_drag_from_press_point();
    test_bottom_sheet_scrim_click();
    test_bottom_sheet_content_scroll();

    /* Edge cases */
    test_bottom_sheet_zero_height();
    test_bottom_sheet_full_height();

    /* Overlay blocking */
#if defined(CONFIG_MODULE_OVERLAY)
    test_bottom_sheet_dialog_inside_keeps_layers_balanced();
#endif
    test_standard_sheet_blocks_widgets_underneath();
#if defined(CONFIG_MODULE_OVERLAY)
    test_standard_sheet_inside_modal_blocks_underneath();
#endif
    test_closed_modal_sheet_does_not_block_sibling();
#if defined(CONFIG_MODULE_INPUT)
    test_standard_sheet_blocks_textfield_underneath();
#endif
    test_modal_sheet_blocks_and_consumes_scrim_click();
    test_sheet_in_window_not_clipped_to_it();
    test_sheet_in_window_drags_by_handle();

    SECTION_END();
}
