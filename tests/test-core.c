/*
 * Core Input Tests
 *
 * Regression tests for hit testing, press handling, focus, layout and the port
 * input helpers.
 */

#include "common.h"
#include "port.h"

#if defined(CONFIG_MODULE_BASIC)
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
    if (iui_button(ctx, &(iui_button_options) {.label = "A",
                                               .alignment = IUI_ALIGN_LEFT}))
        clicked |= 1;
    if (clip)
        iui_pop_clip(ctx);
    iui_newline(ctx);
    if (iui_button(ctx, &(iui_button_options) {.label = "B",
                                               .alignment = IUI_ALIGN_LEFT}))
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
#endif

/* Hit Testing */

#if defined(CONFIG_MODULE_BASIC)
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
    test_mouse_pos(ctx, 30.f, 110.f);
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
#endif

#if defined(CONFIG_MODULE_BASIC) || defined(CONFIG_MODULE_OVERLAY)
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
#endif

#if defined(CONFIG_MODULE_BASIC)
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
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    core_two_buttons(ctx, NULL);
    ASSERT_EQ(r, 1);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_OVERLAY)
/* One frame with an open menu holding "One"; returns true if it was clicked */
static bool core_menu_frame(iui_context *ctx, iui_menu_state *menu)
{
    bool clicked = false;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                      .state = menu})) {
        clicked = iui_overlay_item(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = menu},
            &(iui_overlay_item_t) {.text = "One"});
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = menu});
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
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 100.f, .y = 100.f});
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
#endif

/* Modal "M" holding a window at (100, 100) sized 200x200; returns
 * iui_overlay_dismissed() for the frame.
 */
