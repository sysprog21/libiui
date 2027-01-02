/*
 * Behavioral Conformance Tests
 *
 * What a user can do with the keyboard and pointer, stated as named cases:
 * focus traversal order, keyboard activation of button, switch, checkbox and
 * radio, disabled widgets ignoring input, the modal focus trap, Escape and a
 * dialog, and a visible focus indicator on every focusable widget. docs/
 * conformance.md lists these as the behavioral layer.
 */

#include "common.h"

#define SCREEN_W 200
#define SCREEN_H 160

/* A renderer that paints boxes into a small frame buffer, so that a focused
 * frame can be compared with an unfocused one pixel by pixel. Corner radii are
 * ignored and text is not drawn; the comparison samples the widget's interior.
 */
static uint32_t g_pixels[SCREEN_W * SCREEN_H];

static uint32_t over(uint32_t dst, uint32_t src)
{
    uint32_t a = src >> 24, out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        uint32_t s = (src >> shift) & 0xFF, d = (dst >> shift) & 0xFF;
        out |= ((s * a + d * (255 - a) + 127) / 255) << shift;
    }
    return out;
}

static void paint_box(iui_rect_t r, float radius, uint32_t color, void *user)
{
    (void) radius;
    (void) user;
    int x0 = (int) r.x < 0 ? 0 : (int) r.x, y0 = (int) r.y < 0 ? 0 : (int) r.y;
    int x1 = (int) (r.x + r.width), y1 = (int) (r.y + r.height);
    for (int y = y0; y < y1 && y < SCREEN_H; y++)
        for (int x = x0; x < x1 && x < SCREEN_W; x++)
            g_pixels[y * SCREEN_W + x] =
                over(g_pixels[y * SCREEN_W + x], color);
}

static iui_context *make_context(void *buffer)
{
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = {.draw_box = paint_box,
                     .draw_text = mock_draw_text,
                     .set_clip_rect = mock_set_clip,
                     .text_width = mock_text_width},
    };
    return iui_init(&config);
}

/* What a scene draws, and the results of its widgets for one frame */
typedef struct {
    bool button_a, button_b, sw, check, radio;
} results_t;

typedef struct {
    bool sw_value, check_value;
    int radio_value;
    char text[16];
    iui_edit_state edit;
} scene_t;

typedef enum {
    SHOW_NONE,
    SHOW_BUTTON,
    SHOW_SWITCH,
    SHOW_CHECKBOX,
    SHOW_RADIO,
    SHOW_ALL,
} show_t;

static results_t run_frame(iui_context *ctx, scene_t *scene, show_t show)
{
    results_t res = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    if (show == SHOW_BUTTON || show == SHOW_ALL) {
        res.button_a = iui_button(
            ctx,
            &(iui_button_options) {.label = "A", .alignment = IUI_ALIGN_LEFT});
    }
    if (show == SHOW_ALL) {
        res.button_b = iui_button(
            ctx,
            &(iui_button_options) {.label = "B", .alignment = IUI_ALIGN_LEFT});
    }
    if (show == SHOW_SWITCH || show == SHOW_ALL)
        res.sw = iui_switch(ctx, "S", &scene->sw_value, NULL, NULL).changed;
    if (show == SHOW_CHECKBOX || show == SHOW_ALL)
        res.check = iui_checkbox(ctx, "C", &scene->check_value).changed;
    if (show == SHOW_RADIO || show == SHOW_ALL)
        res.radio = iui_radio(ctx, "R", &scene->radio_value, 1).activated;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return res;
}

static void clear_pixels(void)
{
    memset(g_pixels, 0, sizeof(g_pixels));
}

#define SETUP()                                   \
    void *buffer = malloc(iui_min_memory_size()); \
    iui_context *ctx = make_context(buffer);      \
    scene_t scene;                                \
    memset(&scene, 0, sizeof(scene));             \
    ASSERT_NOT_NULL(ctx)

#define TEARDOWN() free(buffer)

/* Focus traversal */

