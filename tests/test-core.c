/*
 * Core Input Tests
 *
 * Regression tests for hit testing, press handling, focus, layout and the port
 * input helpers.
 */

#include "common.h"
#include "port.h"

/* Scene of one window holding buttons "A" and "B" on separate rows; @clip, if
 * not NULL, is pushed around "A".
 *
 * Returns the clicked mask (1 = A, 2 = B).
 */
static int core_two_buttons(iui_context *ctx, const iui_rect_t *clip)
{
    int clicked = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    if (clip)
        iui_push_clip(ctx, *clip);
    if (iui_button(ctx, "A", IUI_ALIGN_LEFT))
        clicked |= 1;
    if (clip)
        iui_pop_clip(ctx);
    iui_newline(ctx);
    if (iui_button(ctx, "B", IUI_ALIGN_LEFT))
        clicked |= 2;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Find a point in column @x that clicks only the buttons in @mask */
static float core_find_hit(iui_context *ctx, float x, int mask)
{
    for (float y = 0.f; y < 200.f; y += 2.f) {
        test_simulate_click(ctx, x, y);
        int r = core_two_buttons(ctx, NULL);
        core_two_buttons(ctx, NULL);
        if (r == mask)
            return y;
    }
    return -1.f;
}

/* Hit Testing */

/* A widget cut off by the clip takes no click on its hidden part */
static void test_clipped_widget_ignores_click(void)
{
    TEST(clipped_widget_ignores_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    core_two_buttons(ctx, NULL);
    float y = core_find_hit(ctx, 30.f, 1);
    ASSERT_TRUE(y >= 0.f);

    /* A clip that shows nothing of "A" */
    iui_rect_t clip = {0, 0, 400, 1};
    core_two_buttons(ctx, &clip);
    test_simulate_click(ctx, 30.f, y);
    int r = core_two_buttons(ctx, &clip);
    core_two_buttons(ctx, &clip);
    ASSERT_EQ(r, 0);

    /* Pointer over the hidden part is neither hovered nor inside */
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    iui_update_mouse_pos(ctx, 30.f, 110.f);
    iui_rect_t r1 = {0, 100, 100, 20};
    ASSERT_EQ(iui_get_component_state(ctx, r1, false), IUI_STATE_HOVERED);
    ASSERT_TRUE(iui_pointer_in(ctx, r1));
    iui_push_clip(ctx, (iui_rect_t) {0, 0, 400, 105});
    ASSERT_EQ(iui_get_component_state(ctx, r1, false), IUI_STATE_DEFAULT);
    ASSERT_FALSE(iui_pointer_in(ctx, r1));
    iui_pop_clip(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Press at (@px, @py), then motion to (@x, @y), in one batch for the next
 * frame, the way a port delivers a click made while moving.
 */
static void core_press_then_move(iui_context *ctx,
                                 float px,
                                 float py,
                                 float x,
                                 float y)
{
    iui_port_input in = {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, px, py);
    in.mouse_x = x;
    in.mouse_y = y;
    iui_port_apply_input(ctx, &in);
}

/* A press acts where it was pressed, even if the pointer moved on before the
 * frame ran.
 */
static void test_press_hits_press_position(void)
{
    TEST(press_hits_press_position);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    core_two_buttons(ctx, NULL);
    float ya = core_find_hit(ctx, 30.f, 1);
    float yb = core_find_hit(ctx, 30.f, 2);
    ASSERT_TRUE(ya >= 0.f && yb >= 0.f);

    core_press_then_move(ctx, 30.f, ya, 30.f, yb);
    int r = core_two_buttons(ctx, NULL);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    core_two_buttons(ctx, NULL);
    ASSERT_EQ(r, 1);

    free(buffer);
    PASS();
}

/* One frame with an open menu holding "One"; returns true if it was clicked */
static bool core_menu_frame(iui_context *ctx, iui_menu_state *menu)
{
    bool clicked = false;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    if (iui_menu_begin(ctx, menu, NULL)) {
        clicked =
            iui_menu_add_item(ctx, menu, &(iui_menu_item) {.text = "One"});
        iui_menu_end(ctx, menu);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* A press on a menu item followed by motion off the menu picks the item rather
 * than closing the menu as a press outside it.
 */
static void test_menu_press_then_move_off(void)
{
    TEST(menu_press_then_move_off);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_menu_state menu = {0};
    iui_menu_open(&menu, 100.f, 100.f);
    for (int i = 0; i < 3; i++)
        core_menu_frame(ctx, &menu);
    ASSERT_TRUE(menu.open);

    float item_y = 100.f + IUI_MENU_PADDING_V + IUI_MENU_ITEM_HEIGHT * 0.5f;
    core_press_then_move(ctx, 110.f, item_y, 390.f, 390.f);
    bool clicked = core_menu_frame(ctx, &menu);
    ASSERT_TRUE(clicked);

    free(buffer);
    PASS();
}

/* Modal "M" holding a window at (100, 100) sized 200x200; returns
 * iui_modal_should_close() for the frame.
 */
static bool core_modal_frame(iui_context *ctx)
{
    bool close = false;
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_begin_modal(ctx, "M")) {
        iui_begin_window(ctx, "Dlg", 100, 100, 200, 200, IUI_WINDOW_PINNED);
        iui_end_window(ctx);
        iui_end_modal(ctx);
        close = iui_modal_should_close(ctx);
    }
    iui_end_frame(ctx);
    return close;
}

/* A click is judged by where it was pressed and released, not by the next click
 * that starts in the same frame or the motion that follows it.
 */
static void test_modal_close_judges_its_own_click(void)
{
    TEST(modal_close_judges_its_own_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    core_modal_frame(ctx);
    core_modal_frame(ctx);

    /* Click 1 inside; its release frame also holds click 2's press outside */
    iui_update_mouse_pos(ctx, 150.f, 150.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_FALSE(core_modal_frame(ctx));
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_update_mouse_pos(ctx, 10.f, 10.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_FALSE(core_modal_frame(ctx));
    /* Click 2 ends outside too: that one closes */
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_TRUE(core_modal_frame(ctx));

    /* Pressed outside, released inside, pointer moved out before the frame */
    iui_port_input in = {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 10.f, 10.f);
    in.mouse_x = 10.f;
    in.mouse_y = 10.f;
    iui_port_apply_input(ctx, &in);
    ASSERT_FALSE(core_modal_frame(ctx));
    iui_port_reset_input(&in);
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 150.f, 150.f);
    in.mouse_x = 20.f;
    in.mouse_y = 20.f;
    iui_port_apply_input(ctx, &in);
    ASSERT_FALSE(core_modal_frame(ctx));
    ASSERT_TRUE(iui_is_modal_active(ctx));

    free(buffer);
    PASS();
}

/* Windows "Back" and "Front" overlap, each with a button at the same spot.
 * Returns the clicked mask (1 = back, 2 = front).
 */
static int core_overlapping_windows(iui_context *ctx)
{
    int clicked = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Back", 0, 0, 300, 300, 0);
    if (iui_button(ctx, "Back btn", IUI_ALIGN_LEFT))
        clicked |= 1;
    iui_end_window(ctx);
    iui_begin_window(ctx, "Front", 0, 0, 300, 300, 0);
    if (iui_button(ctx, "Front btn", IUI_ALIGN_LEFT))
        clicked |= 2;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* The window drawn last is on top: one click reaches only its widgets, and a
 * press on its title bar drags only it.
 */
static void test_top_window_blocks_lower(void)
{
    TEST(top_window_blocks_lower);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    core_overlapping_windows(ctx);
    core_overlapping_windows(ctx);

    int mask = 0;
    for (float y = 0.f; y < 120.f && !mask; y += 2.f) {
        test_simulate_click(ctx, 30.f, y);
        mask = core_overlapping_windows(ctx);
        core_overlapping_windows(ctx);
    }
    ASSERT_EQ(mask, 2);

    /* Title bar press */
    iui_update_mouse_pos(ctx, 100.f, 12.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    core_overlapping_windows(ctx);
    ASSERT_TRUE(ctx->dragging_window == &ctx->windows[1]);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    core_overlapping_windows(ctx);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);

    free(buffer);
    PASS();
}

/* Focus */

/* Draw buttons "B0".."B{@count - 1}", then register "Same" twice at one rect;
 * stores the two IDs in @same.
 */
static void core_many_buttons(iui_context *ctx, int count, uint32_t same[2])
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    for (int i = 0; i < count; i++) {
        char label[16];
        snprintf(label, sizeof(label), "B%d", i);
        iui_button(ctx, label, IUI_ALIGN_LEFT);
    }
    iui_rect_t r = {0, 0, 10, 10};
    same[0] = iui_widget_register(ctx, "Same", r);
    same[1] = iui_widget_register(ctx, "Same", r);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* A frame with 100 labeled widgets (fewer where the focus table is smaller, but
 * two slots are left for "Same"): Tab reaches the last one, and a label
 * repeated after them is still a distinct widget.
 */
static void test_focus_past_64_widgets(void)
{
    TEST(focus_past_64_widgets);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    const int count = IUI_MAX_FOCUSABLE_WIDGETS - 2 < 100
                          ? IUI_MAX_FOCUSABLE_WIDGETS - 2
                          : 100;
    uint32_t same[2];
    core_many_buttons(ctx, count, same);
    ASSERT_TRUE(same[0] != same[1]);

    for (int i = 0; i < count; i++) {
        iui_focus_next(ctx);
        core_many_buttons(ctx, count, same);
    }
    char last[16];
    snprintf(last, sizeof(last), "B%d", count - 1);
    ASSERT_TRUE(iui_has_focus(ctx, last));

    free(buffer);
    PASS();
}

/* Window with "OK", below a status row if @extra; returns true if clicked */
static bool core_ok_frame(iui_context *ctx, bool extra)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    if (extra) {
        iui_text(ctx, IUI_ALIGN_LEFT, "status");
        iui_newline(ctx);
    }
    bool clicked = iui_button(ctx, "OK", IUI_ALIGN_LEFT);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Focus outside an ID scope follows its widget when a row added above moves it
 * and so changes its ID.
 */
static void test_focus_follows_reflow(void)
{
    TEST(focus_follows_reflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    core_ok_frame(ctx, false);
    iui_set_focus(ctx, "OK");
    core_ok_frame(ctx, false);
    iui_update_key(ctx, IUI_KEY_ENTER);
    ASSERT_TRUE(core_ok_frame(ctx, false));

    core_ok_frame(ctx, true);
    iui_update_key(ctx, IUI_KEY_ENTER);
    ASSERT_TRUE(core_ok_frame(ctx, true));
    ASSERT_TRUE(iui_has_focus(ctx, "OK"));

    free(buffer);
    PASS();
}

/* UTF-8 */

/* Stray continuation bytes are code points of their own: stepping with
 * iui_utf8_next() and snapping with iui_utf8_clamp_pos() (as the text field
 * does every frame) reaches the end, and iui_utf8_prev() visits the same
 * boundaries backward.
 */
static void test_utf8_stray_continuation(void)
{
    TEST(utf8_stray_continuation);
    static const char *const texts[] = {
        "a\x80\x80z",
        "\xE2\x82\x80\x80x",
        "\xF0\x9F\x98\x80\x80",
        "\xE2\x82\101\x80",
    };
    for (size_t t = 0; t < sizeof(texts) / sizeof(texts[0]); t++) {
        const char *s = texts[t];
        size_t len = strlen(s), stops[16], n = 0;
        for (size_t pos = 0; pos < len && n < 16;) {
            size_t next =
                iui_utf8_clamp_pos(s, iui_utf8_next(s, pos, len), len);
            ASSERT_TRUE(next > pos);
            ASSERT_EQ(iui_utf8_clamp_pos(s, next, len), next);
            stops[n++] = pos = next;
        }
        ASSERT_EQ(stops[n - 1], len);
        for (size_t i = n - 1; i > 0; i--)
            ASSERT_EQ(iui_utf8_prev(s, stops[i]), stops[i - 1]);
        ASSERT_EQ(iui_utf8_prev(s, stops[0]), 0);
    }

    /* A valid sequence still snaps to its lead byte */
    const char *euro = "x\xE2\x82\xAC";
    ASSERT_EQ(iui_utf8_clamp_pos(euro, 2, 4), 1);
    ASSERT_EQ(iui_utf8_clamp_pos(euro, 3, 4), 1);
    PASS();
}

/* Layout */

/* Layout y after a 3-column grid of 40px cells (pad 5) holding @cells cells,
 * each followed by iui_grid_next(), relative to where the grid began.
 */
static float core_grid_height(iui_context *ctx, int cells)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    float top = iui_get_layout_rect(ctx).y;
    iui_grid_begin(ctx, 3, 80.f, 40.f, 5.f);
    for (int i = 0; i < cells; i++) {
        iui_button(ctx, "X", IUI_ALIGN_CENTER);
        iui_grid_next(ctx);
    }
    iui_grid_end(ctx);
    float h = iui_get_layout_rect(ctx).y - top;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return h;
}

/* Layout y after a 2-column grid of 40px cells (pad 5) drawn as: a cell, next,
 * a cell, next, a cell in the first column of row two, and no further next.
 */
static float core_grid_last_cell_height(iui_context *ctx)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    float top = iui_get_layout_rect(ctx).y;
    iui_grid_begin(ctx, 2, 80.f, 40.f, 5.f);
    iui_button(ctx, "A", IUI_ALIGN_CENTER);
    iui_grid_next(ctx);
    iui_button(ctx, "B", IUI_ALIGN_CENTER);
    iui_grid_next(ctx);
    iui_button(ctx, "C", IUI_ALIGN_CENTER);
    iui_grid_end(ctx);
    float h = iui_get_layout_rect(ctx).y - top;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return h;
}

/* A grid ends below its last row of cells, not below an empty row the trailing
 * iui_grid_next() began; a row whose first cell was drawn into counts.
 */
static void test_grid_end_skips_empty_row(void)
{
    TEST(grid_end_skips_empty_row);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ASSERT_NEAR(core_grid_height(ctx, 9), 135.f, 0.01f);
    ASSERT_NEAR(core_grid_height(ctx, 8), 135.f, 0.01f);
    ASSERT_NEAR(core_grid_height(ctx, 3), 45.f, 0.01f);
    ASSERT_NEAR(core_grid_height(ctx, 0), 45.f, 0.01f);
    ASSERT_NEAR(core_grid_last_cell_height(ctx), 90.f, 0.01f);
    free(buffer);
    PASS();
}

/* Focus ring */

static uint32_t g_core_box_color;
static int g_core_box_hits;

static void core_count_box(iui_rect_t rect,
                           float radius,
                           uint32_t color,
                           void *user)
{
    (void) rect;
    (void) radius;
    (void) user;
    if (color == g_core_box_color)
        g_core_box_hits++;
}

/* The focus ring in a window is cut out with the window's own fill, not the
 * screen surface color, which would leave a band around the widget.
 */
static void test_focus_ring_matches_window(void)
{
    TEST(focus_ring_matches_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = core_count_box;
    g_core_box_color = ctx->colors.surface;
    ASSERT_TRUE(ctx->colors.surface != ctx->colors.surface_container_high);

    core_ok_frame(ctx, false);
    iui_set_focus(ctx, "OK");
    g_core_box_hits = 0;
    core_ok_frame(ctx, false);
    ASSERT_TRUE(iui_has_focus(ctx, "OK"));
    ASSERT_EQ(g_core_box_hits, 0);

    free(buffer);
    PASS();
}

/* Consuming a click pressed this frame leaves the release of the earlier click
 * delivered in the same frame to the widgets drawn after it.
 */
static void test_consume_keeps_earlier_release(void)
{
    TEST(consume_keeps_earlier_release);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_update_mouse_pos(ctx, 10.f, 10.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_end_frame(ctx);

    /* Click 1 releases, click 2 presses */
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_update_mouse_pos(ctx, 50.f, 50.f);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_consume_left_click(ctx);
    ASSERT_FALSE(ctx->mouse_pressed & IUI_MOUSE_LEFT);
    ASSERT_TRUE(ctx->mouse_released & IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* A click pressed and released in one frame is consumed whole */
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_simulate_click(ctx, 50.f, 50.f);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_consume_left_click(ctx);
    ASSERT_FALSE(ctx->mouse_released & IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Public entry points ignore a NULL context like their neighbors do */
static void test_null_context_entry_points(void)
{
    TEST(null_context_entry_points);
    iui_begin_frame(NULL, 1.f / 60.f);
    iui_newline(NULL);
    iui_end_window(NULL);
    iui_set_focus(NULL, "x");
    iui_clear_focus(NULL);
    iui_focus_next(NULL);
    iui_focus_prev(NULL);
    iui_end_frame(NULL);
    ASSERT_FALSE(iui_has_focus(NULL, "x"));
    ASSERT_EQ(iui_get_focused_id(NULL), 0u);
    ASSERT_NEAR(iui_get_layout_rect(NULL).width, 0.f, 0.001f);
    ASSERT_NEAR(iui_get_window_rect(NULL).width, 0.f, 0.001f);
    ASSERT_NEAR(iui_box_next(NULL).width, 0.f, 0.001f);
    PASS();
}

void run_core_input_tests(void)
{
    SECTION_BEGIN("Core Input");
    test_clipped_widget_ignores_click();
    test_press_hits_press_position();
    test_menu_press_then_move_off();
    test_modal_close_judges_its_own_click();
    test_top_window_blocks_lower();
    test_focus_past_64_widgets();
    test_focus_follows_reflow();
    test_utf8_stray_continuation();
    test_grid_end_skips_empty_row();
    test_focus_ring_matches_window();
    test_consume_keeps_earlier_release();
    test_null_context_entry_points();
    SECTION_END();
}