static bool core_modal_frame(iui_context *ctx)
{
    bool close = false;
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                      .id = "M"})) {
        iui_begin_window(ctx, "Dlg", 100, 100, 200, 200, IUI_WINDOW_PINNED);
        iui_end_window(ctx);
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
        close = iui_overlay_dismissed(ctx);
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
    test_mouse_pos(ctx, 150.f, 150.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_FALSE(core_modal_frame(ctx));
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 10.f, 10.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_FALSE(core_modal_frame(ctx));
    /* Click 2 ends outside too: that one closes */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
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
    ASSERT_TRUE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
/* Windows "Back" and "Front" overlap, each with a button at the same spot.
 * Returns the clicked mask (1 = back, 2 = front).
 */
static int core_overlapping_windows(iui_context *ctx)
{
    int clicked = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Back", 0, 0, 300, 300, 0);
    if (iui_button(ctx, &(iui_button_options) {.label = "Back btn",
                                               .alignment = IUI_ALIGN_LEFT}))
        clicked |= 1;
    iui_end_window(ctx);
    iui_begin_window(ctx, "Front", 0, 0, 300, 300, 0);
    if (iui_button(ctx, &(iui_button_options) {.label = "Front btn",
                                               .alignment = IUI_ALIGN_LEFT}))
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
    test_mouse_pos(ctx, 100.f, 12.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    core_overlapping_windows(ctx);
    ASSERT_TRUE(ctx->dragging_window == &ctx->windows[1]);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    core_overlapping_windows(ctx);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);

    free(buffer);
    PASS();
}
#endif

/* Focus */

#if defined(CONFIG_MODULE_BASIC)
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
        iui_button(ctx, &(iui_button_options) {.label = label,
                                               .alignment = IUI_ALIGN_LEFT});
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
#endif

/* Window with "OK", below a status row if @extra; returns true if clicked */
static bool core_ok_frame(iui_context *ctx, bool extra)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    if (extra) {
        iui_text(ctx, IUI_ALIGN_LEFT, "status");
        iui_newline(ctx);
    }
    bool clicked = iui_button(
        ctx,
        &(iui_button_options) {.label = "OK", .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

#if defined(CONFIG_MODULE_BASIC)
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
    test_key(ctx, IUI_KEY_ENTER);
    ASSERT_TRUE(core_ok_frame(ctx, false));

    core_ok_frame(ctx, true);
    test_key(ctx, IUI_KEY_ENTER);
    ASSERT_TRUE(core_ok_frame(ctx, true));
    ASSERT_TRUE(iui_has_focus(ctx, "OK"));

    free(buffer);
    PASS();
}
#endif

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

#if defined(CONFIG_MODULE_BASIC)
/* Layout y after a 3-column grid of 40px cells (pad 5) holding @cells cells,
 * each followed by iui_layout_next(), relative to where the grid began.
 */
static float core_grid_height(iui_context *ctx, int cells)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    float top = iui_get_layout_rect(ctx).y;
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 3,
                                                .cell_w = 80.f,
                                                .cell_h = 40.f,
                                                .pad = 5.f});
    for (int i = 0; i < cells; i++) {
        iui_button(ctx, &(iui_button_options) {.label = "X",
                                               .alignment = IUI_ALIGN_CENTER});
        iui_layout_next(ctx, NULL);
    }
    iui_layout_end(ctx);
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
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 2,
                                                .cell_w = 80.f,
                                                .cell_h = 40.f,
                                                .pad = 5.f});
    iui_button(ctx, &(iui_button_options) {.label = "A",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_layout_next(ctx, NULL);
    iui_button(ctx, &(iui_button_options) {.label = "B",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_layout_next(ctx, NULL);
    iui_button(ctx, &(iui_button_options) {.label = "C",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_layout_end(ctx);
    float h = iui_get_layout_rect(ctx).y - top;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return h;
}

/* A grid ends below its last row of cells, not below an empty row the trailing
 * iui_layout_next() began; a row whose first cell was drawn into counts.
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
#endif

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
    test_mouse_pos(ctx, 10.f, 10.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_end_frame(ctx);

    /* Click 1 releases, click 2 presses */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 50.f, 50.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_consume_left_click(ctx);
    ASSERT_FALSE(ctx->mouse_pressed & IUI_MOUSE_LEFT);
    ASSERT_TRUE(ctx->mouse_released & IUI_MOUSE_LEFT);
    iui_end_frame(ctx);

    /* A click pressed and released in one frame is consumed whole */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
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
    ASSERT_NEAR(iui_layout_next(NULL, NULL).width, 0.f, 0.001f);
    PASS();
}

/* iui_input() applies each event type to the context; bad arguments and unknown
 * types change nothing
 */
static void test_input_event_types(void)
{
    TEST(input_event_types);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_input(ctx, &(iui_input_t) {
                       .type = IUI_INPUT_MOUSE_POS, .x = 12.f, .y = 34.f});
    ASSERT_NEAR(ctx->mouse_pos.x, 12.f, 0.001f);
    ASSERT_NEAR(ctx->mouse_pos.y, 34.f, 0.001f);

    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                   .pressed = IUI_MOUSE_LEFT});
    ASSERT_TRUE(ctx->mouse_pressed & IUI_MOUSE_LEFT);
    ASSERT_TRUE(ctx->mouse_held & IUI_MOUSE_LEFT);
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                   .released = IUI_MOUSE_LEFT});
    ASSERT_TRUE(ctx->mouse_released & IUI_MOUSE_LEFT);
    ASSERT_FALSE(ctx->mouse_held & IUI_MOUSE_LEFT);

    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_KEY, .key = IUI_KEY_ENTER});
    ASSERT_EQ(ctx->key_pressed, IUI_KEY_ENTER);
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = IUI_KEY_TAB});
    ASSERT_EQ(ctx->key_pressed, IUI_KEY_TAB);

    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = 'q'});
    ASSERT_EQ(ctx->char_input, 'q');

    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MODIFIERS,
                                   .modifiers = IUI_MOD_CTRL | IUI_MOD_ALT});
    ASSERT_EQ(ctx->modifiers, IUI_MOD_CTRL | IUI_MOD_ALT);

    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_SCROLL, .x = 1.f, .y = 2.f});
    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_SCROLL, .x = 3.f, .y = 4.f});
    ASSERT_NEAR(ctx->scroll_wheel_dx, 4.f, 0.001f);
    ASSERT_NEAR(ctx->scroll_wheel_dy, 6.f, 0.001f);

    /* NULL arguments and an unknown type are ignored */
    iui_input(NULL, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = 1});
    iui_input(ctx, NULL);
    iui_input(ctx, &(iui_input_t) {.type = (iui_input_type_t) 99, .key = 7});
    ASSERT_EQ(ctx->key_pressed, IUI_KEY_TAB);
    ASSERT_NEAR(ctx->mouse_pos.x, 12.f, 0.001f);

    free(buffer);
    PASS();
}

#if !defined(CONFIG_MODULE_CONTAINER) || !defined(CONFIG_MODULE_NAVIGATION) || \
    !defined(CONFIG_MODULE_OVERLAY) || !defined(CONFIG_MODULE_PICKER) ||       \
    !defined(CONFIG_MODULE_SEARCH)
/* A kind whose module is disabled is never open, even with its flag set by
 * hand: open and close do nothing for it, so the flag would stay.
 */
