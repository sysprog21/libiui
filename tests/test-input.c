/*
 * Input Handling Tests
 *
 * Tests for mouse, keyboard, and button state handling.
 */

#include "common.h"
#include "port.h"

/* Mouse Input Tests */

static void test_mouse_negative_coords(void)
{
    TEST(mouse_negative_coords);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_pos(ctx, -100.0f, -50.0f);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_button(ctx, &(iui_button_options) {.label = "Test",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_mouse_large_coords(void)
{
    TEST(mouse_large_coords);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_pos(ctx, 100000.0f, 100000.0f);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_button(ctx, &(iui_button_options) {.label = "Test",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Keyboard Input Tests */

static void test_keyboard_edit_navigation(void)
{
    TEST(keyboard_edit_navigation);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Hello";
    iui_edit_state cursor = {.cursor = 2};

    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Test Home key */
    test_key(ctx, IUI_KEY_HOME);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(cursor.cursor, 0);

    /* Test End key */
    test_key(ctx, IUI_KEY_END);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(cursor.cursor, strlen(text_buf));

    free(buffer);
    PASS();
}

static void test_keyboard_word_navigation(void)
{
    TEST(keyboard_word_navigation);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "hello world test";
    iui_edit_state cursor = {0};

    /* Focus the edit field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* The focusing click placed the caret; start from the beginning */
    cursor = (iui_edit_state) {0};

    /* Test Ctrl+Right: move to next word boundary */
    test_modifiers(ctx, IUI_MOD_CTRL);
    test_key(ctx, IUI_KEY_RIGHT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(cursor.cursor, 6); /* After "hello " */

    /* Test Ctrl+Right again: move to next word */
    test_key(ctx, IUI_KEY_RIGHT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(cursor.cursor, 12); /* After "world " */

    /* Test Ctrl+Left: move to previous word boundary */
    test_key(ctx, IUI_KEY_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(cursor.cursor, 6); /* Back to start of "world" */

    /* Clear modifiers and verify normal navigation */
    test_modifiers(ctx, IUI_MOD_NONE);
    test_key(ctx, IUI_KEY_RIGHT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(cursor.cursor, 7); /* Single character movement */

    free(buffer);
    PASS();
}

static void test_keyboard_delete_at_end(void)
{
    TEST(keyboard_delete_at_end);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Hello";
    iui_edit_state cursor = {.cursor = 5};

    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    test_key(ctx, IUI_KEY_DELETE);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_EQ(strcmp(text_buf, "Hello"), 0);

    free(buffer);
    PASS();
}

static void test_keyboard_backspace_at_start(void)
{
    TEST(keyboard_backspace_at_start);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[32] = "Hello";
    iui_edit_state cursor = {0};

    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* The focusing click placed the caret; move it to the start */
    cursor = (iui_edit_state) {0};

    test_key(ctx, IUI_KEY_BACKSPACE);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_EQ(strcmp(text_buf, "Hello"), 0);
    ASSERT_EQ(cursor.cursor, 0);

    free(buffer);
    PASS();
}

/* Text Selection Tests */

static void test_edit_state_initialization(void)
{
    TEST(edit_state_initialization);
    iui_edit_state state = {0};

    /* Verify zero initialization */
    ASSERT_EQ(state.cursor, 0);
    ASSERT_EQ(state.selection_start, 0);
    ASSERT_EQ(state.selection_end, 0);
    ASSERT_EQ(state.scroll_offset, 0.0f);
    ASSERT_EQ(state.last_click_count, 0);
    ASSERT_EQ(state.is_dragging, false);

    PASS();
}

static void test_edit_with_selection_basic(void)
{
    TEST(edit_with_selection_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};
    state.cursor = 5;

    /* Focus the edit field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Verify state is maintained */
    ASSERT_EQ(strcmp(text_buf, "Hello World"), 0);

    free(buffer);
    PASS();
}

static void test_shift_arrow_selection(void)
{
    TEST(shift_arrow_selection);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};
    state.cursor = 5;
    state.selection_start = 5;
    state.selection_end = 5;

    /* Focus the edit field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Test Shift+Right: extend selection right */
    test_modifiers(ctx, IUI_MOD_SHIFT);
    test_key(ctx, IUI_KEY_RIGHT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Selection should now span one character */
    ASSERT_TRUE(state.selection_start != state.selection_end ||
                state.cursor != 5);

    /* Test Shift+Left: extend selection left */
    state.cursor = 5;
    state.selection_start = 5;
    state.selection_end = 5;
    test_key(ctx, IUI_KEY_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(state.selection_start != state.selection_end ||
                state.cursor != 5);

    test_modifiers(ctx, IUI_MOD_NONE);

    free(buffer);
    PASS();
}

static void test_shift_home_end_selection(void)
{
    TEST(shift_home_end_selection);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};
    state.cursor = 5;
    state.selection_start = 5;
    state.selection_end = 5;

    /* Focus the edit field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Test Shift+End: select to end */
    test_modifiers(ctx, IUI_MOD_SHIFT);
    test_key(ctx, IUI_KEY_END);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Selection should span from original cursor to end */
    ASSERT_EQ(state.cursor, strlen(text_buf));
    ASSERT_EQ(state.selection_end, strlen(text_buf));

    /* Test Shift+Home: select to start */
    state.cursor = 5;
    state.selection_start = 5;
    state.selection_end = 5;
    test_key(ctx, IUI_KEY_HOME);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_EQ(state.cursor, 0);
    ASSERT_EQ(state.selection_start, 0);

    test_modifiers(ctx, IUI_MOD_NONE);

    free(buffer);
    PASS();
}

/* Press @key with @mods on @state through the shared edit core */
static void edit_key(iui_context *ctx,
                     char *text,
                     iui_edit_state *state,
                     int key,
                     uint8_t mods)
{
    size_t len = strlen(text);
    ctx->key_pressed = key;
    ctx->modifiers = mods;
    ctx->char_input = 0;
    iui_edit_process(ctx, text, 64, &len, state);
    iui_edit_normalize(state);
}

/* Typing a character over a selection that holds exactly that character edits
 * nothing: the text is the same, so it is not reported as modified
 */
static void test_edit_same_character_replace_is_not_a_change(void)
{
    TEST(edit_same_character_replace_is_not_a_change);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[64] = "abc";
    size_t len = 3;
    iui_edit_state sel = {
        .cursor = 2, .selection_start = 1, .selection_end = 2};
    ctx->key_pressed = IUI_KEY_NONE;
    ctx->char_input = 'b';
    ASSERT_FALSE(iui_edit_process(ctx, text, sizeof(text), &len, &sel));
    ASSERT_STR_EQ(text, "abc");
    ASSERT_EQ(len, 3);
    ASSERT_EQ(sel.cursor, 2);
    ASSERT_EQ(sel.selection_start, sel.selection_end);

    /* A different character, and a longer one, still change the text */
    sel = (iui_edit_state) {
        .cursor = 2, .selection_start = 1, .selection_end = 2};
    ctx->char_input = 'x';
    ASSERT_TRUE(iui_edit_process(ctx, text, sizeof(text), &len, &sel));
    ASSERT_STR_EQ(text, "axc");
    sel = (iui_edit_state) {
        .cursor = 2, .selection_start = 1, .selection_end = 2};
    ctx->char_input = 0xE9;
    ASSERT_TRUE(iui_edit_process(ctx, text, sizeof(text), &len, &sel));
    ASSERT_EQ(len, 4);
    ctx->char_input = 0;

    free(buffer);
    PASS();
}

/* Found by fuzz-text: a delete that leaves a lead byte beside continuation
 * bytes that were cut off from it joins them into one code point. The caret
 * that sat between them must not stay inside the new one.
 */
static void test_fuzz_text_delete_joins_sequence(void)
{
    TEST(fuzz_text_delete_joins_sequence);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* F0 88 is a lead cut short by 'A', and 87 a stray continuation byte: the
     * units are [F0 88] [A] [87]. Without the 'A' they are one.
     */
    char text[64] =
        "\xF0\x88"
        "A\x87";
    iui_edit_state s = {.cursor = 2, .selection_start = 2, .selection_end = 2};
    edit_key(ctx, text, &s, IUI_KEY_DELETE, 0);
    ASSERT_EQ(strlen(text), 3u);
    ASSERT_EQ(s.cursor, 0u);
    ASSERT_EQ(s.selection_start, 0u);
    ASSERT_EQ(s.selection_end, 0u);

    char back[64] =
        "\xF0\x88"
        "A\x87";
    iui_edit_state b = {.cursor = 3, .selection_start = 3, .selection_end = 3};
    edit_key(ctx, back, &b, IUI_KEY_BACKSPACE, 0);
    ASSERT_EQ(strlen(back), 3u);
    ASSERT_EQ(b.cursor, 0u);
    ASSERT_EQ(b.selection_start, 0u);
    ASSERT_EQ(b.selection_end, 0u);

    /* A selection that is deleted joins them the same way */
    char sel[64] =
        "\xF0\x88"
        "AB\x87";
    iui_edit_state d = {.cursor = 4, .selection_start = 2, .selection_end = 4};
    edit_key(ctx, sel, &d, IUI_KEY_DELETE, 0);
    ASSERT_EQ(strlen(sel), 3u);
    ASSERT_EQ(d.cursor, 0u);
    ASSERT_EQ(d.selection_start, 0u);
    ASSERT_EQ(d.selection_end, 0u);

    free(buffer);
    PASS();
}

/* Shift selection keeps its anchor: moving the cursor across it selects from
 * the anchor to the cursor, not from the old far edge
 */
static void test_shift_selection_keeps_anchor(void)
{
    TEST(shift_selection_keeps_anchor);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[64] = "hello world";
    iui_edit_state s = {.cursor = 5, .selection_start = 5, .selection_end = 5};
    edit_key(ctx, text, &s, IUI_KEY_RIGHT, IUI_MOD_SHIFT);
    edit_key(ctx, text, &s, IUI_KEY_RIGHT, IUI_MOD_SHIFT);
    ASSERT_EQ(s.selection_start, 5);
    ASSERT_EQ(s.selection_end, 7);
    edit_key(ctx, text, &s, IUI_KEY_HOME, IUI_MOD_SHIFT);
    ASSERT_EQ(s.selection_start, 0);
    ASSERT_EQ(s.selection_end, 5);
    ASSERT_EQ(s.cursor, 0);
    edit_key(ctx, text, &s, IUI_KEY_END, IUI_MOD_SHIFT);
    ASSERT_EQ(s.selection_start, 5);
    ASSERT_EQ(s.selection_end, 11);

    /* Anchor 3, cursor 4: a word jump left crosses the anchor */
    s = (iui_edit_state) {
        .cursor = 3, .selection_start = 3, .selection_end = 3};
    edit_key(ctx, text, &s, IUI_KEY_RIGHT, IUI_MOD_SHIFT);
    edit_key(ctx, text, &s, IUI_KEY_LEFT, IUI_MOD_SHIFT | IUI_MOD_CTRL);
    ASSERT_EQ(s.selection_start, 0);
    ASSERT_EQ(s.selection_end, 3);
    ASSERT_EQ(s.cursor, 0);

    /* End without Shift drops the selection at the end */
    edit_key(ctx, text, &s, IUI_KEY_END, IUI_MOD_NONE);
    ASSERT_EQ(s.selection_start, 11);
    ASSERT_EQ(s.selection_end, 11);

    free(buffer);
    PASS();
}

static void test_delete_selection(void)
{
    TEST(delete_selection);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};

    /* Focus the edit field first */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Release mouse to end click and clear mouse_held/is_dragging */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Now set selection state after focus is established and mouse released */
    state.cursor = 8;
    state.selection_start = 5; /* Select " Wor" */
    state.selection_end = 9;

    /* Press backspace to delete selection */
    test_key(ctx, IUI_KEY_BACKSPACE);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    bool modified =
        iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL).changed;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(modified);
    ASSERT_EQ(strcmp(text_buf, "Hellold"), 0);
    ASSERT_EQ(state.cursor, 5);
    ASSERT_EQ(state.selection_start,
              state.selection_end); /* Selection cleared */

    free(buffer);
    PASS();
}

static void test_type_replaces_selection(void)
{
    TEST(type_replaces_selection);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};

    /* Focus the edit field first */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Release mouse to end click and clear mouse_held/is_dragging */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Now set selection state after focus is established and mouse released */
    state.cursor = 5;
    state.selection_start = 0; /* Select entire "Hello" */
    state.selection_end = 5;

    /* Type 'X' to replace selection */
    test_char(ctx, 'X');
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    bool modified =
        iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL).changed;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(modified);
    ASSERT_EQ(strcmp(text_buf, "X World"), 0);
    ASSERT_EQ(state.cursor, 1);
    ASSERT_EQ(state.selection_start, state.selection_end);

    state.selection_start = 0;
    state.selection_end = 1;
    test_char(ctx, 0x1F600);
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0));
    ASSERT_FALSE(
        iui_textfield(ctx, text_buf, strlen(text_buf) + 1, &state, NULL)
            .changed);
    ASSERT_STR_EQ(text_buf, "X World");
    ASSERT_EQ(state.selection_start, 0);
    ASSERT_EQ(state.selection_end, 1);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* DEL is a control character, not text */
    state.selection_start = state.selection_end = state.cursor = 1;
    test_char(ctx, 127);
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0));
    ASSERT_FALSE(
        iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL).changed);
    ASSERT_STR_EQ(text_buf, "X World");
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_selection_constants(void)
{
    TEST(selection_constants);

    /* Verify MD3 selection highlight opacity (40%) */
    ASSERT_EQ(IUI_SELECTION_ALPHA, 0x66); /* 40% ≈ 102/255 */

    /* Verify double/triple click timing */
    ASSERT_TRUE(IUI_DOUBLE_CLICK_TIME > 0.0f);
    ASSERT_TRUE(IUI_TRIPLE_CLICK_TIME > 0.0f);

    PASS();
}

/* A press that the pointer moves on from within the same frame places the caret
 * where it was pressed, not where the pointer ended up: a held button then
 * selects from there.
 */
static void test_textfield_caret_at_press(void)
{
    TEST(textfield_caret_at_press);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[32] = "Hello World";
    iui_edit_state state = {0};
    iui_rect_t field = {0};
    for (int frame = 0; frame < 2; frame++) {
        if (frame == 1) {
            /* Press just inside the text start, then move far right */
            test_mouse_pos(ctx, field.x + 18.f, field.y + 28.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
            test_mouse_pos(ctx, field.x + field.width - 4.f, field.y + 28.f);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 200, 0);
        field = iui_get_layout_rect(ctx);
        iui_textfield(ctx, text, sizeof(text), &state, NULL);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    /* The pointer still holds the button, so the move selects from there */
    size_t anchor = state.selection_start < state.selection_end
                        ? state.selection_start
                        : state.selection_end;
    ASSERT_TRUE(anchor < 3);

    free(buffer);
    PASS();
}

static void test_textfield_with_selection(void)
{
    TEST(textfield_with_selection);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Test Input";
    iui_edit_state state = {0};
    state.cursor = 4;

    iui_textfield_options opts = {
        .style = IUI_TEXTFIELD_FILLED,
        .placeholder = "Enter text...",
    };

    /* Focus the edit field */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_value_result result =
        iui_textfield(ctx, text_buf, sizeof(text_buf), &state, &opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Verify field was rendered without crash */
    ASSERT_EQ(strcmp(text_buf, "Test Input"), 0);
    (void) result; /* Suppress unused warning */

    free(buffer);
    PASS();
}

/* UTF-8 String Handling Tests */

static void test_utf8_codepoint_length(void)
{
    TEST(utf8_codepoint_length);

    /* ASCII: 1 byte */
    ASSERT_EQ(iui_utf8_codepoint_len('A'), 1);
    ASSERT_EQ(iui_utf8_codepoint_len(' '), 1);
    ASSERT_EQ(iui_utf8_codepoint_len(0x7F), 1);

    /* 2-byte sequences (110xxxxx): Latin Extended, Greek, etc. */
    ASSERT_EQ(iui_utf8_codepoint_len(0xC3), 2); /* é, ñ, etc. */
    ASSERT_EQ(iui_utf8_codepoint_len(0xCE), 2); /* Greek */

    /* 3-byte sequences (1110xxxx): CJK, most Unicode */
    ASSERT_EQ(iui_utf8_codepoint_len(0xE4), 3); /* Chinese */
    ASSERT_EQ(iui_utf8_codepoint_len(0xE3), 3); /* Japanese */

    /* 4-byte sequences (11110xxx): Emoji, rare scripts */
    ASSERT_EQ(iui_utf8_codepoint_len(0xF0), 4); /* Emoji */

    /* Continuation bytes and invalid: treat as single */
    ASSERT_EQ(iui_utf8_codepoint_len(0x80), 1); /* Continuation */
    ASSERT_EQ(iui_utf8_codepoint_len(0xFE), 1); /* Invalid */

    PASS();
}

static void test_utf8_continuation_detection(void)
{
    TEST(utf8_continuation_detection);

    /* Continuation bytes: 10xxxxxx (0x80-0xBF) */
    ASSERT_TRUE(iui_utf8_is_continuation(0x80));
    ASSERT_TRUE(iui_utf8_is_continuation(0x8F));
    ASSERT_TRUE(iui_utf8_is_continuation(0xBF));

    /* Non-continuation bytes */
    ASSERT_FALSE(iui_utf8_is_continuation(0x00)); /* ASCII NUL */
    ASSERT_FALSE(iui_utf8_is_continuation('A'));  /* ASCII */
    ASSERT_FALSE(iui_utf8_is_continuation(0x7F)); /* DEL */
    ASSERT_FALSE(iui_utf8_is_continuation(0xC0)); /* 2-byte lead */
    ASSERT_FALSE(iui_utf8_is_continuation(0xE0)); /* 3-byte lead */
    ASSERT_FALSE(iui_utf8_is_continuation(0xF0)); /* 4-byte lead */

    PASS();
}

static void test_utf8_navigation(void)
{
    TEST(utf8_navigation);

    /* Test string: "Café日本" = C a f é (2b) 日 (3b) 本 (3b)
     *
     * Bytes: C(1) a(1) f(1) é(C3 A9) 日(E6 97 A5) 本(E6 9C AC)
     */
    const char *s = "Caf\xC3\xA9\xE6\x97\xA5\xE6\x9C\xAC";
    size_t len = strlen(s); /* 12 bytes */

    /* Forward navigation */
    size_t pos = 0;
    pos = iui_utf8_next(s, pos, len); /* After C */
    ASSERT_EQ(pos, 1);
    pos = iui_utf8_next(s, pos, len); /* After a */
    ASSERT_EQ(pos, 2);
    pos = iui_utf8_next(s, pos, len); /* After f */
    ASSERT_EQ(pos, 3);
    pos = iui_utf8_next(s, pos, len); /* After é (skip 2 bytes) */
    ASSERT_EQ(pos, 5);
    pos = iui_utf8_next(s, pos, len); /* After 日 (skip 3 bytes) */
    ASSERT_EQ(pos, 8);
    pos = iui_utf8_next(s, pos, len); /* After 本 (skip 3 bytes) */
    ASSERT_EQ(pos, 11);
    pos = iui_utf8_next(s, pos, len); /* At end - stays at len */
    ASSERT_EQ(pos, len);

    /* Backward navigation */
    pos = len;
    pos = iui_utf8_prev(s, pos); /* Before 本 */
    ASSERT_EQ(pos, 8);
    pos = iui_utf8_prev(s, pos); /* Before 日 */
    ASSERT_EQ(pos, 5);
    pos = iui_utf8_prev(s, pos); /* Before é */
    ASSERT_EQ(pos, 3);
    pos = iui_utf8_prev(s, pos); /* Before f */
    ASSERT_EQ(pos, 2);
    pos = iui_utf8_prev(s, pos); /* Before a */
    ASSERT_EQ(pos, 1);
    pos = iui_utf8_prev(s, pos); /* Before C */
    ASSERT_EQ(pos, 0);
    pos = iui_utf8_prev(s, pos); /* At start - stays at 0 */
    ASSERT_EQ(pos, 0);

    PASS();
}

/* A lead byte whose continuation bytes are missing must not swallow the
 * characters after it: next stops where prev and clamp_pos agree.
 */
static void test_utf8_next_truncated_sequence(void)
{
    TEST(utf8_next_truncated_sequence);

    /* 3-byte lead followed by one continuation byte, then ASCII "ab" */
    const char *s =
        "\xE6\x97"
        "ab";
    size_t len = strlen(s);
    ASSERT_EQ(iui_utf8_next(s, 0, len), 2);
    ASSERT_EQ(iui_utf8_next(s, 2, len), 3);
    ASSERT_EQ(iui_utf8_prev(s, 2), 0);
    ASSERT_EQ(iui_utf8_clamp_pos(s, 2, len), 2);

    /* 4-byte lead with no continuation at all */
    const char *t =
        "\xF0"
        "xyz";
    ASSERT_EQ(iui_utf8_next(t, 0, strlen(t)), 1);

    PASS();
}

static void test_utf8_decode(void)
{
    TEST(utf8_decode);

    /* ASCII */
    const char *ascii = "ABC";
    ASSERT_EQ(iui_utf8_decode(ascii, 0, 3), 'A');
    ASSERT_EQ(iui_utf8_decode(ascii, 1, 3), 'B');

    /* 2-byte: é = U+00E9 */
    const char *two = "\xC3\xA9"; /* é */
    ASSERT_EQ(iui_utf8_decode(two, 0, 2), 0x00E9);

    /* 3-byte: 日 = U+65E5 */
    const char *three = "\xE6\x97\xA5"; /* 日 */
    ASSERT_EQ(iui_utf8_decode(three, 0, 3), 0x65E5);

    /* 4-byte: 😀 = U+1F600 */
    const char *four = "\xF0\x9F\x98\x80"; /* 😀 */
    ASSERT_EQ(iui_utf8_decode(four, 0, 4), 0x1F600);

    /* Out of bounds returns U+FFFD */
    ASSERT_EQ(iui_utf8_decode(ascii, 5, 3), 0xFFFD);

    /* Truncated sequences return U+FFFD */
    ASSERT_EQ(iui_utf8_decode(two, 0, 1), 0xFFFD);   /* 2-byte truncated */
    ASSERT_EQ(iui_utf8_decode(three, 0, 2), 0xFFFD); /* 3-byte truncated */
    ASSERT_EQ(iui_utf8_decode(four, 0, 3), 0xFFFD);  /* 4-byte truncated */

    PASS();
}

static void test_utf8_encode(void)
{
    TEST(utf8_encode);
    char buf[5] = {0};

    /* ASCII */
    ASSERT_EQ(iui_utf8_encode('A', buf), 1);
    ASSERT_EQ(buf[0], 'A');

    /* 2-byte: é = U+00E9 */
    ASSERT_EQ(iui_utf8_encode(0x00E9, buf), 2);
    ASSERT_EQ((unsigned char) buf[0], 0xC3);
    ASSERT_EQ((unsigned char) buf[1], 0xA9);

    /* 3-byte: 日 = U+65E5 */
    ASSERT_EQ(iui_utf8_encode(0x65E5, buf), 3);
    ASSERT_EQ((unsigned char) buf[0], 0xE6);
    ASSERT_EQ((unsigned char) buf[1], 0x97);
    ASSERT_EQ((unsigned char) buf[2], 0xA5);

    /* 4-byte: 😀 = U+1F600 */
    ASSERT_EQ(iui_utf8_encode(0x1F600, buf), 4);
    ASSERT_EQ((unsigned char) buf[0], 0xF0);
    ASSERT_EQ((unsigned char) buf[1], 0x9F);
    ASSERT_EQ((unsigned char) buf[2], 0x98);
    ASSERT_EQ((unsigned char) buf[3], 0x80);

    /* Surrogates (U+D800..U+DFFF) encode as U+FFFD replacement char */
    ASSERT_EQ(iui_utf8_encode(0xD800, buf), 3); /* Low surrogate start */
    ASSERT_EQ((unsigned char) buf[0], 0xEF);
    ASSERT_EQ((unsigned char) buf[1], 0xBF);
    ASSERT_EQ((unsigned char) buf[2], 0xBD);

    ASSERT_EQ(iui_utf8_encode(0xDFFF, buf), 3); /* High surrogate end */
    ASSERT_EQ((unsigned char) buf[0], 0xEF);
    ASSERT_EQ((unsigned char) buf[1], 0xBF);
    ASSERT_EQ((unsigned char) buf[2], 0xBD);

    /* Values > U+10FFFF encode as U+FFFD */
    ASSERT_EQ(iui_utf8_encode(0x110000, buf), 3);
    ASSERT_EQ((unsigned char) buf[0], 0xEF);
    ASSERT_EQ((unsigned char) buf[1], 0xBF);
    ASSERT_EQ((unsigned char) buf[2], 0xBD);

    PASS();
}

static void test_utf8_word_char(void)
{
    TEST(utf8_word_char);

    /* ASCII word chars */
    ASSERT_TRUE(iui_utf8_is_word_char('a'));
    ASSERT_TRUE(iui_utf8_is_word_char('Z'));
    ASSERT_TRUE(iui_utf8_is_word_char('0'));
    ASSERT_TRUE(iui_utf8_is_word_char('_'));

    /* ASCII non-word chars */
    ASSERT_FALSE(iui_utf8_is_word_char(' '));
    ASSERT_FALSE(iui_utf8_is_word_char('.'));
    ASSERT_FALSE(iui_utf8_is_word_char('-'));

    /* Latin Extended (accented letters) */
    ASSERT_TRUE(iui_utf8_is_word_char(0x00E9)); /* é */
    ASSERT_TRUE(iui_utf8_is_word_char(0x00F1)); /* ñ */

    /* CJK (Chinese/Japanese/Korean) */
    ASSERT_TRUE(iui_utf8_is_word_char(0x65E5)); /* 日 */
    ASSERT_TRUE(iui_utf8_is_word_char(0x672C)); /* 本 */

    /* Hiragana */
    ASSERT_TRUE(iui_utf8_is_word_char(0x3042)); /* あ */

    /* Katakana */
    ASSERT_TRUE(iui_utf8_is_word_char(0x30A2)); /* ア */

    PASS();
}

static void test_selection_left_arrow(void)
{
    TEST(selection_left_arrow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};

    /* Focus and set selection */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    state.cursor = 8;
    state.selection_start = 5;
    state.selection_end = 8; /* " Wo" selected */

    /* Press Left: should move cursor to selection_start and clear selection */
    test_key(ctx, IUI_KEY_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* OLD behavior: cursor = 5
     *
     * NEW behavior: cursor = 4 (because it moved left AGAIN)
     */
    ASSERT_EQ(state.cursor, 5);
    ASSERT_EQ(state.selection_start, 5);
    ASSERT_EQ(state.selection_end, 5);

    free(buffer);
    PASS();
}

static void test_selection_right_arrow(void)
{
    TEST(selection_right_arrow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text_buf[64] = "Hello World";
    iui_edit_state state = {0};

    /* Focus and set selection */
    test_mouse_pos(ctx, 200.0f, 150.0f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    state.cursor = 5;
    state.selection_start = 5;
    state.selection_end = 8; /* " Wo" selected */

    /* Press Right: should move cursor to selection_end and clear selection */
    test_key(ctx, IUI_KEY_RIGHT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    iui_textfield(ctx, text_buf, sizeof(text_buf), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_EQ(state.cursor, 8);
    ASSERT_EQ(state.selection_start, 8);
    ASSERT_EQ(state.selection_end, 8);

    free(buffer);
    PASS();
}

/* Button State Tests */

#if defined(CONFIG_MODULE_BASIC)
static void test_button_state_sequence(void)
{
    TEST(button_state_sequence);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool clicked = false;

    test_mouse_pos(ctx, 250.0f, 150.0f);

    /* Idle state */
    test_mouse_buttons(ctx, 0, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    clicked = iui_button(
        ctx,
        &(iui_button_options) {.label = "Test", .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_FALSE(clicked);

    /* Pressed state */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    clicked = iui_button(
        ctx,
        &(iui_button_options) {.label = "Test", .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(clicked);

    /* Released state */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 100, 100, 300, 200, 0);
    clicked = iui_button(
        ctx,
        &(iui_button_options) {.label = "Test", .alignment = IUI_ALIGN_CENTER});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_FALSE(clicked);

    free(buffer);
    PASS();
}
#endif

static void test_input_update_functions(void)
{
    TEST(input_update_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Test mouse button update with multiple buttons */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT, 0);

    /* Test character update */
    test_char(ctx, 'A');

    /* Test modifier update */
    test_modifiers(ctx, IUI_MOD_CTRL | IUI_MOD_SHIFT);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Use the updated input state */
    iui_button(ctx, &(iui_button_options) {.label = "Test",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A selected index outside the options is drawn on them; only an enabled
 * dropdown writes it back and reports it
 */
static void test_dropdown_out_of_range_index(void)
{
    TEST(dropdown_out_of_range_index);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    const char *items[] = {"First", "Second"};
    int selected = 9;
    iui_dropdown_options options = {
        .options = items,
        .option_count = 2,
        .selected_index = &selected,
        .disabled = true,
    };
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Dropdown", 0, 0, 400, 300, 0);
    ASSERT_FALSE(iui_dropdown(ctx, &options).changed);
    ASSERT_EQ(selected, 9);
    options.disabled = false;
    ASSERT_TRUE(iui_dropdown(ctx, &options).changed);
    ASSERT_EQ(selected, 1);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_dropdown_consumes_field_and_outside_clicks(void)
{
    TEST(dropdown_consumes_field_and_outside_clicks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int selected = 0;
    const char *items[] = {"First", "Second"};
    iui_dropdown_options options = {
        .options = items,
        .option_count = 2,
        .selected_index = &selected,
    };

    /* Open and close via the field, then open and dismiss from outside. */
    for (int frame = 0; frame < 4; frame++) {
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Dropdown", 0, 0, 400, 300, 0);
        iui_rect_t row = iui_get_layout_rect(ctx);
        test_mouse_pos(ctx, row.x + 5.f, frame == 3 ? 280.f : row.y + 5.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        ASSERT_FALSE(iui_dropdown(ctx, &options).changed);
        ASSERT_EQ(iui_overlay_is_open(
                      ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}),
                  frame % 2 == 0);
        ASSERT_EQ(ctx->mouse_pressed, 0);
        ASSERT_EQ(ctx->mouse_released, 0);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    ASSERT_EQ(selected, 0);
    free(buffer);
    PASS();
}

static void test_modal_blocks_background_textfield(void)
{
    TEST(modal_blocks_background_textfield);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char value[16] = "";
    iui_edit_state cursor = {0};
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Text", 0, 0, 400, 300, 0);
    iui_rect_t row = iui_get_layout_rect(ctx);
    test_mouse_pos(ctx, row.x + 5.f, row.y + 5.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    (void) iui_textfield(ctx, value, sizeof(value), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Text", 0, 0, 400, 300, 0);
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = "modal"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});

    test_char(ctx, 'x');
    ASSERT_FALSE(
        iui_textfield(ctx, value, sizeof(value), &cursor, NULL).changed);
    ASSERT_EQ(value[0], '\0');

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_TRUE(
        iui_textfield(ctx, value, sizeof(value), &cursor, NULL).changed);
    ASSERT_EQ(value[0], 'x');
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Overlay Input Regression Tests */

static const char *g_dropdown_items[] = {"0", "1", "2", "3", "4",
                                         "5", "6", "7", "8", "9"};

/* One frame with one or two dropdowns stacked in a window.
 *
 * Returns the layout rect of the first field.
 */
static iui_rect_t dropdown_frame(iui_context *ctx, int *first, int *second)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Dropdowns", 0, 0, 400, 800, 0);
    iui_rect_t field = iui_get_layout_rect(ctx);
    iui_dropdown_options a = {
        .options = g_dropdown_items,
        .option_count = 10,
        .selected_index = first,
    };
    iui_dropdown(ctx, &a);
    if (second) {
        iui_dropdown_options b = a;
        b.selected_index = second;
        iui_dropdown(ctx, &b);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return field;
}

/* The dropdown's open/close indicator is an arrow drawn with strokes, not the
 * filled dot iui_draw_icon() falls back to for unknown names.
 */
static void test_dropdown_draws_arrow(void)
{
    TEST(dropdown_draws_arrow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    int selected = 0;
    reset_counters();
    iui_rect_t field = dropdown_frame(ctx, &selected, NULL);
    ASSERT_EQ(g_draw_circle_calls, 0);
    ASSERT_EQ(g_draw_line_calls, 2);

    /* Open: the arrow flips but stays a stroked arrow */
    test_simulate_click(ctx, field.x + 20.f, field.y + 20.f);
    dropdown_frame(ctx, &selected, NULL);
    reset_counters();
    dropdown_frame(ctx, &selected, NULL);
    ASSERT_EQ(g_draw_circle_calls, 0);
    ASSERT_EQ(g_draw_line_calls, 2);

    free(buffer);
    PASS();
}

/* One frame of a labelled dropdown with helper text; *@field receives its row
 */
static void labelled_dropdown_frame(iui_context *ctx,
                                    int *selected,
                                    bool disabled,
                                    iui_rect_t *field)
{
    g_text_log_count = 0;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Dropdowns", 0, 0, 400, 400, 0);
    *field = iui_get_layout_rect(ctx);
    iui_dropdown(ctx, &(iui_dropdown_options) {
                          .options = g_dropdown_items,
                          .option_count = 10,
                          .selected_index = selected,
                          .label = "Digit",
                          .helper_text = "Choose one",
                          .disabled = disabled,
                      });
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* The label, the selected option and the helper text are drawn; the same press
 * opens an enabled field and leaves a disabled one closed
 */
static void test_dropdown_label_and_helper_text(void)
{
    TEST(dropdown_label_and_helper_text);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    int selected = 2;
    iui_rect_t field;
    labelled_dropdown_frame(ctx, &selected, false, &field);
    ASSERT_NOT_NULL(test_find_logged_text("Digit"));
    ASSERT_NOT_NULL(test_find_logged_text("2"));
    const test_text_entry *helper = test_find_logged_text("Choose one");
    ASSERT_NOT_NULL(helper);
    ASSERT_TRUE(helper->y > field.y + 40.f); /* below the field */
    ASSERT_NULL(test_find_logged_text("3")); /* closed: no menu items */

    test_mouse_pos(ctx, field.x + 20.f, field.y + 20.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    labelled_dropdown_frame(ctx, &selected, false, &field);
    ASSERT_NOT_NULL(test_find_logged_text("3"));

    void *buffer2 = malloc(iui_min_memory_size());
    iui_context *ctx2 = create_test_context(buffer2, false);
    ASSERT_NOT_NULL(ctx2);
    ctx2->renderer.draw_text = test_log_draw_text;
    labelled_dropdown_frame(ctx2, &selected, true, &field);
    test_mouse_pos(ctx2, field.x + 20.f, field.y + 20.f);
    test_mouse_buttons(ctx2, IUI_MOUSE_LEFT, 0);
    labelled_dropdown_frame(ctx2, &selected, true, &field);
    ASSERT_NULL(test_find_logged_text("3"));
    ASSERT_EQ(selected, 2);

    free(buffer2);
    free(buffer);
    PASS();
}

/* An open menu takes its height in the layout, so the next field starts below
 * it, and the helper text below its field is not drawn under the menu
 */
static void test_dropdown_open_menu_takes_layout_height(void)
{
    TEST(dropdown_open_menu_takes_layout_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    int first = 0, second = 0;
    iui_rect_t field = {0}, next = {0};
    float closed_y = 0.f;
    for (int frame = 0; frame < 2; frame++) {
        if (frame == 1) {
            test_mouse_pos(ctx, field.x + 20.f, field.y + 20.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        g_text_log_count = 0;
        iui_begin_frame(ctx, 0.016f);
        iui_begin_window(ctx, "Dropdowns", 0, 0, 400, 800, 0);
        field = iui_get_layout_rect(ctx);
        iui_dropdown_options a = {
            .options = g_dropdown_items,
            .option_count = 10,
            .selected_index = &first,
            .helper_text = "Helper",
        };
        iui_dropdown(ctx, &a);
        next = iui_get_layout_rect(ctx);
        iui_dropdown_options b = a;
        b.selected_index = &second;
        b.helper_text = NULL;
        iui_dropdown(ctx, &b);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        if (frame == 0)
            closed_y = next.y;
    }
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* Open: the second field starts below the menu */
    float menu_bottom =
        field.y + IUI_DROPDOWN_HEIGHT +
        fminf(10 * IUI_DROPDOWN_ITEM_HEIGHT, IUI_DROPDOWN_MENU_MAX_HEIGHT);
    ASSERT_TRUE(closed_y < menu_bottom);
    ASSERT_TRUE(next.y >= menu_bottom);

    /* The helper text is not drawn under the menu */
    ASSERT_NULL(test_find_logged_text("Helper"));
    ASSERT_NOT_NULL(test_find_logged_text("1"));

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER)
/* One frame of a dropdown placed by @where: 0 at the bottom of a scroll area, 1
 * in the second row of a fixed grid. *@field receives its row.
 */
static void placed_dropdown_frame(iui_context *ctx,
                                  int where,
                                  int *selected,
                                  iui_rect_t *field)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Placed", 0, 0, 400, 600, 0);
    iui_scroll_state scroll = {0};
    iui_rect_t viewport;
    if (where != 1) {
        iui_scroll_begin(ctx, &scroll, 300.f, where ? 250.f : 150.f, &viewport);

        /* Where 0 sits low in the area; where 2 is at its top, with room below
         * for part of the menu only
         */
        while (where == 0 && ctx->layout.y - viewport.y < 80.f)
            iui_newline(ctx);
    } else {
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                    .cols = 1,
                                                    .cell_w = 300.f,
                                                    .cell_h = 70.f,
                                                    .pad = 4.f});
        iui_layout_next(ctx, NULL);
        iui_layout_next(ctx, NULL);
        /* Room above for the menu: it is the second of two 70dp rows */
    }
    *field = iui_get_layout_rect(ctx);
    iui_dropdown(ctx,
                 &(iui_dropdown_options) {.options = g_dropdown_items,
                                          .option_count = where == 2 ? 10 : 3,
                                          .selected_index = selected});
    if (where != 1)
        iui_scroll_end(ctx, &scroll);
    else
        iui_layout_end(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Open the menu of a dropdown placed by @where and return the top and bottom of
 * its box; a menu below the field would be clipped (scroll area) or covered by
 * the next row (grid), so it opens above
 */
static void placed_menu_extent(int where, float *top, float *bottom, float *fy)
{
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ctx->renderer.draw_box = test_log_draw_box;
    int selected = 0;
    iui_rect_t field = {0};
    placed_dropdown_frame(ctx, where, &selected, &field);
    test_mouse_pos(ctx, field.x + 20.f, field.y + 20.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    g_box_log_count = 0;
    placed_dropdown_frame(ctx, where, &selected, &field);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    *top = *bottom = -1.f;
    for (int i = 0; i < g_box_log_count; i++)
        if (g_box_log[i].color == iui_get_theme(ctx)->surface_container &&
            g_box_log[i].rect.width == field.width) {
            *top = g_box_log[i].rect.y;
            *bottom = g_box_log[i].rect.y + g_box_log[i].rect.height;
        }
    *fy = field.y;
    free(buffer);
}

static void test_dropdown_opens_upward_when_cut_off(void)
{
    TEST(dropdown_opens_upward_when_cut_off);
    float top, bottom, fy;
    for (int where = 0; where < 2; where++) {
        placed_menu_extent(where, &top, &bottom, &fy);
        ASSERT_TRUE(bottom > 0.f);
        ASSERT_TRUE(bottom <= fy + 0.5f);
        ASSERT_TRUE(top >= 0.f);
    }

    /* Room below for part of the menu and none above: the menu is cut to the
     * room, not left to run past the clip out of reach of the wheel
     */
    placed_menu_extent(2, &top, &bottom, &fy);
    ASSERT_TRUE(top >= fy + IUI_DROPDOWN_HEIGHT - 0.5f);
    ASSERT_TRUE(bottom - top < IUI_DROPDOWN_MENU_MAX_HEIGHT - 1.f);
    ASSERT_TRUE(bottom - top >= IUI_DROPDOWN_ITEM_HEIGHT);
    PASS();
}
#endif

/* The menu shows on the frame its field is pressed, not one frame later, and
 * the opening press does not pick the option under it
 */
static void test_dropdown_menu_draws_on_open(void)
{
    TEST(dropdown_menu_draws_on_open);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    int selected = 0;
    iui_rect_t field = dropdown_frame(ctx, &selected, NULL);
    test_mouse_pos(ctx, field.x + 20.f, field.y + 20.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    g_text_log_count = 0;
    dropdown_frame(ctx, &selected, NULL);
    ASSERT_NOT_NULL(test_find_logged_text(g_dropdown_items[1]));
    ASSERT_EQ(selected, 0);

    /* Still open after the release */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    g_text_log_count = 0;
    dropdown_frame(ctx, &selected, NULL);
    ASSERT_NOT_NULL(test_find_logged_text(g_dropdown_items[1]));
    ASSERT_EQ(selected, 0);

    free(buffer);
    PASS();
}

/* One frame of a three-option dropdown; @field gets its layout rect */
static iui_value_result dropdown_result_frame(iui_context *ctx,
                                              int *selected,
                                              iui_rect_t *field)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Dropdowns", 0, 0, 400, 800, 0);
    if (field)
        *field = iui_get_layout_rect(ctx);
    iui_value_result r =
        iui_dropdown(ctx, &(iui_dropdown_options) {.options = g_dropdown_items,
                                                   .option_count = 3,
                                                   .selected_index = selected});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* Opening the menu only activates; picking another option activates, changes
 * and commits at once; picking the chosen one only activates; an index outside
 * the options is brought onto them and reported as changed
 */
static void test_dropdown_value_result(void)
{
    TEST(dropdown_value_result);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int selected = 0;
    iui_rect_t field;
    iui_value_result r = dropdown_result_frame(ctx, &selected, &field);
    ASSERT_FALSE(r.activated || r.changed || r.committed);

    float x = field.x + 20.f, item_h = IUI_DROPDOWN_ITEM_HEIGHT;
    float menu_y = field.y + IUI_DROPDOWN_HEIGHT;
    for (int pass = 0; pass < 2; pass++) {
        test_mouse_pos(ctx, x, field.y + 20.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        r = dropdown_result_frame(ctx, &selected, NULL);
        ASSERT_TRUE(r.activated);
        ASSERT_FALSE(r.changed || r.committed);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        dropdown_result_frame(ctx, &selected, NULL);

        test_mouse_pos(ctx, x, menu_y + item_h * 2.5f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        r = dropdown_result_frame(ctx, &selected, NULL);
        ASSERT_EQ(selected, 2);
        ASSERT_TRUE(r.activated);
        ASSERT_EQ(r.changed, pass == 0);
        ASSERT_EQ(r.committed, pass == 0);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        dropdown_result_frame(ctx, &selected, NULL);
    }

    selected = -4;
    r = dropdown_result_frame(ctx, &selected, NULL);
    ASSERT_EQ(selected, 0);
    ASSERT_TRUE(r.changed);
    ASSERT_FALSE(r.activated || r.committed);

    free(buffer);
    PASS();
}

/* The menu is capped at IUI_DROPDOWN_MENU_MAX_HEIGHT; options beyond it must be
 * reachable by scrolling, and only the visible part of the menu takes clicks.
 */
static void test_dropdown_long_list_scrolls(void)
{
    TEST(dropdown_long_list_scrolls);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ASSERT_TRUE(10 * IUI_DROPDOWN_ITEM_HEIGHT > IUI_DROPDOWN_MENU_MAX_HEIGHT);

    int selected = 0;
    iui_rect_t field = dropdown_frame(ctx, &selected, NULL);
    float menu_y = field.y + IUI_DROPDOWN_HEIGHT;
    float menu_bottom = menu_y + IUI_DROPDOWN_MENU_MAX_HEIGHT;

    test_simulate_click(ctx, field.x + 5.f, field.y + 5.f);
    dropdown_frame(ctx, &selected, NULL);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Scroll to the end, then click the last visible row */
    test_mouse_pos(ctx, field.x + 5.f, menu_y + 10.f);
    test_scroll(ctx, 0.f, -1000.f);
    dropdown_frame(ctx, &selected, NULL);
    test_simulate_click(ctx, field.x + 5.f, menu_bottom - 5.f);
    dropdown_frame(ctx, &selected, NULL);
    ASSERT_EQ(selected, 9);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    /* Reopened with "9" selected, the menu starts scrolled to it; a click just
     * below the menu is outside and selects nothing.
     */
    test_simulate_click(ctx, field.x + 5.f, field.y + 5.f);
    dropdown_frame(ctx, &selected, NULL);
    test_simulate_click(ctx, field.x + 5.f, menu_bottom + 5.f);
    dropdown_frame(ctx, &selected, NULL);
    ASSERT_EQ(selected, 9);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}

/* Each dropdown is identified by its selection pointer: opening the first must
 * not open, close or redirect the second, and vice versa.
 */
static void test_two_dropdowns_are_independent(void)
{
    TEST(two_dropdowns_are_independent);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int first = 0, second = 0;
    iui_rect_t field = dropdown_frame(ctx, &first, &second);
    float second_y = field.y + IUI_DROPDOWN_HEIGHT + ctx->padding;

    /* Open the second dropdown and pick option 1 from its own menu */
    test_simulate_click(ctx, field.x + 5.f, second_y + 5.f);
    dropdown_frame(ctx, &first, &second);
    dropdown_frame(ctx, &first, &second);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    test_simulate_click(
        ctx, field.x + 5.f,
        second_y + IUI_DROPDOWN_HEIGHT + 1.5f * IUI_DROPDOWN_ITEM_HEIGHT);
    dropdown_frame(ctx, &first, &second);
    ASSERT_EQ(second, 1);
    ASSERT_EQ(first, 0);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}

/* One frame of a dropdown in a window, with the clip hiding the right half of
 * its field.
 *
 * Returns the whole field rect.
 */
static iui_rect_t dropdown_half_clipped_frame(iui_context *ctx, int *selected)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "Dropdowns", 0, 0, 400, 800, 0);
    iui_rect_t field = iui_get_layout_rect(ctx);
    field.height = IUI_DROPDOWN_HEIGHT;
    bool clipped = iui_push_clip(
        ctx, (iui_rect_t) {field.x, field.y, field.width * 0.5f, 800.f});
    iui_dropdown_options options = {
        .options = g_dropdown_items,
        .option_count = 10,
        .selected_index = selected,
    };
    iui_dropdown(ctx, &options);
    if (clipped)
        iui_pop_clip(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return field;
}

/* A press on the part of the field the clip hides is outside the dropdown: it
 * closes the menu as a press anywhere else outside it does.
 */
static void test_dropdown_hidden_field_closes(void)
{
    TEST(dropdown_hidden_field_closes);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int selected = 0;
    iui_rect_t field = dropdown_half_clipped_frame(ctx, &selected);
    test_simulate_click(ctx, field.x + 5.f, field.y + 5.f);
    dropdown_half_clipped_frame(ctx, &selected);
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    test_simulate_click(ctx, field.x + field.width * 0.75f, field.y + 5.f);
    dropdown_half_clipped_frame(ctx, &selected);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    ASSERT_EQ(selected, 0);

    free(buffer);
    PASS();
}

/* A consumed click whose release never arrives (button released outside the
 * window) must not swallow the release of the next click.
 */
static void test_consumed_click_lost_release(void)
{
    TEST(consumed_click_lost_release);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_consume_left_click(ctx);
    iui_end_frame(ctx);

    /* The release was lost; a new click arrives */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* A release batched with a new press belongs to the new click */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_consume_left_click(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* The release of the consumed click itself is still hidden */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_consume_left_click(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_released, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A release and a new press of the same button reported in order within one
 * frame end with the button held, and the release keeps the press position of
 * the click it ends rather than taking the new press's.
 */
static void test_release_then_press_in_one_frame(void)
{
    TEST(release_then_press_in_one_frame);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_pos(ctx, 10.f, 10.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 200.f, 50.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_LEFT);
    ASSERT_NEAR(ctx->left_press_pos.x, 200.f, 0.01f);
    ASSERT_NEAR(ctx->left_release_press_pos.x, 10.f, 0.01f);
    iui_end_frame(ctx);

    /* A click in one call releases the press it reports */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    test_mouse_pos(ctx, 30.f, 40.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_held, 0);
    ASSERT_NEAR(ctx->left_release_press_pos.x, 30.f, 0.01f);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Release, press, release in one frame: consuming the second click leaves the
 * release before it, which ended the earlier click, to widgets drawn later.
 */
static void test_release_press_release_consumed(void)
{
    TEST(release_press_release_consumed);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_pos(ctx, 10.f, 10.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 200.f, 50.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_held, 0);
    iui_consume_left_click(ctx);
    ASSERT_EQ(ctx->mouse_pressed, 0);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* The next frame starts clean */
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_released, 0);
    ASSERT_FALSE(ctx->left_release_first);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A port batching the release of a consumed scrim press with the next press
 * (SDL polls both before the frame) must hand them over in event order: the
 * stale release is stripped, the new press stays held, and the press keeps its
 * own position even if the pointer moved on before the frame.
 */

/* Press, release, press in one port batch (a fast double click): the first
 * click shows both edges and the second press leaves the button held, so a drag
 * started by it works without waiting for another press.
 */
static void test_port_batched_double_click_stays_held(void)
{
    TEST(port_batched_double_click_stays_held);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_port_input in = {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 40.f, 40.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 40.f, 40.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 42.f, 41.f);
    in.mouse_x = 42.f, in.mouse_y = 41.f;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* The button is still physically down: the next frame keeps it held */
    in = (iui_port_input) {0};
    in.mouse_x = 80.f, in.mouse_y = 41.f;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* The first click keeps its own press position, the second press its own,
     * and a press filled in by hand lands at the pointer.
     */
    in = (iui_port_input) {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 80.f, 41.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 10.f, 12.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 10.f, 12.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 200.f, 50.f);
    in.mouse_x = 210.f, in.mouse_y = 55.f;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_NEAR(ctx->left_release_press_pos.x, 10.f, 0.01f);
    ASSERT_NEAR(ctx->left_release_press_pos.y, 12.f, 0.01f);
    ASSERT_NEAR(ctx->left_press_pos.x, 200.f, 0.01f);
    ASSERT_NEAR(ctx->left_press_pos.y, 50.f, 0.01f);
    ASSERT_NEAR(ctx->mouse_pos.x, 210.f, 0.01f);
    ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* Other buttons pressed together with a repeated one are still queued */
    in = (iui_port_input) {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 210.f, 55.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 20.f, 20.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 20.f, 20.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT, true, 30.f,
                          30.f);
    ASSERT_EQ(in.mouse_pressed & IUI_MOUSE_RIGHT, IUI_MOUSE_RIGHT);
    ASSERT_EQ(in.pressed_again, IUI_MOUSE_LEFT);
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_held & IUI_MOUSE_RIGHT, IUI_MOUSE_RIGHT);
    iui_end_frame(ctx);

    in = (iui_port_input) {0};
    in.mouse_released = IUI_MOUSE_LEFT | IUI_MOUSE_RIGHT;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    in = (iui_port_input) {.mouse_x = 300.f, .mouse_y = 70.f};
    in.mouse_pressed = IUI_MOUSE_LEFT;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_NEAR(ctx->left_press_pos.x, 300.f, 0.01f);
    ASSERT_NEAR(ctx->left_press_pos.y, 70.f, 0.01f);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_port_batched_release_then_press(void)
{
    TEST(port_batched_release_then_press);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    test_mouse_pos(ctx, 10.f, 10.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    iui_consume_left_click(ctx);
    iui_end_frame(ctx);

    iui_port_input in = {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 12.f, 12.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 200.f, 50.f);
    in.mouse_x = 220.f, in.mouse_y = 60.f; /* motion after the press */
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_released, 0);
    ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_LEFT);
    ASSERT_NEAR(ctx->left_press_pos.x, 200.f, 0.01f);
    ASSERT_NEAR(ctx->left_press_pos.y, 50.f, 0.01f);
    ASSERT_NEAR(ctx->mouse_pos.x, 220.f, 0.01f);
    iui_end_frame(ctx);

    /* Unconsumed: both edges show, the button stays held, and the release
     * belongs to the click pressed at (200, 50)
     */
    in = (iui_port_input) {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 220.f, 60.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 300.f, 70.f);
    in.mouse_x = 300.f, in.mouse_y = 70.f;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_held, IUI_MOUSE_LEFT);
    ASSERT_NEAR(ctx->left_release_press_pos.x, 200.f, 0.01f);
    ASSERT_NEAR(ctx->left_press_pos.x, 300.f, 0.01f);
    iui_end_frame(ctx);

    /* A quick click (press then release) in one batch is still one click */
    in = (iui_port_input) {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 220.f, 60.f);
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    in = (iui_port_input) {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 30.f, 40.f);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 30.f, 40.f);
    in.mouse_x = 30.f, in.mouse_y = 40.f;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(ctx->mouse_pressed, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_released, IUI_MOUSE_LEFT);
    ASSERT_EQ(ctx->mouse_held, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Password masking draws one '*' per code point, places the caret and maps
 * clicks against the asterisks, and has no length limit. The mock renderer
 * measures 8px per byte, so a 2-byte 'é' is twice as wide as '*'.
 */
static char g_masked_text[64];
static void capture_text(float x,
                         float y,
                         const char *text,
                         uint32_t color,
                         void *user)
{
    (void) x, (void) y, (void) color, (void) user;
    snprintf(g_masked_text, sizeof(g_masked_text), "%s", text);
}

static void test_password_mask_per_codepoint(void)
{
    TEST(password_mask_per_codepoint);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = capture_text;

    char pw[16] = "\xC3\xA9\xC3\xA9\xC3\xA9"; /* three 'é' */
    iui_edit_state cursor = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_textfield(ctx, pw, sizeof(pw), &cursor,
                  &(iui_textfield_options) {.password_mode = true});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_STR_EQ(g_masked_text, "***");

    free(buffer);
    PASS();
}

static void test_password_click_maps_to_mask(void)
{
    TEST(password_click_maps_to_mask);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char pw[16] = "\xC3\xA9\xC3\xA9\xC3\xA9";
    iui_edit_state state = {0};
    iui_textfield_options opts = {.password_mode = true};
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        if (frame == 1) {
            /* Two asterisks into the text: after the second code point */
            float text_x = ctx->layout.x + ctx->padding;
            test_mouse_pos(ctx, text_x + 2.f * 8.f,
                           ctx->layout.y + IUI_TEXTFIELD_HEIGHT * 0.5f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_textfield(ctx, pw, sizeof(pw), &state, &opts);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    ASSERT_EQ(state.cursor, 4);

    free(buffer);
    PASS();
}

static void test_textfield_caret_past_string_buffer(void)
{
    TEST(textfield_caret_past_string_buffer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    enum { LONG_LEN = IUI_STRING_BUFFER_SIZE + 1000 };
    static char text[LONG_LEN + 1];
    memset(text, 'a', LONG_LEN);
    text[LONG_LEN] = '\0';
    iui_edit_state state = {.cursor = LONG_LEN};
    float area = 0.f;

    ctx->focused_edit = text;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    area = ctx->layout.width - ctx->padding * 2.f;
    iui_textfield(ctx, text, sizeof(text), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Auto-scroll keeps the caret at the far end of all LONG_LEN glyphs */
    ASSERT_NEAR(state.scroll_offset, 8.f * LONG_LEN - area, 0.5f);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_SEARCH)
/* Click the search bar's trailing icon in a 400px window */
static iui_value_result click_search_trailing(iui_context *ctx,
                                              char *buf,
                                              size_t size,
                                              size_t *cursor,
                                              const char *trailing)
{
    iui_search_bar_options opts = {.trailing_icon = trailing};
    iui_value_result r = {0};
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        if (frame == 1) {
            iui_rect_t bar = iui_get_layout_rect(ctx);
            test_mouse_pos(ctx,
                           bar.x + bar.width - IUI_SEARCH_BAR_PADDING_H -
                               IUI_SEARCH_BAR_ICON_SIZE * 0.5f,
                           bar.y + IUI_SEARCH_BAR_HEIGHT * 0.5f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        r = iui_search_bar(ctx, buf, size, cursor, &opts);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    return r;
}

/* A custom trailing icon is the caller's action, not a clear button */
static void test_search_bar_custom_trailing_icon(void)
{
    TEST(search_bar_custom_trailing_icon);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[64] = "query";
    size_t cursor = 5;
    iui_value_result r =
        click_search_trailing(ctx, text, sizeof(text), &cursor, "mic");
    ASSERT_TRUE(r.activated);
    ASSERT_FALSE(r.committed);
    ASSERT_FALSE(r.changed);
    ASSERT_STR_EQ(text, "query");
    ASSERT_EQ(cursor, 5);

    /* The default icon still clears */
    r = click_search_trailing(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_TRUE(r.changed && r.activated);
    ASSERT_FALSE(r.committed);
    ASSERT_STR_EQ(text, "");

    free(buffer);
    PASS();
}

/* Search view suggestions span the whole view, wherever the layout is */
static void test_search_view_suggestion_full_width(void)
{
    TEST(search_view_suggestion_full_width);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_search_view_state search = {0};
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search});
    bool clicked = false;
    for (int frame = 0; frame < 3; frame++) {
        if (frame == 2) {
            /* Near the right edge of the 800px view, on the suggestion row */
            test_mouse_pos(ctx, 760.f,
                           IUI_SEARCH_VIEW_HEADER_HEIGHT +
                               IUI_SEARCH_VIEW_SUGGESTION_HEIGHT * 0.5f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "Narrow", 0, 0, 200, 300, 0);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f,
                                            .placeholder = "Search"})) {
            clicked = iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                       .state = &search},
                &(iui_overlay_item_t) {.leading_icon = NULL, .text = "One"});
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search});
        }
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(clicked);

    free(buffer);
    PASS();
}
#endif

/* Run one frame with two filled text fields stacked in a 400px window */
static void two_fields_frame(iui_context *ctx,
                             char *a,
                             iui_edit_state *sa,
                             char *b,
                             iui_edit_state *sb,
                             float *y0,
                             float *advance)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    float top = ctx->layout.y;
    iui_textfield(ctx, a, 32, sa, NULL);
    float after = ctx->layout.y;
    iui_textfield(ctx, b, 32, sb, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    if (y0)
        *y0 = top;
    if (advance)
        *advance = after - top;
}

/* A text field moves the layout past its 56dp height, so a press in the lower
 * half of the first field focuses that field, not the one below it
 */
static void test_textfield_advances_full_height(void)
{
    TEST(textfield_advances_full_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char a[32] = "", b[32] = "";
    iui_edit_state sa = {0}, sb = {0};
    float y0 = 0.f, advance = 0.f;
    two_fields_frame(ctx, a, &sa, b, &sb, &y0, &advance);
    ASSERT_TRUE(advance >= IUI_TEXTFIELD_HEIGHT);

    test_mouse_pos(ctx, 100.f, y0 + IUI_TEXTFIELD_HEIGHT - 8.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    two_fields_frame(ctx, a, &sa, b, &sb, NULL, NULL);
    ASSERT_TRUE(ctx->focused_edit == a);

    free(buffer);
    PASS();
}

/* Text scrolled to its end starts left of the field: it is drawn clipped to the
 * text area, not over the field border and whatever lies left of it
 */
static void test_textfield_clips_text(void)
{
    TEST(textfield_clips_text);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_capture_text_clip;
    g_text_clip_first = 'a';

    static char text[128];
    memset(text, 'a', 100);
    text[100] = '\0';
    iui_edit_state state = {.cursor = 100};
    ctx->focused_edit = text;
    float text_x = 0.f, text_end = 0.f, field_y = 0.f;
    memset(g_text_clip, 0, sizeof(g_text_clip));
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    text_x = ctx->layout.x + ctx->padding;
    text_end = ctx->layout.x + ctx->layout.width - ctx->padding;
    field_y = ctx->layout.y;
    iui_textfield(ctx, text, sizeof(text), &state, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(state.scroll_offset > 0.f);
    ASSERT_TRUE(g_text_clip[0] >= (uint16_t) text_x);
    ASSERT_TRUE(g_text_clip[2] <= (uint16_t) (text_end + 1.f));
    ASSERT_TRUE(g_text_clip[1] >= (uint16_t) field_y);

    free(buffer);
    PASS();
}

/* Origin of the last text starting with 'a' */
#if defined(CONFIG_MODULE_SEARCH)
static float g_a_text_x;
static void capture_a_text(float x,
                           float y,
                           const char *text,
                           uint32_t color,
                           void *user)
{
    test_capture_text_clip(x, y, text, color, user);
    if (text[0] == 'a')
        g_a_text_x = x;
}

/* A focused search bar scrolls its text to keep the caret in view, also past
 * byte 255, and clips the text to the area left of the trailing icon
 */
static void test_search_bar_scrolls_long_query(void)
{
    TEST(search_bar_scrolls_long_query);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = capture_a_text;
    g_text_clip_first = 'a';

    static char text[600];
    memset(text, 'a', 500);
    text[500] = '\0';
    size_t cursor = 400;
    ctx->focused_edit = text;
    iui_rect_t bar = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    bar = iui_get_layout_rect(ctx);
    iui_search_bar(ctx, text, sizeof(text), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* The trailing (clear) icon sits right of this edge */
    float text_end = bar.x + bar.width - IUI_SEARCH_BAR_PADDING_H -
                     IUI_SEARCH_BAR_ICON_SIZE - IUI_SEARCH_BAR_ICON_GAP;
    float caret_x = g_a_text_x + 8.f * 400.f;
    ASSERT_TRUE(caret_x <= text_end);
    ASSERT_TRUE(caret_x >= text_end - 8.f);
    ASSERT_TRUE(g_text_clip[2] <= (uint16_t) (text_end + 1.f));
    ASSERT_TRUE(g_text_clip[0] >= (uint16_t) bar.x);

    free(buffer);
    PASS();
}
#endif

/* A focused field scrolled to its end measures its text once per frame, not
 * once to clamp the scroll and again to place the caret
 */
static void test_textfield_measures_text_once(void)
{
    TEST(textfield_measures_text_once);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.text_width = counting_text_width;

    enum { LEN = 500 };
    static char text[LEN + 1];
    memset(text, 'a', LEN);
    text[LEN] = '\0';
    iui_edit_state state = {.cursor = LEN};
    ctx->focused_edit = text;
    for (int frame = 0; frame < 3; frame++) {
        g_text_width_calls = 0;
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        iui_textfield(ctx, text, sizeof(text), &state, NULL);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(state.scroll_offset > 0.f);
    ASSERT_TRUE(g_text_width_calls <= LEN + 16);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

/* One frame of a text field with a trailing icon, optionally covered by a
 * standard surface registered after it.
 *
 * Returns the trailing icon rect.
 */
static iui_rect_t trailing_icon_frame(iui_context *ctx,
                                      char *text,
                                      size_t size,
                                      iui_edit_state *state,
                                      bool covered)
{
    iui_textfield_options opts = {.trailing_icon = IUI_TEXTFIELD_ICON_CLEAR};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    float icon = ctx->font_height, pad = ctx->padding;
    iui_rect_t trailing = {
        ctx->layout.x + ctx->layout.width - icon - pad * 0.5f,
        ctx->layout.y + (IUI_TEXTFIELD_HEIGHT - icon) * 0.5f, icon, icon};
    iui_textfield(ctx, text, size, state, &opts);
    iui_end_window(ctx);
    int layer = 0;
    if (covered && iui_push_layer(ctx, &layer)) {
        iui_register_blocking_region(ctx, (iui_rect_t) {0, 0, 400, 300});
        iui_remove_layer(ctx, layer);
    }
    iui_end_frame(ctx);
    return trailing;
}

/* True if a box was logged exactly at @rect */
static bool box_logged_at(iui_rect_t rect)
{
    for (int i = 0; i < g_box_log_count; i++) {
        iui_rect_t r = g_box_log[i].rect;
        if (r.x == rect.x && r.y == rect.y && r.width == rect.width &&
            r.height == rect.height)
            return true;
    }
    return false;
}

/* The trailing icon shows its hover layer only when the pointer reaches it: not
 * under a surface drawn above the field
 */
static void test_textfield_trailing_hover_blocked(void)
{
    TEST(textfield_trailing_hover_blocked);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    char text[16] = "";
    iui_edit_state state = {0};

    iui_rect_t trailing =
        trailing_icon_frame(ctx, text, sizeof(text), &state, false);
    test_mouse_pos(ctx, trailing.x + trailing.width * 0.5f,
                   trailing.y + trailing.height * 0.5f);
    g_box_log_count = 0;
    trailing_icon_frame(ctx, text, sizeof(text), &state, true);
    ASSERT_TRUE(box_logged_at(trailing));

    /* Covered since the last frame */
    g_box_log_count = 0;
    trailing_icon_frame(ctx, text, sizeof(text), &state, true);
    ASSERT_FALSE(box_logged_at(trailing));

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_SEARCH)
/* A focused search bar loses its focus on a press outside it, also when the
 * pointer moved onto the bar before the frame ran
 */
static void test_search_bar_focus_at_press_point(void)
{
    TEST(search_bar_focus_at_press_point);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    char text[16] = "abc";
    size_t cursor = 3;
    ctx->focused_edit = text;

    test_mouse_pos(ctx, 100.f, 250.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_pos(ctx, 100.f, 60.f);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_rect_t bar = iui_get_layout_rect(ctx);
    bar.height = IUI_SEARCH_BAR_HEIGHT;
    iui_search_bar(ctx, text, sizeof(text), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(in_rect(&bar, ctx->mouse_pos));
    ASSERT_FALSE(ctx->focused_edit == text);

    free(buffer);
    PASS();
}
#endif

void run_input_tests(void)
{
    SECTION_BEGIN("Input Handling");
    test_mouse_negative_coords();
    test_mouse_large_coords();
    test_keyboard_edit_navigation();
    test_edit_same_character_replace_is_not_a_change();
    test_keyboard_word_navigation();
    test_keyboard_delete_at_end();
    test_keyboard_backspace_at_start();
    test_selection_left_arrow();
    test_selection_right_arrow();
#if defined(CONFIG_MODULE_BASIC)
    test_button_state_sequence();
#endif
    test_input_update_functions();
    test_dropdown_consumes_field_and_outside_clicks();
    test_dropdown_value_result();
    test_modal_blocks_background_textfield();
    test_dropdown_long_list_scrolls();
    test_dropdown_draws_arrow();
    test_dropdown_label_and_helper_text();
    test_dropdown_out_of_range_index();
    test_dropdown_menu_draws_on_open();
    test_dropdown_open_menu_takes_layout_height();
#if defined(CONFIG_MODULE_CONTAINER)
    test_dropdown_opens_upward_when_cut_off();
#endif
    test_two_dropdowns_are_independent();
    test_dropdown_hidden_field_closes();
    test_consumed_click_lost_release();
    test_release_then_press_in_one_frame();
    test_release_press_release_consumed();
    test_port_batched_release_then_press();
    test_port_batched_double_click_stays_held();
    SECTION_END();

    SECTION_BEGIN("Text Selection");
    test_edit_state_initialization();
    test_edit_with_selection_basic();
    test_shift_arrow_selection();
    test_shift_home_end_selection();
    test_shift_selection_keeps_anchor();
    test_delete_selection();
    test_type_replaces_selection();
    test_selection_constants();
    test_textfield_with_selection();
    test_textfield_caret_at_press();
    SECTION_END();

    SECTION_BEGIN("Text Field Layout");
    test_textfield_advances_full_height();
    test_textfield_clips_text();
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_scrolls_long_query();
#endif
    test_textfield_trailing_hover_blocked();
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_focus_at_press_point();
#endif
    test_textfield_measures_text_once();
    SECTION_END();

    SECTION_BEGIN("UTF-8 String Handling");
    test_utf8_codepoint_length();
    test_utf8_continuation_detection();
    test_utf8_navigation();
    test_utf8_next_truncated_sequence();
    test_fuzz_text_delete_joins_sequence();
    test_password_mask_per_codepoint();
    test_password_click_maps_to_mask();
    test_textfield_caret_past_string_buffer();
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_custom_trailing_icon();
    test_search_view_suggestion_full_width();
#endif
    test_utf8_decode();
    test_utf8_encode();
    test_utf8_word_char();
    SECTION_END();
}