static void test_behavior_focus_order_is_draw_order(void)
{
    TEST(behavior_focus_order_is_draw_order);
    SETUP();
    static const char *const order[] = {"A", "B", "S", "C", "R"};

    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_EQ(iui_get_focused_id(ctx), 0u);
    for (size_t i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
        iui_focus_next(ctx);
        run_frame(ctx, &scene, SHOW_ALL);
        ASSERT_TRUE(iui_has_focus(ctx, order[i]));
    }
    /* Past the last widget, focus wraps to the first */
    iui_focus_next(ctx);
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(iui_has_focus(ctx, "A"));
    TEARDOWN();
    PASS();
}

static void test_behavior_focus_prev_reverses_order(void)
{
    TEST(behavior_focus_prev_reverses_order);
    SETUP();

    run_frame(ctx, &scene, SHOW_ALL);
    /* From nothing, Shift+Tab lands on the last widget, then steps back */
    iui_focus_prev(ctx);
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(iui_has_focus(ctx, "R"));
    iui_focus_prev(ctx);
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(iui_has_focus(ctx, "C"));
    iui_set_focus(ctx, "A");
    run_frame(ctx, &scene, SHOW_ALL);
    iui_focus_prev(ctx);
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(iui_has_focus(ctx, "R")); /* wraps the other way */
    TEARDOWN();
    PASS();
}

/* Keyboard activation */

static void test_behavior_enter_activates_button(void)
{
    TEST(behavior_enter_activates_button);
    SETUP();

    run_frame(ctx, &scene, SHOW_ALL);
    iui_set_focus(ctx, "B");
    test_key(ctx, IUI_KEY_ENTER);
    results_t res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.button_b);
    ASSERT_FALSE(res.button_a);
    TEARDOWN();
    PASS();
}

static void test_behavior_enter_toggles_switch_checkbox_radio(void)
{
    TEST(behavior_enter_toggles_switch_checkbox_radio);
    SETUP();

    run_frame(ctx, &scene, SHOW_ALL);
    iui_set_focus(ctx, "S");
    test_key(ctx, IUI_KEY_ENTER);
    results_t res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.sw);
    ASSERT_TRUE(scene.sw_value);

    iui_set_focus(ctx, "C");
    test_key(ctx, IUI_KEY_ENTER);
    res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.check);
    ASSERT_TRUE(scene.check_value);

    iui_set_focus(ctx, "R");
    test_key(ctx, IUI_KEY_ENTER);
    res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.radio);
    ASSERT_EQ(scene.radio_value, 1);

    /* A second Enter toggles the switch back */
    iui_set_focus(ctx, "S");
    test_key(ctx, IUI_KEY_ENTER);
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_FALSE(scene.sw_value);
    TEARDOWN();
    PASS();
}

static void test_behavior_enter_without_focus_activates_nothing(void)
{
    TEST(behavior_enter_without_focus_activates_nothing);
    SETUP();

    run_frame(ctx, &scene, SHOW_ALL);
    test_key(ctx, IUI_KEY_ENTER);
    results_t res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_FALSE(res.button_a || res.button_b || res.sw || res.check ||
                 res.radio);
    ASSERT_FALSE(scene.sw_value || scene.check_value);
    ASSERT_EQ(scene.radio_value, 0);
    TEARDOWN();
    PASS();
}

/* Disabled widgets */

/* One frame of a window holding only a slider; @row is its layout row */
static float slider_frame(iui_context *ctx,
                          float value,
                          bool disabled,
                          iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_slider(ctx, &value, 0.f, 100.f, 1.f,
               &(iui_slider_options) {.disabled = disabled});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return value;
}