static void test_overlay_disabled_module_not_open(void)
{
    TEST(overlay_disabled_module_not_open);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
#ifndef CONFIG_MODULE_OVERLAY
    iui_menu_state menu = {.open = true};
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu}));
#endif
#ifndef CONFIG_MODULE_CONTAINER
    iui_snackbar_state snackbar = {.open = true};
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                    .state = &snackbar}));
#endif
#ifndef CONFIG_MODULE_NAVIGATION
    iui_nav_drawer_state drawer = {.open = true};
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_NAV_DRAWER,
                                    .state = &drawer}));
#endif
#ifndef CONFIG_MODULE_SEARCH
    iui_search_view_state search = {.open = true};
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                    .state = &search}));
#endif
#ifndef CONFIG_MODULE_PICKER
    iui_date_picker_state date = {.open = true};
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                    .state = &date}));
#endif
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_NAVIGATION) && \
    defined(CONFIG_MODULE_OVERLAY) && defined(CONFIG_MODULE_PICKER) &&       \
    defined(CONFIG_MODULE_SEARCH)
/* The overlay calls open and close each kind's state, report it through
 * iui_overlay_is_open(), and ignore a missing state or options
 */
static void test_overlay_lifecycle_dispatch(void)
{
    TEST(overlay_lifecycle_dispatch);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_menu_state menu = {0};
    iui_dialog_state dialog = {0};
    iui_snackbar_state snackbar = {0};
    iui_date_picker_state date = {0};
    iui_time_picker_state time = {0};
    iui_bottom_sheet_state bottom = {0};
    iui_side_sheet_state side = {0};
    iui_nav_drawer_state drawer = {0};
    iui_fullscreen_dialog_state full = {0};
    iui_search_view_state search = {0};
    const iui_overlay_opts_t kinds[] = {
        {.kind = IUI_OVERLAY_MENU, .state = &menu, .x = 5.f, .y = 6.f},
        {.kind = IUI_OVERLAY_DIALOG,
         .state = &dialog,
         .title = "T",
         .message = "M",
         .buttons = "A;B"},
        {.kind = IUI_OVERLAY_SNACKBAR,
         .state = &snackbar,
         .message = "S",
         .buttons = "Undo",
         .duration = 3.f},
        {.kind = IUI_OVERLAY_DATE_PICKER,
         .state = &date,
         .year = 2025,
         .month = 1,
         .day = 15},
        {.kind = IUI_OVERLAY_TIME_PICKER,
         .state = &time,
         .hour = 14,
         .minute = 30,
         .use_24h = true},
        {.kind = IUI_OVERLAY_BOTTOM_SHEET, .state = &bottom},
        {.kind = IUI_OVERLAY_SIDE_SHEET, .state = &side},
        {.kind = IUI_OVERLAY_NAV_DRAWER, .state = &drawer},
        {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG, .state = &full, .title = "F"},
        {.kind = IUI_OVERLAY_SEARCH_VIEW, .state = &search},
    };
    for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
        ASSERT_FALSE(iui_overlay_is_open(ctx, &kinds[i]));
        iui_overlay_open(ctx, &kinds[i]);
        ASSERT_TRUE(iui_overlay_is_open(ctx, &kinds[i]));
        iui_overlay_close(ctx, &kinds[i]);
        ASSERT_FALSE(iui_overlay_is_open(ctx, &kinds[i]));
    }

    /* Open applies the kind's options */
    iui_overlay_open(ctx, &kinds[0]);
    ASSERT_NEAR(menu.x, 5.f, 0.001f);
    ASSERT_NEAR(menu.y, 6.f, 0.001f);
    iui_overlay_open(ctx, &kinds[1]);
    ASSERT_STR_EQ(dialog.title, "T");
    ASSERT_STR_EQ(dialog.buttons, "A;B");
    ASSERT_EQ(dialog.selected_button, -1);
    iui_overlay_open(ctx, &kinds[2]);
    ASSERT_STR_EQ(snackbar.message, "S");
    ASSERT_STR_EQ(snackbar.action_label, "Undo");
    iui_overlay_open(ctx, &kinds[3]);
    ASSERT_EQ(date.year, 2025);
    ASSERT_EQ(date.day, 15);
    iui_overlay_open(ctx, &kinds[4]);
    ASSERT_EQ(time.hour, 14);
    ASSERT_TRUE(time.use_24h);

    /* A missing state or options is ignored, and a closed overlay draws
     * nothing: a dialog reports no click with -1, the others with 0
     */
    iui_overlay_open(ctx, NULL);
    iui_overlay_close(ctx, NULL);
    iui_overlay_end(ctx, NULL);
    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU});
    ASSERT_FALSE(iui_overlay_is_open(ctx, NULL));
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG}));
    ASSERT_EQ(iui_overlay_begin(ctx, NULL), 0);
    ASSERT_EQ(iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG}),
              -1);
    ASSERT_EQ(iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU}),
              0);
    ASSERT_EQ(iui_overlay_begin(
                  ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}),
              0);
    ASSERT_EQ(iui_overlay_begin(NULL, &kinds[0]), 0);

    /* Items go to menus, full-screen dialogs and search views only */
    ASSERT_FALSE(
        iui_overlay_item(ctx, &kinds[1], &(iui_overlay_item_t) {.text = "x"}));
    ASSERT_FALSE(iui_overlay_item(ctx, &kinds[0], NULL));
    ASSERT_FALSE(iui_overlay_dismissed(NULL));
    ASSERT_FALSE(iui_overlay_dismissed(ctx));

    /* A modal is any owner while the state is NULL */
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_NAVIGATION)
/* The navigation calls draw only the item types their kind has */
static void test_nav_dispatch_contracts(void)
{
    TEST(nav_dispatch_contracts);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_nav_bar_state bar = {0};
    iui_nav_drawer_state drawer = {0};
    iui_nav_opts_t bar_opts = {
        .kind = IUI_NAV_BAR, .state = &bar, .size = 300.f, .total_items = 2};
    iui_nav_opts_t drawer_opts = {
        .kind = IUI_NAV_DRAWER, .state = &drawer, .size = 300.f};

    ASSERT_FALSE(iui_nav_begin(NULL, &bar_opts));
    ASSERT_FALSE(iui_nav_begin(ctx, NULL));
    ASSERT_FALSE(iui_nav_begin(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = NULL}));
    iui_nav_end(ctx, NULL);

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    ASSERT_TRUE(iui_nav_begin(ctx, &bar_opts));
    /* A bar has no FAB or divider */
    ASSERT_FALSE(iui_nav_item(
        ctx, &bar_opts,
        &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = "add"}));
    ASSERT_FALSE(iui_nav_item(
        ctx, &bar_opts, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER}));
    ASSERT_FALSE(iui_nav_item(ctx, &bar_opts, NULL));
    iui_nav_end(ctx, &bar_opts);

    /* A closed drawer is not drawn, so its items are skipped */
    ASSERT_FALSE(iui_nav_begin(ctx, &drawer_opts));
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(iui_get_status(ctx), IUI_OK);
    free(buffer);
    PASS();
}
#endif

