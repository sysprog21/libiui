/*
 * Per-Frame Field ID Tracking Tests
 *
 * Tests for stale state prevention when widgets are conditionally hidden.
 */

#include "common.h"

#if defined(CONFIG_MODULE_INPUT)
/* A focused text field keeps focus while it is drawn every frame */
static void test_textfield_registration(void)
{
    TEST(textfield_registration);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Test";
    iui_edit_state cursor = {0};

    ctx->focused_edit = text_buf;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(ctx->focused_edit, text_buf);

    free(buffer);
    PASS();
}

/* Test stale textfield state cleared when not rendered */
static void test_textfield_stale_state_cleared(void)
{
    TEST(textfield_stale_state_cleared);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Hello";
    iui_edit_state cursor = {.cursor = 2};

    /* Frame 1: Render textfield and focus it */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Verify textfield is focused */
    ASSERT_EQ(ctx->focused_edit, text_buf);

    /* Frame 2: Do NOT render the textfield (conditionally hidden) */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    /* textfield intentionally not rendered */
    iui_button(ctx, &(iui_button_options) {.label = "Other",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Focused edit should be cleared since textfield wasn't rendered */
    ASSERT_NULL(ctx->focused_edit);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Test slider stale state cleared when not rendered */
static void test_slider_stale_state_cleared(void)
{
    TEST(slider_stale_state_cleared);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    float value = 50.0f;

    /* Frame 1: Render slider and start dragging */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_slider(ctx, &value, 0.0f, 100.0f, 1.0f, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 2: Keep dragging */
    test_mouse_pos(ctx, 220.0f, 150.0f);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    (void) iui_slider(ctx, &value, 0.0f, 100.0f, 1.0f, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 3: Do NOT render the slider (conditionally hidden) */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    /* slider intentionally not rendered */
    iui_button(ctx, &(iui_button_options) {.label = "Other",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Active slider state should be cleared */
    ASSERT_EQ(ctx->slider.active_id & IUI_SLIDER_ID_MASK, 0);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
/* Focus survives frames that draw other fields around the focused one */
static void test_multiple_textfields(void)
{
    TEST(multiple_textfields);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char buf1[32] = "One";
    char buf2[32] = "Two";
    char buf3[32] = "Three";
    iui_edit_state c1 = {0}, c2 = {0}, c3 = {0};

    ctx->focused_edit = buf2;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_textfield(ctx, buf1, sizeof(buf1), &c1, NULL);
    iui_textfield(ctx, buf2, sizeof(buf2), &c2, NULL);
    iui_textfield(ctx, buf3, sizeof(buf3), &c3, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(ctx->focused_edit, buf2);

    free(buffer);
    PASS();
}

/* Test edit_with_selection also registers */
static void test_edit_with_selection_registers(void)
{
    TEST(edit_with_selection_registers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};
    state.cursor = 5;

    ctx->focused_edit = text_buf;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);

    iui_end_frame(ctx);
    ASSERT_EQ(ctx->focused_edit, text_buf);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_SEARCH)
/* Test search_bar registers its buffer for tracking */
static void test_search_bar_registers(void)
{
    TEST(search_bar_registers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char search_buf[64] = "";
    size_t cursor = 0;

    ctx->focused_edit = search_buf;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_search_bar(ctx, search_buf, sizeof(search_buf), &cursor,
                   &(iui_search_bar_options) {.placeholder = "Search..."});
    iui_end_window(ctx);

    iui_end_frame(ctx);
    ASSERT_EQ(ctx->focused_edit, search_buf);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
/* Test textfield_with_selection registers its buffer */
static void test_textfield_with_selection_registers(void)
{
    TEST(textfield_with_selection_registers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Test text";
    iui_edit_state state = {0};
    state.cursor = 4;

    ctx->focused_edit = text_buf;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);

    iui_end_frame(ctx);
    ASSERT_EQ(ctx->focused_edit, text_buf);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_SEARCH)
/* Test focus persists across frames when field is rendered each frame. This
 * test catches bugs where text input widgets fail to register, causing focus to
 * be cleared at frame end.
 */
static void test_search_bar_focus_persists(void)
{
    TEST(search_bar_focus_persists);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char search_buf[64] = "";
    size_t cursor = 0;

    /* Frame 1: Click on search bar to focus it */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_search_bar(ctx, search_buf, sizeof(search_buf), &cursor,
                   &(iui_search_bar_options) {.placeholder = "Search..."});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Verify search bar gained focus */
    ASSERT_EQ(ctx->focused_edit, search_buf);

    /* Frame 2: Render search bar again without clicking */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_search_bar(ctx, search_buf, sizeof(search_buf), &cursor,
                   &(iui_search_bar_options) {.placeholder = "Search..."});
    iui_end_window(ctx);

    /* Focus should persist because search bar registered this frame */
    ASSERT_EQ(ctx->focused_edit, search_buf);
    iui_end_frame(ctx);

    /* Focus should still be maintained after frame end */
    ASSERT_EQ(ctx->focused_edit, search_buf);

    free(buffer);
    PASS();
}
#endif

/* Test that unregistered text field loses focus (negative test). Verifies the
 * tracking system correctly clears stale focus.
 */
static void test_unregistered_field_loses_focus(void)
{
    TEST(unregistered_field_loses_focus);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Test";

    /* Manually set focus without proper registration */
    ctx->focused_edit = text_buf;

    /* Run a frame without rendering the textfield */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    /* Intentionally do NOT render any textfield */
    iui_button(ctx, &(iui_button_options) {.label = "Button",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Focus should be cleared because buffer wasn't registered */
    ASSERT_NULL(ctx->focused_edit);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_SEARCH)
/* Test search_view registers its internal buffer for tracking */
static void test_search_view_registers(void)
{
    TEST(search_view_registers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_search_view_state search = {0};
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search});

    iui_begin_frame(ctx, 1.0f / 60.0f);

    /* Render search view (simulating full screen) */
    bool open = iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                    .state = &search,
                                    .screen_w = 800,
                                    .screen_h = 600,
                                    .placeholder = "Search..."});

    /* Verify it auto-focused */
    ASSERT_EQ(ctx->focused_edit, search.query);

    if (open)
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                               .state = &search});
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
/* Test focus switching between multiple text fields. Verifies that when focus
 * transfers from one field to another via click, both fields remain properly
 * registered with the tracking system. Uses real mouse input to test actual
 * focus handling logic.
 */
static void test_focus_switch_between_fields(void)
{
    TEST(focus_switch_between_fields);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char buf1[32] = "Field 1";
    char buf2[32] = "Field 2";
    iui_edit_state c1 = {0}, c2 = {0};

    /* Frame 1: Click on field 1 to focus it. Window at (0,0), field 1 starts
     * after title bar (~40dp). Click at y=60 should hit field 1 (height=56dp,
     * so field 1 is ~40-96).
     */
    test_mouse_pos(ctx, 150.0f, 60.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 300, 300, 0);
    iui_textfield(ctx, buf1, sizeof(buf1), &c1, NULL);
    iui_textfield(ctx, buf2, sizeof(buf2), &c2, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Verify Field 1 has focus */
    ASSERT_EQ(ctx->focused_edit, buf1);

    /* Frame 2: Click on field 2 to transfer focus. Field 2 is after field 1;
     * click past ~96dp at y=119.
     */
    test_mouse_pos(ctx, 150.0f, 119.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 300, 300, 0);
    iui_textfield(ctx, buf1, sizeof(buf1), &c1, NULL);
    iui_textfield(ctx, buf2, sizeof(buf2), &c2, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Focus should have transferred to buf2 via actual click handling */
    ASSERT_EQ(ctx->focused_edit, buf2);

    free(buffer);
    PASS();
}

/* Test that disabled field clears focus when rendered as disabled */
static void test_disabled_field_clears_focus(void)
{
    TEST(disabled_field_clears_focus);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char buf[32] = "Text";
    iui_edit_state cursor = {0};

    /* Frame 1: Click to focus the field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, buf, sizeof(buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    ASSERT_EQ(ctx->focused_edit, buf);

    /* Frame 2: Same field, but now disabled */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield_options opts = {.disabled = true};
    iui_textfield(ctx, buf, sizeof(buf), &cursor, &opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Focus should be NULL because the field became disabled */
    ASSERT_NULL(ctx->focused_edit);


    free(buffer);
    PASS();
}

/* Test that read-only field clears focus when rendered as read_only */
static void test_read_only_field_ignores_typing(void)
{
    TEST(read_only_field_ignores_typing);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char buf[32] = "Text";
    iui_edit_state cursor = {0};

    /* Frame 1: Click to focus the field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, buf, sizeof(buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    ASSERT_EQ(ctx->focused_edit, buf);

    /* Frame 2: Same field, now read_only, receives a character. It keeps focus
     * for selection but neither edits nor consumes the input.
     */
    test_char(ctx, 'x');
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield_options opts = {.read_only = true};
    iui_value_result r = iui_textfield(ctx, buf, sizeof(buf), &cursor, &opts);
    ASSERT_EQ(ctx->char_input, 'x');
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(r.changed);
    ASSERT_STR_EQ(buf, "Text");
    ASSERT_EQ(ctx->focused_edit, buf);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Test slider active state is cleared when slider not rendered */
static void test_slider_unrendered_clears_active(void)
{
    TEST(slider_unrendered_clears_active);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    float value = 50.0f;

    /* Frame 1: Render slider and start interaction */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_slider(ctx, &value, 0.0f, 100.0f, 1.0f, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 2: Keep mouse down, slider should be active */
    test_mouse_pos(ctx, 220.0f, 150.0f);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    (void) iui_slider(ctx, &value, 0.0f, 100.0f, 1.0f, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 3: Do NOT render the slider */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    /* slider intentionally not rendered */
    iui_button(ctx, &(iui_button_options) {.label = "Other",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Active slider should be cleared */
    ASSERT_EQ(ctx->slider.active_id & IUI_SLIDER_ID_MASK, 0);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
/* Test field skipped for one frame then re-rendered retains ability to focus */
static void test_rerender_after_skip_frame(void)
{
    TEST(rerender_after_skip_frame);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char buf[32] = "Test";
    iui_edit_state cursor = {0};

    /* Frame 1: Render and focus textfield */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, buf, sizeof(buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    ASSERT_EQ(ctx->focused_edit, buf);

    /* Frame 2: Skip rendering textfield - focus should be cleared */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_button(ctx, &(iui_button_options) {.label = "Other",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_NULL(ctx->focused_edit);

    /* Frame 3: Re-render textfield and click to refocus */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, buf, sizeof(buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Should be able to regain focus after being re-rendered */
    ASSERT_EQ(ctx->focused_edit, buf);

    free(buffer);
    PASS();
}

/* Focus survives however many fields a frame draws. A bounded registration
 * table used to drop fields past its capacity and then clear their focus.
 */
static void test_many_textfields_stress(void)
{
    TEST(many_textfields_stress);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    enum { NUM_FIELDS = 40, FOCUSED = 35 };
    char bufs[NUM_FIELDS][16];
    iui_edit_state cursors[NUM_FIELDS] = {{0}};
    for (int i = 0; i < NUM_FIELDS; i++)
        snprintf(bufs[i], sizeof(bufs[i]), "Field %d", i);

    ctx->focused_edit = bufs[FOCUSED];
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 800, 30000, 0);
    for (int i = 0; i < NUM_FIELDS; i++)
        iui_textfield(ctx, bufs[i], sizeof(bufs[i]), &cursors[i], NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(ctx->focused_edit, bufs[FOCUSED]);

    free(buffer);
    PASS();
}
#endif

/* Test Suite Runner */

void run_field_tracking_tests(void)
{
    SECTION_BEGIN("Field Tracking");
#if defined(CONFIG_MODULE_INPUT)
    test_textfield_registration();
    test_textfield_stale_state_cleared();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_slider_stale_state_cleared();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_multiple_textfields();
    test_edit_with_selection_registers();
#endif
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_registers();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_textfield_with_selection_registers();
#endif
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_focus_persists();
#endif
    test_unregistered_field_loses_focus();
#if defined(CONFIG_MODULE_SEARCH)
    test_search_view_registers();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_focus_switch_between_fields();
    test_disabled_field_clears_focus();
    test_read_only_field_ignores_typing();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_slider_unrendered_clears_active();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_rerender_after_skip_frame();
    test_many_textfields_stress();
#endif
    SECTION_END();
}