/* Press the thumb at 50 and drag it to four fifths of the track */
static float drag_slider(iui_context *ctx, bool disabled)
{
    iui_rect_t row;
    test_mouse_pos(ctx, 0, SCREEN_H - 1);
    float value = slider_frame(ctx, 50.f, disabled, &row);
    float margin = row.width * .05f, span = row.width - 2.f * margin;
    float y = row.y + row.height * .5f;

    test_mouse_pos(ctx, row.x + margin + span * .5f, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, disabled, NULL);
    test_mouse_pos(ctx, row.x + margin + span * .8f, y);
    value = slider_frame(ctx, value, disabled, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    return slider_frame(ctx, value, disabled, NULL);
}

static void test_behavior_disabled_slider_ignores_pointer(void)
{
    TEST(behavior_disabled_slider_ignores_pointer);
    SETUP();

    /* The enabled slider follows the drag to the right ... */
    float moved = drag_slider(ctx, false);
    ASSERT_TRUE(moved > 60.f);
    /* ... and the disabled one keeps its value */
    ASSERT_TRUE(drag_slider(ctx, true) == 50.f);
    TEARDOWN();
    PASS();
}

static int edit_text(iui_context *ctx, scene_t *scene, bool disabled)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    iui_textfield(ctx, scene->text, sizeof(scene->text), &scene->edit,
                  &(iui_textfield_options) {.disabled = disabled});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return (int) strlen(scene->text);
}

static void test_behavior_disabled_textfield_ignores_typing(void)
{
    TEST(behavior_disabled_textfield_ignores_typing);
    SETUP();

    /* Focus the field with a click, then type */
    edit_text(ctx, &scene, false);
    test_simulate_click(ctx, 60.f, 50.f);
    edit_text(ctx, &scene, false);
    test_char(ctx, 'x');
    ASSERT_EQ(edit_text(ctx, &scene, false), 1);

    /* The same keystrokes on a disabled field change nothing */
    memset(scene.text, 0, sizeof(scene.text));
    memset(&scene.edit, 0, sizeof(scene.edit));
    edit_text(ctx, &scene, true);
    test_simulate_click(ctx, 60.f, 50.f);
    edit_text(ctx, &scene, true);
    test_char(ctx, 'x');
    ASSERT_EQ(edit_text(ctx, &scene, true), 0);
    TEARDOWN();
    PASS();
}

/* Modal focus trap and Escape */

static void dialog_frame(iui_context *ctx,
                         scene_t *scene,
                         iui_dialog_state *dialog,
                         results_t *res)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    res->button_a = iui_button(
        ctx, &(iui_button_options) {.label = "A", .alignment = IUI_ALIGN_LEFT});
    res->sw = iui_switch(ctx, "S", &scene->sw_value, NULL, NULL).changed;
    iui_end_window(ctx);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = dialog,
                                                  .screen_w = SCREEN_W,
                                                  .screen_h = SCREEN_H});
    iui_end_frame(ctx);
}

static void test_behavior_modal_traps_focus_and_keys(void)
{
    TEST(behavior_modal_traps_focus_and_keys);
    SETUP();
    iui_dialog_state dialog = {0};
    results_t res = {0};

    dialog_frame(ctx, &scene, &dialog, &res);
    /* Control: with no dialog, Tab does reach the widgets behind it */
    iui_focus_next(ctx);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_TRUE(iui_has_focus(ctx, "A"));
    iui_set_focus(ctx, "S");
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "T",
                                                 .message = "M",
                                                 .buttons = "OK"});
    dialog_frame(ctx, &scene, &dialog, &res);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_TRUE(dialog.open);

    /* Enter reaches nothing behind the dialog, even on the focused switch */
    test_key(ctx, IUI_KEY_ENTER);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_FALSE(res.sw);
    ASSERT_FALSE(scene.sw_value);

    /* Tab does not move focus onto the widgets behind it */
    iui_clear_focus(ctx);
    iui_focus_next(ctx);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_FALSE(iui_has_focus(ctx, "A"));
    ASSERT_FALSE(iui_has_focus(ctx, "S"));
    TEARDOWN();
    PASS();
}