/* iui_button() rejects missing options and members a kind requires */
static void test_button_kind_contracts(void)
{
    TEST(button_kind_contracts);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, IUI_WINDOW_PINNED);
    ASSERT_FALSE(iui_button(NULL, &(iui_button_options) {.label = "x"}));
    ASSERT_FALSE(iui_button(ctx, NULL));
    ASSERT_FALSE(iui_button(ctx, &(iui_button_options) {.label = NULL}));
    ASSERT_FALSE(
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON}));
    ASSERT_FALSE(iui_button(
        ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB,
                                    .icon = "add"}));
    ASSERT_FALSE(iui_button(
        ctx,
        &(iui_button_options) {.kind = (iui_button_kind_t) 99, .label = "x"}));
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

void run_core_input_tests(void)
{
    SECTION_BEGIN("Core Input");
#if defined(CONFIG_MODULE_BASIC)
    test_clipped_widget_ignores_click();
    test_press_hits_press_position();
#endif
#if defined(CONFIG_MODULE_OVERLAY)
    test_menu_press_then_move_off();
#endif
    test_modal_close_judges_its_own_click();
#if defined(CONFIG_MODULE_BASIC)
    test_top_window_blocks_lower();
    test_focus_past_64_widgets();
    test_focus_follows_reflow();
#endif
    test_utf8_stray_continuation();
#if defined(CONFIG_MODULE_BASIC)
    test_grid_end_skips_empty_row();
#endif
    test_focus_ring_matches_window();
    test_consume_keeps_earlier_release();
    test_null_context_entry_points();
    test_input_event_types();
#if !defined(CONFIG_MODULE_CONTAINER) || !defined(CONFIG_MODULE_NAVIGATION) || \
    !defined(CONFIG_MODULE_OVERLAY) || !defined(CONFIG_MODULE_PICKER) ||       \
    !defined(CONFIG_MODULE_SEARCH)
    test_overlay_disabled_module_not_open();
#endif
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_NAVIGATION) && \
    defined(CONFIG_MODULE_OVERLAY) && defined(CONFIG_MODULE_PICKER) &&       \
    defined(CONFIG_MODULE_SEARCH)
    test_overlay_lifecycle_dispatch();
#endif
#if defined(CONFIG_MODULE_NAVIGATION)
    test_nav_dispatch_contracts();
#endif
    test_button_kind_contracts();
    SECTION_END();
}
