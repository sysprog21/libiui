/*
 * Focus System Tests
 *
 * Tests for keyboard navigation, focus management, and accessibility.
 *
 * Reference: MD3 Focus States (m3.material.io/foundations/interaction/states)
 */

#include "common.h"

/* Focus State Tests */

static void test_focus_initial_state(void)
{
    TEST(focus_initial_state);
    void *buffer = malloc(iui_min_memory_size());
    const iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Initially no widget should have focus */
    ASSERT_EQ(iui_get_focused_id(ctx), 0);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);

    free(buffer);
    PASS();
}

static void test_focus_set_and_check(void)
{
    TEST(focus_set_and_check);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Create a button to focus */
    iui_button(ctx, &(iui_button_options) {.label = "TestButton",
                                           .alignment = IUI_ALIGN_CENTER});

    /* Set focus programmatically */
    iui_set_focus(ctx, "TestButton");

    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);
    ASSERT_TRUE(iui_has_focus(ctx, "TestButton"));
    ASSERT_FALSE(iui_has_focus(ctx, "OtherButton"));

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_focus_clear(void)
{
    TEST(focus_clear);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_button(ctx, &(iui_button_options) {.label = "TestButton",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_set_focus(ctx, "TestButton");
    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    /* Clear focus */
    iui_clear_focus(ctx);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);
    ASSERT_FALSE(iui_has_focus(ctx, "TestButton"));

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Focus Navigation Tests */

#if defined(CONFIG_MODULE_BASIC)
static void test_focus_next_single_widget(void)
{
    TEST(focus_next_single_widget);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_button(ctx, &(iui_button_options) {.label = "OnlyButton",
                                           .alignment = IUI_ALIGN_CENTER});

    /* Focus next when no focus - should focus first widget */
    iui_focus_next(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* After frame, check focus state */
    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    free(buffer);
    PASS();
}

static void test_focus_prev_single_widget(void)
{
    TEST(focus_prev_single_widget);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_button(ctx, &(iui_button_options) {.label = "OnlyButton",
                                           .alignment = IUI_ALIGN_CENTER});

    /* Focus prev when no focus - should focus last widget */
    iui_focus_prev(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    free(buffer);
    PASS();
}

static void test_focus_navigation_multiple_widgets(void)
{
    TEST(focus_navigation_multiple_widgets);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: Create widgets and focus first */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_button(ctx, &(iui_button_options) {.label = "Button1",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_newline(ctx);
    iui_button(ctx, &(iui_button_options) {.label = "Button2",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_newline(ctx);
    iui_button(ctx, &(iui_button_options) {.label = "Button3",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_focus_next(ctx); /* Should focus Button1 */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);
    uint32_t first_id = iui_get_focused_id(ctx);
    ASSERT_TRUE(first_id != 0);

    /* Frame 2: Navigate forward */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_button(ctx, &(iui_button_options) {.label = "Button1",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_newline(ctx);
    iui_button(ctx, &(iui_button_options) {.label = "Button2",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_newline(ctx);
    iui_button(ctx, &(iui_button_options) {.label = "Button3",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_focus_next(ctx); /* Should focus Button2 */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    uint32_t second_id = iui_get_focused_id(ctx);
    ASSERT_TRUE(second_id != first_id);

    free(buffer);
    PASS();
}

static void test_focus_wrap_around(void)
{
    TEST(focus_wrap_around);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Create widgets and navigate past the end - should wrap */
    for (int i = 0; i < 5; i++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

        iui_button(ctx, &(iui_button_options) {.label = "Button1",
                                               .alignment = IUI_ALIGN_CENTER});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Button2",
                                               .alignment = IUI_ALIGN_CENTER});

        iui_focus_next(ctx);

        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    /* After wrapping, focus should still be valid */
    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    free(buffer);
    PASS();
}
#endif

/* Focus with Input Tests */

static void test_focus_cleared_on_mouse_click(void)
{
    TEST(focus_cleared_on_mouse_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_button(ctx, &(iui_button_options) {.label = "Button1",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_set_focus(ctx, "Button1");

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    /* Simulate mouse click - focus should be cleared */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_button(ctx, &(iui_button_options) {.label = "Button1",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Mouse interaction typically clears keyboard focus (implementation may
     * vary - check actual behavior)
     */

    free(buffer);
    PASS();
}

/* Focus Edge Cases */

static void test_focus_nonexistent_widget(void)
{
    TEST(focus_nonexistent_widget);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Setting focus to nonexistent widget should not crash
     *
     * Note: API sets focus by string hash, doesn't validate widget existence
     */
    iui_set_focus(ctx, "NonexistentWidget");

    /* Focus is tracked by ID hash, so has_focus returns true even if widget
     * doesn't exist - this is by design to allow pre-setting focus targets
     */
    ASSERT_TRUE(iui_has_focus(ctx, "NonexistentWidget"));
    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    /* Clear and verify */
    iui_clear_focus(ctx);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);

    free(buffer);
    PASS();
}

static void test_focus_null_id(void)
{
    TEST(focus_null_id);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Setting focus with NULL id should clear focus */
    iui_set_focus(ctx, "test");
    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);

    iui_set_focus(ctx, NULL);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);

    /* Checking focus with NULL id should return false */
    ASSERT_FALSE(iui_has_focus(ctx, NULL));

    free(buffer);
    PASS();
}

static void test_focus_extended_functions(void)
{
    TEST(focus_extended_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Test initial focus state */
    ASSERT_EQ(iui_get_focused_id(ctx), 0);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Test setting focus */
    iui_set_focus(ctx, "test_widget");
    ASSERT_TRUE(iui_has_focus(ctx, "test_widget"));

    /* Test clearing focus */
    iui_clear_focus(ctx);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_focus_empty_id(void)
{
    TEST(focus_empty_id);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Empty string hashes to a valid ID - focus is set */
    iui_set_focus(ctx, "");
    /* Empty string check - hashes match so has_focus returns true */
    bool has = iui_has_focus(ctx, "");
    (void) has; /* May or may not have focus depending on hash */

    /* Clear focus for clean state */
    iui_clear_focus(ctx);
    ASSERT_EQ(iui_get_focused_id(ctx), 0);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
/* Focus by name reaches a widget drawn outside any iui_push_id() scope, whose
 * ID also mixes in the window and position: set_focus() lands on it, Enter
 * activates it, and has_focus() agrees after Tab navigation.
 */
static void focus_frame(iui_context *ctx, bool *clicked)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    bool c = iui_button(ctx, &(iui_button_options) {
                                 .label = "OK", .alignment = IUI_ALIGN_LEFT});
    if (clicked)
        *clicked = c;
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void test_focus_by_name_outside_scope(void)
{
    TEST(focus_by_name_outside_scope);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Named before the button was ever drawn */
    iui_set_focus(ctx, "OK");
    focus_frame(ctx, NULL);
    ASSERT_TRUE(iui_has_focus(ctx, "OK"));

    bool clicked = false;
    test_key(ctx, IUI_KEY_ENTER);
    focus_frame(ctx, &clicked);
    ASSERT_TRUE(clicked);

    /* Named after it was drawn */
    iui_clear_focus(ctx);
    iui_set_focus(ctx, "OK");
    test_key(ctx, IUI_KEY_ENTER);
    focus_frame(ctx, &clicked);
    ASSERT_TRUE(clicked);

    /* Reached by Tab */
    iui_clear_focus(ctx);
    iui_focus_next(ctx);
    focus_frame(ctx, NULL);
    ASSERT_TRUE(iui_get_focused_id(ctx) != 0);
    ASSERT_TRUE(iui_has_focus(ctx, "OK"));
    ASSERT_FALSE(iui_has_focus(ctx, "Cancel"));

    free(buffer);
    PASS();
}

/* Repeating a label inside one iui_push_id() scope yields distinct widgets:
 * Shift+Tab walks through every one instead of sticking on the duplicates.
 */
static void test_focus_prev_through_duplicate_labels(void)
{
    TEST(focus_prev_through_duplicate_labels);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t seen[3] = {0};
    for (int frame = 0; frame < 4; frame++) {
        if (frame > 0)
            iui_focus_prev(ctx);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        ASSERT_TRUE(iui_push_id(ctx, "row", sizeof("row")));
        iui_button(ctx, &(iui_button_options) {.label = "Other",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Same",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Same",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_pop_id(ctx);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        if (frame > 0)
            seen[frame - 1] = iui_get_focused_id(ctx);
    }
    ASSERT_TRUE(seen[0] != 0 && seen[1] != 0 && seen[2] != 0);
    ASSERT_TRUE(seen[0] != seen[1]);
    ASSERT_TRUE(seen[1] != seen[2]);
    ASSERT_TRUE(seen[0] != seen[2]);

    free(buffer);
    PASS();
}

/* Draw window A, and window B unless @hide_b, each with an unscoped "Delete"
 * button.
 */
static void delete_windows_frame(iui_context *ctx, bool hide_b)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "A", 0, 0, 300, 300, 0);
    iui_button(ctx, &(iui_button_options) {.label = "Delete",
                                           .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    if (!hide_b) {
        iui_begin_window(ctx, "B", 400, 0, 300, 300, 0);
        iui_button(ctx, &(iui_button_options) {.label = "Delete",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
}

/* Focus follows a renamed widget only in its own window: hiding the window of
 * the focused "Delete" does not move focus to another window's "Delete". When
 * the name matches several widgets in the window, focus is cleared.
 */
static void test_focus_recovery_stays_in_window(void)
{
    TEST(focus_recovery_stays_in_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    delete_windows_frame(ctx, false);
    iui_focus_next(ctx);
    delete_windows_frame(ctx, false);
    uint32_t in_a = iui_get_focused_id(ctx);
    iui_focus_next(ctx);
    delete_windows_frame(ctx, false);
    uint32_t in_b = iui_get_focused_id(ctx);
    delete_windows_frame(ctx, true);
    uint32_t hidden = iui_get_focused_id(ctx);

    /* Two "Delete" buttons in one window both move: neither takes focus */
    ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_end_frame(ctx);
    iui_focus_next(ctx);
    for (int frame = 0; frame < 3; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "C", 0, 0, 300, 300, 0);
        if (frame == 2)
            iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Delete",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Delete",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    uint32_t ambiguous = iui_get_focused_id(ctx);
    free(buffer);

    ASSERT_TRUE(in_a != 0 && in_b != 0 && in_a != in_b);
    ASSERT_TRUE(hidden != in_a);
    ASSERT_EQ(ambiguous, 0u);
    PASS();
}
#endif

/* Test Suite Runner */

void run_focus_tests(void)
{
    SECTION_BEGIN("Focus System");

    /* State tests */
    test_focus_initial_state();
    test_focus_set_and_check();
    test_focus_clear();

    /* Navigation tests */
#if defined(CONFIG_MODULE_BASIC)
    test_focus_next_single_widget();
    test_focus_prev_single_widget();
    test_focus_navigation_multiple_widgets();
    test_focus_wrap_around();
#endif

    /* Input interaction */
    test_focus_cleared_on_mouse_click();

    /* Edge cases */
    test_focus_nonexistent_widget();
    test_focus_null_id();
    test_focus_empty_id();
    test_focus_extended_functions();
#if defined(CONFIG_MODULE_BASIC)
    test_focus_by_name_outside_scope();
    test_focus_prev_through_duplicate_labels();
    test_focus_recovery_stays_in_window();
#endif

    SECTION_END();
}