static void test_behavior_escape_is_left_to_the_application(void)
{
    TEST(behavior_escape_is_left_to_the_application);
    SETUP();
    iui_dialog_state dialog = {0};
    results_t res = {0};
    iui_overlay_opts_t opts = {.kind = IUI_OVERLAY_DIALOG,
                               .state = &dialog,
                               .title = "T",
                               .message = "M",
                               .buttons = "OK"};

    iui_overlay_open(ctx, &opts);
    dialog_frame(ctx, &scene, &dialog, &res);
    dialog_frame(ctx, &scene, &dialog, &res);

    /* The library leaves Escape to the host (see the focus notes in iui.h): the
     * dialog stays open until the application closes it ...
     */
    test_key(ctx, IUI_KEY_ESCAPE);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_TRUE(dialog.open);
    ASSERT_TRUE(iui_overlay_is_open(ctx, &opts));

    /* ... and closing it gives the widgets behind it their input back */
    iui_overlay_close(ctx, &opts);
    ASSERT_FALSE(dialog.open);
    dialog_frame(ctx, &scene, &dialog, &res);
    iui_set_focus(ctx, "S");
    test_key(ctx, IUI_KEY_ENTER);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_TRUE(res.sw);
    ASSERT_TRUE(scene.sw_value);
    TEARDOWN();
    PASS();
}

/* Visible focus indicator */

/* True if any pixel of the bounding box of what the widget paints (the
 * difference between an empty window and one holding the widget) is different
 * between the unfocused and the focused frame
 */
static bool focus_changes_widget_pixels(iui_context *ctx,
                                        scene_t *scene,
                                        show_t widget,
                                        const char *name)
{
    static uint32_t empty[SCREEN_W * SCREEN_H], unfocused[SCREEN_W * SCREEN_H];

    iui_clear_focus(ctx);
    clear_pixels();
    run_frame(ctx, scene, SHOW_NONE);
    memcpy(empty, g_pixels, sizeof(empty));

    clear_pixels();
    run_frame(ctx, scene, widget);
    memcpy(unfocused, g_pixels, sizeof(unfocused));

    iui_set_focus(ctx, name);
    clear_pixels();
    run_frame(ctx, scene, widget);

    int x0 = SCREEN_W, y0 = SCREEN_H, x1 = -1, y1 = -1;
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            if (unfocused[y * SCREEN_W + x] != empty[y * SCREEN_W + x]) {
                x0 = x < x0 ? x : x0;
                y0 = y < y0 ? y : y0;
                x1 = x > x1 ? x : x1;
                y1 = y > y1 ? y : y1;
            }
    if (x1 < 0)
        return false; /* the widget painted nothing */
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (g_pixels[y * SCREEN_W + x] != unfocused[y * SCREEN_W + x])
                return true;
    return false;
}

static void test_behavior_focus_indicator_on_every_widget(void)
{
    TEST(behavior_focus_indicator_on_every_widget);
    SETUP();

    ASSERT_TRUE(focus_changes_widget_pixels(ctx, &scene, SHOW_BUTTON, "A"));
    ASSERT_TRUE(focus_changes_widget_pixels(ctx, &scene, SHOW_SWITCH, "S"));
    ASSERT_TRUE(focus_changes_widget_pixels(ctx, &scene, SHOW_CHECKBOX, "C"));
    ASSERT_TRUE(focus_changes_widget_pixels(ctx, &scene, SHOW_RADIO, "R"));
    TEARDOWN();
    PASS();
}

void run_behavior_tests(void)
{
    SECTION_BEGIN("Behavioral Conformance");

    test_behavior_focus_order_is_draw_order();
    test_behavior_focus_prev_reverses_order();
    test_behavior_enter_activates_button();
    test_behavior_enter_toggles_switch_checkbox_radio();
    test_behavior_enter_without_focus_activates_nothing();
    test_behavior_disabled_slider_ignores_pointer();
    test_behavior_disabled_textfield_ignores_typing();
    test_behavior_modal_traps_focus_and_keys();
    test_behavior_escape_is_left_to_the_application();
    test_behavior_focus_indicator_on_every_widget();

    SECTION_END();
}
