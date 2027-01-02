/*
 * Behavioral Conformance Tests
 *
 * What a user can do with the keyboard and pointer, stated as named cases:
 * focus traversal order and direction, keyboard activation of button, switch,
 * checkbox and radio by Enter and Space, sliders and text fields in the Tab
 * order, disabled widgets ignoring input, the modal focus trap, Escape and a
 * dialog, and a visible focus indicator on every focusable widget, in the MD3
 * and the high-contrast form. docs/conformance.md lists these as the behavioral
 * layer.
 */

#include "common.h"

#define SCREEN_W 200
#define SCREEN_H 160

/* A renderer that paints boxes into a small frame buffer, so that a focused
 * frame can be compared with an unfocused one pixel by pixel. Corner radii are
 * ignored and text is not drawn; the comparison samples the widget's interior.
 */
#if defined(CONFIG_MODULE_BASIC) || defined(CONFIG_MODULE_INPUT) || \
    defined(CONFIG_MODULE_OVERLAY) ||                               \
    (defined(CONFIG_MODULE_NAVIGATION) && defined(CONFIG_MODULE_SEARCH))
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
#endif

/* What a scene draws, and the results of its widgets for one frame */
typedef struct {
    bool button_a, button_b, sw, check, radio;
} results_t;

typedef struct {
    bool sw_value;
    iui_checkbox_state_t check_value;
    int radio_value;
    char text[16];
    iui_edit_state edit;
    float slider_value;
    iui_range_slider_state range;
    iui_scroll_state scroll;
} scene_t;

typedef enum {
    SHOW_NONE,
    SHOW_BUTTON,
    SHOW_SWITCH,
    SHOW_CHECKBOX,
    SHOW_RADIO,
    SHOW_FIELD, /* a text field named "T", not part of SHOW_ALL */
    SHOW_ALL,
} show_t;

#if defined(CONFIG_MODULE_INPUT)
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
    if (show == SHOW_FIELD)
        iui_textfield(ctx, scene->text, sizeof(scene->text), &scene->edit,
                      &(iui_textfield_options) {.placeholder = "T"});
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
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
static void clear_pixels(void)
{
    memset(g_pixels, 0, sizeof(g_pixels));
}
#endif

#define SETUP()                                   \
    void *buffer = malloc(iui_min_memory_size()); \
    iui_context *ctx = make_context(buffer);      \
    scene_t scene;                                \
    memset(&scene, 0, sizeof(scene));             \
    ASSERT_NOT_NULL(ctx)

#define TEARDOWN() free(buffer)

/* Focus traversal */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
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
#endif

#if defined(CONFIG_MODULE_INPUT)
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
#endif

/* Keyboard activation */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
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
#endif

#if defined(CONFIG_MODULE_INPUT)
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
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
static void test_behavior_space_activates_like_enter(void)
{
    TEST(behavior_space_activates_like_enter);
    SETUP();

    run_frame(ctx, &scene, SHOW_ALL);
    iui_set_focus(ctx, "B");
    test_char(ctx, ' ');
    results_t res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.button_b);
    ASSERT_FALSE(res.button_a);

    iui_set_focus(ctx, "S");
    test_char(ctx, ' ');
    res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.sw && scene.sw_value);

    iui_set_focus(ctx, "C");
    test_char(ctx, ' ');
    res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.check && scene.check_value);

    iui_set_focus(ctx, "R");
    test_char(ctx, ' ');
    res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(res.radio);
    ASSERT_EQ(scene.radio_value, 1);

    /* Other characters activate nothing, and neither does Space with no focus
     * or a key press with no widget drawn
     */
    iui_set_focus(ctx, "S");
    test_char(ctx, 'x');
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_TRUE(scene.sw_value);
    iui_clear_focus(ctx);
    test_char(ctx, ' ');
    res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_FALSE(res.button_a || res.button_b || res.sw || res.check);
    ASSERT_TRUE(scene.sw_value);
    TEARDOWN();
    PASS();
}
#endif

/* Disabled widgets */

#if defined(CONFIG_MODULE_BASIC)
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
#endif

#if defined(CONFIG_MODULE_INPUT)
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
#endif

/* Modal focus trap and Escape */

#if defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_OVERLAY)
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
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT) && \
    defined(CONFIG_MODULE_OVERLAY)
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
#endif

#if defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_OVERLAY)
static void test_behavior_escape_closes_topmost_dialog(void)
{
    TEST(behavior_escape_closes_topmost_dialog);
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
    ASSERT_TRUE(iui_overlay_is_open(ctx, &opts));

    /* Another key leaves it open; Escape closes it, choosing no button */
    test_key(ctx, IUI_KEY_ENTER);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_TRUE(dialog.open);
    test_key(ctx, IUI_KEY_ESCAPE);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_FALSE(dialog.open);
    ASSERT_FALSE(iui_overlay_is_open(ctx, &opts));
    ASSERT_EQ(dialog.selected_button, -1);

    /* The widgets behind it have their input back */
    dialog_frame(ctx, &scene, &dialog, &res);
    iui_set_focus(ctx, "S");
    test_key(ctx, IUI_KEY_ENTER);
    dialog_frame(ctx, &scene, &dialog, &res);
    ASSERT_TRUE(res.sw);
    ASSERT_TRUE(scene.sw_value);
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_OVERLAY)
static void test_behavior_escape_closes_fullscreen_dialog(void)
{
    TEST(behavior_escape_closes_fullscreen_dialog);
    SETUP();
    iui_fullscreen_dialog_state dialog = {0};
    iui_overlay_opts_t opts = {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                               .state = &dialog,
                               .title = "T",
                               .screen_w = SCREEN_W,
                               .screen_h = SCREEN_H};

    iui_overlay_open(ctx, &opts);
    for (int i = 0; i < 2; i++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_overlay_begin(ctx, &opts);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(dialog.open);
    test_key(ctx, IUI_KEY_ESCAPE);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_overlay_begin(ctx, &opts);
    iui_end_frame(ctx);
    ASSERT_FALSE(dialog.open);
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
static void test_behavior_escape_without_dialog_does_nothing(void)
{
    TEST(behavior_escape_without_dialog_does_nothing);
    SETUP();

    run_frame(ctx, &scene, SHOW_ALL);
    iui_set_focus(ctx, "S");
    run_frame(ctx, &scene, SHOW_ALL);
    test_key(ctx, IUI_KEY_ESCAPE);
    results_t res = run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_FALSE(res.sw || scene.sw_value);
    ASSERT_TRUE(iui_has_focus(ctx, "S")); /* the focus is the host's to clear */
    TEARDOWN();
    PASS();
}
#endif

/* The opts of an overlay of kind @k over the test screen */
#define OVERLAY(k, st, ...) \
    {.kind = (k),           \
     .state = (st),         \
     .screen_w = SCREEN_W,  \
     .screen_h = SCREEN_H,  \
     __VA_ARGS__}

/* One overlay of each kind that Escape closes, with its state and the flag that
 * says it is open
 */
typedef struct {
    const char *name;
    iui_overlay_opts_t opts;
    bool *open;
    bool modal; /* holds a modal (else a standard surface) */
} escape_case_t;

#if defined(CONFIG_MODULE_NAVIGATION) && defined(CONFIG_MODULE_SEARCH)
/* One frame of the overlay: begun and ended as an application does */
static void escape_frame(iui_context *ctx, const escape_case_t *c)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    if (c->opts.kind == IUI_OVERLAY_NAV_DRAWER) {
        iui_nav_opts_t nav = {
            .kind = IUI_NAV_DRAWER, .state = c->opts.state, .size = SCREEN_H};
        if (iui_nav_begin(ctx, &nav))
            iui_nav_end(ctx, &nav);
    } else if (iui_overlay_begin(ctx, &c->opts) > 0 &&
               (c->opts.kind == IUI_OVERLAY_MENU ||
                c->opts.kind == IUI_OVERLAY_BOTTOM_SHEET ||
                c->opts.kind == IUI_OVERLAY_SIDE_SHEET ||
                c->opts.kind == IUI_OVERLAY_SEARCH_VIEW)) {
        iui_overlay_end(ctx, &c->opts);
    }
    iui_end_frame(ctx);
}
#endif

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_NAVIGATION) && \
    defined(CONFIG_MODULE_OVERLAY) && defined(CONFIG_MODULE_PICKER) &&       \
    defined(CONFIG_MODULE_SEARCH)
static void test_behavior_escape_closes_each_overlay(void)
{
    TEST(behavior_escape_closes_each_overlay);
    SETUP();
    iui_menu_state menu = {0};
    iui_search_view_state search = {0};
    iui_date_picker_state date = {0};
    iui_time_picker_state time = {0};
    iui_bottom_sheet_state modal_bottom = {.modal = true, .height = 80.f};
    iui_bottom_sheet_state bottom = {.height = 80.f};
    iui_side_sheet_state modal_side = {.modal = true};
    iui_side_sheet_state side = {0};
    iui_nav_drawer_state modal_drawer = {.modal = true};
    iui_nav_drawer_state drawer = {0};
    const escape_case_t cases[] = {
        {"menu", OVERLAY(IUI_OVERLAY_MENU, &menu), &menu.open, true},
        {"search view", OVERLAY(IUI_OVERLAY_SEARCH_VIEW, &search), &search.open,
         true},
        {"date picker",
         OVERLAY(IUI_OVERLAY_DATE_PICKER, &date, .year = 2024, .month = 5),
         &date.open, true},
        {"time picker", OVERLAY(IUI_OVERLAY_TIME_PICKER, &time, .hour = 9),
         &time.open, true},
        {"modal bottom sheet", OVERLAY(IUI_OVERLAY_BOTTOM_SHEET, &modal_bottom),
         &modal_bottom.open, true},
        {"bottom sheet", OVERLAY(IUI_OVERLAY_BOTTOM_SHEET, &bottom),
         &bottom.open, false},
        {"modal side sheet", OVERLAY(IUI_OVERLAY_SIDE_SHEET, &modal_side),
         &modal_side.open, true},
        {"side sheet", OVERLAY(IUI_OVERLAY_SIDE_SHEET, &side), &side.open,
         false},
        {"modal drawer", OVERLAY(IUI_OVERLAY_NAV_DRAWER, &modal_drawer),
         &modal_drawer.open, true},
        {"drawer", OVERLAY(IUI_OVERLAY_NAV_DRAWER, &drawer), &drawer.open,
         false},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const escape_case_t *c = &cases[i];
        iui_overlay_open(ctx, &c->opts);
        for (int f = 0; f < 70; f++)
            escape_frame(ctx, c);
        if (!*c->open) {
            printf("%s did not open\n", c->name);
            ASSERT_TRUE(*c->open);
        }

        /* Another key leaves it open; Escape closes it */
        test_key(ctx, IUI_KEY_ENTER);
        escape_frame(ctx, c);
        ASSERT_TRUE(*c->open);
        test_key(ctx, IUI_KEY_ESCAPE);
        escape_frame(ctx, c);
        if (*c->open) {
            printf("Escape did not close the %s\n", c->name);
            ASSERT_FALSE(*c->open);
        }

        /* The key was taken: a second overlay below would not see it */
        ASSERT_EQ(ctx->key_pressed, (int) IUI_KEY_NONE);

        /* Closed for good, and its modal is gone once it has animated out */
        for (int f = 0; f < 70; f++)
            escape_frame(ctx, c);
        ASSERT_FALSE(*c->open);
        ASSERT_EQ(ctx->modal.depth, 0);
    }
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_OVERLAY)
static void test_behavior_escape_closes_only_the_topmost_overlay(void)
{
    TEST(behavior_escape_closes_only_the_topmost_overlay);
    SETUP();
    iui_dialog_state dialog = {0};
    iui_menu_state menu = {0};
    iui_overlay_opts_t dialog_opts = {.kind = IUI_OVERLAY_DIALOG,
                                      .state = &dialog,
                                      .title = "T",
                                      .message = "M",
                                      .buttons = "OK",
                                      .screen_w = SCREEN_W,
                                      .screen_h = SCREEN_H};
    iui_overlay_opts_t menu_opts = {.kind = IUI_OVERLAY_MENU, .state = &menu};

    iui_overlay_open(ctx, &dialog_opts);
    iui_overlay_open(ctx, &menu_opts);
    for (int i = 0; i < 3; i++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_overlay_begin(ctx, &dialog_opts);
        if (iui_overlay_begin(ctx, &menu_opts) > 0)
            iui_overlay_end(ctx, &menu_opts);
        iui_end_frame(ctx);
    }
    ASSERT_TRUE(dialog.open && menu.open);

    /* The first Escape closes the menu, the second the dialog */
    for (int press = 0; press < 2; press++) {
        test_key(ctx, IUI_KEY_ESCAPE);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_overlay_begin(ctx, &dialog_opts);
        if (iui_overlay_begin(ctx, &menu_opts) > 0)
            iui_overlay_end(ctx, &menu_opts);
        iui_end_frame(ctx);
        ASSERT_EQ(menu.open, false);
        ASSERT_EQ(dialog.open, press == 0);
    }
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_OVERLAY)
/* A standard surface does not take Escape from a modal above it */
static void test_behavior_escape_leaves_a_standard_sheet_under_a_modal(void)
{
    TEST(behavior_escape_leaves_a_standard_sheet_under_a_modal);
    SETUP();
    iui_bottom_sheet_state sheet = {.height = 80.f};
    iui_dialog_state dialog = {0};
    iui_overlay_opts_t sheet_opts = {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                     .state = &sheet,
                                     .screen_w = SCREEN_W,
                                     .screen_h = SCREEN_H};
    iui_overlay_opts_t dialog_opts = {.kind = IUI_OVERLAY_DIALOG,
                                      .state = &dialog,
                                      .title = "T",
                                      .message = "M",
                                      .buttons = "OK",
                                      .screen_w = SCREEN_W,
                                      .screen_h = SCREEN_H};
    iui_overlay_open(ctx, &sheet_opts);
    iui_overlay_open(ctx, &dialog_opts);
    for (int frame = 0; frame < 4; frame++) {
        /* Frames 0-1 open them; Escape in frame 2 closes the dialog, not the
         * sheet below it
         */
        if (frame == 2)
            test_key(ctx, IUI_KEY_ESCAPE);
        iui_begin_frame(ctx, 1.f / 60.f);
        if (iui_overlay_begin(ctx, &sheet_opts) > 0)
            iui_overlay_end(ctx, &sheet_opts);
        iui_overlay_begin(ctx, &dialog_opts);
        iui_end_frame(ctx);
        ASSERT_TRUE(sheet.open);
        ASSERT_EQ(dialog.open, frame < 2);
    }
    /* With the dialog gone the next Escape reaches the sheet */
    test_key(ctx, IUI_KEY_ESCAPE);
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_overlay_begin(ctx, &sheet_opts) > 0)
        iui_overlay_end(ctx, &sheet_opts);
    iui_end_frame(ctx);
    ASSERT_FALSE(sheet.open);
    TEARDOWN();
    PASS();
}

/* The documented limit of the Escape order: a standard surface drawn before a
 * modal that opens in the same frame takes the key, and the modal stays open
 * for the next one. Drawn the other way round, the modal takes it.
 */
static void test_behavior_escape_goes_to_a_surface_drawn_before_a_new_modal(
    void)
{
    TEST(behavior_escape_goes_to_a_surface_drawn_before_a_new_modal);
    for (int modal_first = 0; modal_first < 2; modal_first++) {
        SETUP();
        iui_bottom_sheet_state sheet = {.height = 80.f};
        iui_dialog_state dialog = {0};
        iui_overlay_opts_t sheet_opts =
            OVERLAY(IUI_OVERLAY_BOTTOM_SHEET, &sheet);
        iui_overlay_opts_t dialog_opts =
            OVERLAY(IUI_OVERLAY_DIALOG, &dialog, .title = "T", .message = "M",
                    .buttons = "OK");
        iui_overlay_open(ctx, &sheet_opts);
        for (int i = 0; i < 3; i++) {
            iui_begin_frame(ctx, 1.f / 60.f);
            if (iui_overlay_begin(ctx, &sheet_opts) > 0)
                iui_overlay_end(ctx, &sheet_opts);
            iui_end_frame(ctx);
        }
        ASSERT_TRUE(sheet.open);

        /* The dialog opens in the frame the key arrives in */
        iui_overlay_open(ctx, &dialog_opts);
        test_key(ctx, IUI_KEY_ESCAPE);
        iui_begin_frame(ctx, 1.f / 60.f);
        if (modal_first)
            iui_overlay_begin(ctx, &dialog_opts);
        if (iui_overlay_begin(ctx, &sheet_opts) > 0)
            iui_overlay_end(ctx, &sheet_opts);
        if (!modal_first)
            iui_overlay_begin(ctx, &dialog_opts);
        iui_end_frame(ctx);
        ASSERT_EQ(sheet.open, (bool) modal_first);
        ASSERT_EQ(dialog.open, (bool) !modal_first);

        /* The next Escape takes what is left, so the dialog was really there to
         * take it
         */
        test_key(ctx, IUI_KEY_ESCAPE);
        iui_begin_frame(ctx, 1.f / 60.f);
        if (iui_overlay_begin(ctx, &sheet_opts) > 0)
            iui_overlay_end(ctx, &sheet_opts);
        iui_overlay_begin(ctx, &dialog_opts);
        iui_end_frame(ctx);
        ASSERT_FALSE(sheet.open);
        ASSERT_FALSE(dialog.open);
        TEARDOWN();
    }
    PASS();
}
#endif

#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_INPUT)
/* Escape ends the editing of a text field, and only then closes a standard
 * sheet drawn after it
 */
static void test_behavior_escape_ends_editing_before_closing_a_sheet(void)
{
    TEST(behavior_escape_ends_editing_before_closing_a_sheet);
    SETUP();
    iui_bottom_sheet_state sheet = {.height = 80.f};
    iui_overlay_opts_t opts = OVERLAY(IUI_OVERLAY_BOTTOM_SHEET, &sheet);

    iui_overlay_open(ctx, &opts);
    iui_set_focus(ctx, "T");
    for (int i = 0; i < 5; i++) {
        if (i >= 3)
            test_key(ctx, IUI_KEY_ESCAPE);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
        iui_textfield(ctx, scene.text, sizeof(scene.text), &scene.edit,
                      &(iui_textfield_options) {.placeholder = "T"});
        iui_end_window(ctx);
        if (iui_overlay_begin(ctx, &opts) > 0)
            iui_overlay_end(ctx, &opts);
        iui_end_frame(ctx);
        if (i == 2)
            ASSERT_TRUE(ctx->focused_edit == scene.text && sheet.open);
        if (i == 3) /* the first Escape ends the editing */
            ASSERT_TRUE(ctx->focused_edit == NULL && sheet.open);
    }
    ASSERT_FALSE(sheet.open); /* the second closes the sheet */
    TEARDOWN();
    PASS();
}
#endif

/* Text field focus tracking */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
static void field_only_frame(iui_context *ctx, scene_t *scene, bool drawn)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    iui_button(
        ctx, &(iui_button_options) {.label = "A", .alignment = IUI_ALIGN_LEFT});
    if (drawn)
        iui_textfield(ctx, scene->text, sizeof(scene->text), &scene->edit,
                      &(iui_textfield_options) {.placeholder = "T"});
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void test_behavior_hidden_field_stops_editing(void)
{
    TEST(behavior_hidden_field_stops_editing);
    SETUP();

    /* Tab into the field, as opposed to a click */
    field_only_frame(ctx, &scene, true);
    iui_set_focus(ctx, "T");
    field_only_frame(ctx, &scene, true);
    ASSERT_TRUE(ctx->focused_edit == scene.text);

    /* A frame without the field ends the editing, and typing goes nowhere */
    field_only_frame(ctx, &scene, false);
    ASSERT_NULL(ctx->focused_edit);
    test_char(ctx, 'x');
    field_only_frame(ctx, &scene, false);
    ASSERT_EQ(scene.text[0], '\0');

    /* The keyboard focus is the field's name, so it edits again when drawn */
    field_only_frame(ctx, &scene, true);
    ASSERT_TRUE(ctx->focused_edit == scene.text);

    /* Another widget taking the focus in the frame it hides ends it too */
    iui_focus_next(ctx);
    field_only_frame(ctx, &scene, false);
    ASSERT_NULL(ctx->focused_edit);
    field_only_frame(ctx, &scene, true);
    ASSERT_NULL(ctx->focused_edit);
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_NAVIGATION) && defined(CONFIG_MODULE_SEARCH)
/* A search view closed by Escape takes its auto-focused editing with it */
static void test_behavior_closed_search_view_stops_editing(void)
{
    TEST(behavior_closed_search_view_stops_editing);
    SETUP();
    iui_search_view_state search = {0};
    escape_case_t c = {"search", OVERLAY(IUI_OVERLAY_SEARCH_VIEW, &search),
                       &search.open, true};

    iui_overlay_open(ctx, &c.opts);
    for (int i = 0; i < 3; i++)
        escape_frame(ctx, &c);
    ASSERT_TRUE(ctx->focused_edit == search.query);
    test_key(ctx, IUI_KEY_ESCAPE);
    escape_frame(ctx, &c);
    ASSERT_FALSE(search.open);
    ASSERT_NULL(ctx->focused_edit);
    TEARDOWN();
    PASS();
}
#endif

/* Visible focus indicator */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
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
#endif

/* Sliders and text fields in the Tab order */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
/* A slider named "V", a text field named "T" and a button "A", in a window. The
 * slider has steps of ten.
 */
static results_t field_frame(iui_context *ctx,
                             scene_t *scene,
                             bool slider_disabled)
{
    results_t res = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    res.sw = iui_slider(ctx, &scene->slider_value, 0.f, 100.f, 10.f,
                        &(iui_slider_options) {.start_text = "V",
                                               .disabled = slider_disabled})
                 .committed;
    iui_textfield(ctx, scene->text, sizeof(scene->text), &scene->edit,
                  &(iui_textfield_options) {.placeholder = "T"});
    res.button_a = iui_button(
        ctx, &(iui_button_options) {.label = "A", .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return res;
}

static void test_behavior_tab_reaches_slider_and_textfield(void)
{
    TEST(behavior_tab_reaches_slider_and_textfield);
    SETUP();
    static const char *const order[] = {"V", "T", "A"};

    field_frame(ctx, &scene, false);
    for (size_t i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
        iui_focus_next(ctx);
        field_frame(ctx, &scene, false);
        ASSERT_TRUE(iui_has_focus(ctx, order[i]));
    }

    /* A disabled slider is skipped */
    iui_clear_focus(ctx);
    iui_focus_next(ctx);
    field_frame(ctx, &scene, true);
    field_frame(ctx, &scene, true);
    ASSERT_TRUE(iui_has_focus(ctx, "T"));
    TEARDOWN();
    PASS();
}

static void test_behavior_arrow_keys_move_focused_slider(void)
{
    TEST(behavior_arrow_keys_move_focused_slider);
    SETUP();
    scene.slider_value = 50.f;

    field_frame(ctx, &scene, false);
    /* Keys reach a slider only while it has focus */
    test_key(ctx, IUI_KEY_RIGHT);
    results_t res = field_frame(ctx, &scene, false);
    ASSERT_FALSE(res.sw);
    ASSERT_TRUE(scene.slider_value == 50.f);

    iui_set_focus(ctx, "V");
    field_frame(ctx, &scene, false);
    test_key(ctx, IUI_KEY_RIGHT);
    res = field_frame(ctx, &scene, false);
    ASSERT_TRUE(res.sw); /* one key press is one committed change */
    ASSERT_TRUE(scene.slider_value == 60.f);
    test_key(ctx, IUI_KEY_LEFT);
    field_frame(ctx, &scene, false);
    test_key(ctx, IUI_KEY_LEFT);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.slider_value == 40.f);
    test_key(ctx, IUI_KEY_HOME);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.slider_value == 0.f);
    test_key(ctx, IUI_KEY_LEFT); /* stops at the end of the range */
    res = field_frame(ctx, &scene, false);
    ASSERT_FALSE(res.sw);
    ASSERT_TRUE(scene.slider_value == 0.f);
    test_key(ctx, IUI_KEY_END);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.slider_value == 100.f);

    /* A disabled slider keeps its value */
    test_key(ctx, IUI_KEY_LEFT);
    field_frame(ctx, &scene, true);
    ASSERT_TRUE(scene.slider_value == 100.f);
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC)
/* A window holding a range slider named "R", then a button "A" */
static results_t range_frame(iui_context *ctx,
                             scene_t *scene,
                             bool range_disabled)
{
    results_t res = {0};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    res.sw =
        iui_range_slider(ctx, &scene->range, 0.f, 100.f, 10.f,
                         &(iui_slider_options) {.start_text = "R",
                                                .disabled = range_disabled})
            .committed;
    res.button_a = iui_button(
        ctx, &(iui_button_options) {.label = "A", .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return res;
}

static void test_behavior_range_slider_has_two_tab_stops(void)
{
    TEST(behavior_range_slider_has_two_tab_stops);
    SETUP();
    scene.range =
        (iui_range_slider_state) {.value_low = 20.f, .value_high = 80.f};

    /* Low thumb, high thumb, then the button; both thumbs keep their identity
     * as the frames go by
     */
    range_frame(ctx, &scene, false);
    iui_focus_next(ctx);
    range_frame(ctx, &scene, false);
    uint32_t low = iui_get_focused_id(ctx);
    ASSERT_TRUE(low != 0 && iui_has_focus(ctx, "R"));
    iui_focus_next(ctx);
    range_frame(ctx, &scene, false);
    uint32_t high = iui_get_focused_id(ctx);
    ASSERT_TRUE(high != 0 && high != low && iui_has_focus(ctx, "R"));
    range_frame(ctx, &scene, false);
    ASSERT_EQ(iui_get_focused_id(ctx), high);
    iui_focus_next(ctx);
    range_frame(ctx, &scene, false);
    ASSERT_TRUE(iui_has_focus(ctx, "A"));

    /* Shift+Tab walks back through both */
    iui_focus_prev(ctx);
    range_frame(ctx, &scene, false);
    ASSERT_EQ(iui_get_focused_id(ctx), high);
    iui_focus_prev(ctx);
    range_frame(ctx, &scene, false);
    ASSERT_EQ(iui_get_focused_id(ctx), low);

    /* A disabled one is skipped */
    iui_clear_focus(ctx);
    iui_focus_next(ctx);
    range_frame(ctx, &scene, true);
    range_frame(ctx, &scene, true);
    ASSERT_TRUE(iui_has_focus(ctx, "A"));
    TEARDOWN();
    PASS();
}

static void test_behavior_arrow_keys_move_focused_range_thumb(void)
{
    TEST(behavior_arrow_keys_move_focused_range_thumb);
    SETUP();
    scene.range =
        (iui_range_slider_state) {.value_low = 20.f, .value_high = 80.f};

    /* Keys reach a range slider only while a thumb has focus */
    range_frame(ctx, &scene, false);
    test_key(ctx, IUI_KEY_RIGHT);
    results_t res = range_frame(ctx, &scene, false);
    ASSERT_FALSE(res.sw);
    ASSERT_TRUE(scene.range.value_low == 20.f &&
                scene.range.value_high == 80.f);

    /* The low thumb: one committed step per key, and never past the high one */
    iui_focus_next(ctx);
    range_frame(ctx, &scene, false);
    test_key(ctx, IUI_KEY_RIGHT);
    res = range_frame(ctx, &scene, false);
    ASSERT_TRUE(res.sw);
    ASSERT_TRUE(scene.range.value_low == 30.f &&
                scene.range.value_high == 80.f);
    test_key(ctx, IUI_KEY_END);
    range_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.range.value_low == 80.f &&
                scene.range.value_high == 80.f);
    test_key(ctx, IUI_KEY_RIGHT);
    res = range_frame(ctx, &scene, false);
    ASSERT_FALSE(res.sw);
    test_key(ctx, IUI_KEY_HOME);
    range_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.range.value_low == 0.f && scene.range.value_high == 80.f);

    /* The high thumb, and never below the low one */
    iui_focus_next(ctx);
    range_frame(ctx, &scene, false);
    test_key(ctx, IUI_KEY_LEFT);
    range_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.range.value_low == 0.f && scene.range.value_high == 70.f);
    test_key(ctx, IUI_KEY_END);
    range_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.range.value_high == 100.f);
    scene.range.value_low = 40.f;
    test_key(ctx, IUI_KEY_HOME);
    range_frame(ctx, &scene, false);
    ASSERT_TRUE(scene.range.value_low == 40.f &&
                scene.range.value_high == 40.f);

    /* A disabled range slider keeps its values */
    test_key(ctx, IUI_KEY_RIGHT);
    range_frame(ctx, &scene, true);
    ASSERT_TRUE(scene.range.value_low == 40.f &&
                scene.range.value_high == 40.f);
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
static void test_behavior_tab_starts_and_ends_text_editing(void)
{
    TEST(behavior_tab_starts_and_ends_text_editing);
    SETUP();

    field_frame(ctx, &scene, false);
    iui_set_focus(ctx, "T");
    field_frame(ctx, &scene, false);
    test_char(ctx, 'x');
    field_frame(ctx, &scene, false);
    test_char(ctx, ' '); /* Space is text here, and activates nothing */
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(strcmp(scene.text, "x ") == 0);

    /* Tab to the button ends the editing: typing goes nowhere */
    iui_focus_next(ctx);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(iui_has_focus(ctx, "A"));
    test_char(ctx, 'y');
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(strcmp(scene.text, "x ") == 0);

    /* Shift+Tab back starts it again, at the end of the text */
    iui_focus_prev(ctx);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(iui_has_focus(ctx, "T"));
    scene.edit.cursor = 2;
    test_char(ctx, 'z');
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(strcmp(scene.text, "x z") == 0);
    TEARDOWN();
    PASS();
}

static void test_behavior_click_in_textfield_sets_the_tab_start(void)
{
    TEST(behavior_click_in_textfield_sets_the_tab_start);
    SETUP();

    field_frame(ctx, &scene, false);
    /* The text field is the second stop of the order: click its center */
    iui_set_focus(ctx, "T");
    field_frame(ctx, &scene, false);
    uint32_t id = iui_get_focused_id(ctx);
    ASSERT_TRUE(id != 0);
    float x = ctx->focus_centers[1][0], y = ctx->focus_centers[1][1];
    iui_clear_focus(ctx);
    field_frame(ctx, &scene, false);

    /* A click into it makes it the focus, so Tab goes on to the button and
     * Shift+Tab back to the slider, not to the ends of the order
     */
    test_simulate_click(ctx, x, y);
    field_frame(ctx, &scene, false);
    field_frame(ctx, &scene, false);
    ASSERT_EQ(iui_get_focused_id(ctx), id);
    iui_focus_next(ctx);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(iui_has_focus(ctx, "A"));
    iui_set_focus(ctx, "T");
    field_frame(ctx, &scene, false);
    iui_focus_prev(ctx);
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(iui_has_focus(ctx, "V"));
    TEARDOWN();
    PASS();
}

static void test_behavior_clear_focus_ends_text_editing(void)
{
    TEST(behavior_clear_focus_ends_text_editing);
    SETUP();

    field_frame(ctx, &scene, false);
    iui_set_focus(ctx, "T");
    field_frame(ctx, &scene, false);
    test_char(ctx, 'a');
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(strcmp(scene.text, "a") == 0);
    iui_clear_focus(ctx);
    field_frame(ctx, &scene, false);
    test_char(ctx, 'b');
    field_frame(ctx, &scene, false);
    ASSERT_TRUE(strcmp(scene.text, "a") == 0);
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC)
static void test_behavior_slider_end_holds_on_an_uneven_step(void)
{
    TEST(behavior_slider_end_holds_on_an_uneven_step);
    SETUP();
    float value = 0.f;
    iui_value_result res = {0};

    /* A range of 10 in steps of 3: End is the last step, 9, and stays there */
    for (int frame = 0; frame < 4; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
        res = iui_slider(ctx, &value, 0.f, 10.f, 3.f,
                         &(iui_slider_options) {.start_text = "V"});
        iui_end_window(ctx);
        iui_end_frame(ctx);
        if (frame == 0)
            iui_set_focus(ctx, "V");
        if (frame == 1)
            test_key(ctx, IUI_KEY_END);
    }
    ASSERT_FALSE(res.changed || res.committed); /* idle on the last frame */
    ASSERT_TRUE(value == 9.f);
    TEARDOWN();
    PASS();
}
#endif

/* Directional focus */

#if defined(CONFIG_MODULE_BASIC)
/* A grid of nine buttons "1" to "9", three to a row */
static void grid_frame(iui_context *ctx)
{
    static const char *const labels[] = {"1", "2", "3", "4", "5",
                                         "6", "7", "8", "9"};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 3,
                                                .cell_w = 50.f,
                                                .cell_h = 40.f,
                                                .pad = 5.f});
    for (int i = 0; i < 9; i++) {
        iui_button(ctx, &(iui_button_options) {.label = labels[i],
                                               .alignment = IUI_ALIGN_CENTER});
        iui_layout_next(ctx, NULL);
    }
    iui_layout_end(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Focus @from, move in @dir and report whether focus is now on @to */
static bool grid_move(iui_context *ctx,
                      const char *from,
                      iui_focus_direction dir,
                      const char *to)
{
    iui_set_focus(ctx, from);
    grid_frame(ctx);
    iui_focus_move(ctx, dir);
    grid_frame(ctx);
    grid_frame(ctx);
    return iui_has_focus(ctx, to);
}

static void test_behavior_focus_moves_by_direction_in_grid(void)
{
    TEST(behavior_focus_moves_by_direction_in_grid);
    SETUP();

    grid_frame(ctx);
    ASSERT_TRUE(grid_move(ctx, "1", IUI_FOCUS_RIGHT, "2"));
    ASSERT_TRUE(grid_move(ctx, "2", IUI_FOCUS_DOWN, "5"));
    ASSERT_TRUE(grid_move(ctx, "5", IUI_FOCUS_LEFT, "4"));
    ASSERT_TRUE(grid_move(ctx, "4", IUI_FOCUS_UP, "1"));
    ASSERT_TRUE(grid_move(ctx, "5", IUI_FOCUS_DOWN, "8"));
    ASSERT_TRUE(grid_move(ctx, "5", IUI_FOCUS_RIGHT, "6"));
    ASSERT_TRUE(grid_move(ctx, "9", IUI_FOCUS_UP, "6"));

    /* With nothing focused, any direction starts at the first widget */
    iui_clear_focus(ctx);
    grid_frame(ctx);
    iui_focus_move(ctx, IUI_FOCUS_DOWN);
    grid_frame(ctx);
    ASSERT_TRUE(iui_has_focus(ctx, "1"));

    /* An invalid direction does nothing */
    iui_focus_move(ctx, (iui_focus_direction) 0);
    iui_focus_move(ctx, (iui_focus_direction) 99);
    grid_frame(ctx);
    grid_frame(ctx);
    ASSERT_TRUE(iui_has_focus(ctx, "1"));
    TEARDOWN();
    PASS();
}

static void test_behavior_focus_move_wraps_in_its_row_or_column(void)
{
    TEST(behavior_focus_move_wraps_in_its_row_or_column);
    SETUP();

    grid_frame(ctx);
    ASSERT_TRUE(grid_move(ctx, "3", IUI_FOCUS_RIGHT, "1"));
    ASSERT_TRUE(grid_move(ctx, "4", IUI_FOCUS_LEFT, "6"));
    ASSERT_TRUE(grid_move(ctx, "8", IUI_FOCUS_DOWN, "2"));
    ASSERT_TRUE(grid_move(ctx, "1", IUI_FOCUS_UP, "7"));
    TEARDOWN();
    PASS();
}

/* A column of buttons, each of its own width, one to a row */
static void list_frame(iui_context *ctx)
{
    static const char *const labels[] = {"Open", "Save as", "X", "Close all",
                                         "Quit"};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        iui_button(ctx, &(iui_button_options) {.label = labels[i],
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void test_behavior_focus_moves_along_a_list(void)
{
    TEST(behavior_focus_moves_along_a_list);
    SETUP();
    static const char *const order[] = {"Open", "Save as", "X", "Close all",
                                        "Quit"};

    list_frame(ctx);
    iui_set_focus(ctx, "Open");
    list_frame(ctx);
    for (size_t i = 1; i < sizeof(order) / sizeof(order[0]); i++) {
        iui_focus_move(ctx, IUI_FOCUS_DOWN);
        list_frame(ctx);
        list_frame(ctx);
        ASSERT_TRUE(iui_has_focus(ctx, order[i]));
    }
    /* Past the last item, focus wraps to the first, and back */
    iui_focus_move(ctx, IUI_FOCUS_DOWN);
    list_frame(ctx);
    ASSERT_TRUE(iui_has_focus(ctx, "Open"));
    iui_focus_move(ctx, IUI_FOCUS_UP);
    list_frame(ctx);
    ASSERT_TRUE(iui_has_focus(ctx, "Quit"));
    iui_focus_move(ctx, IUI_FOCUS_UP);
    list_frame(ctx);
    ASSERT_TRUE(iui_has_focus(ctx, "Close all"));
    TEARDOWN();
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
/* Twelve buttons in a scroll region that shows about three of them */
static void scroll_frame(iui_context *ctx, scene_t *scene)
{
    char label[8];
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, SCREEN_W, SCREEN_H, 0);
    iui_scroll_begin(ctx, &scene->scroll, 0.f, 100.f, NULL);
    for (int i = 0; i < 12; i++) {
        snprintf(label, sizeof(label), "%d", i);
        iui_button(ctx, &(iui_button_options) {.label = label,
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
    }
    iui_scroll_end(ctx, &scene->scroll);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void test_behavior_focus_reveals_scrolled_out_widget(void)
{
    TEST(behavior_focus_reveals_scrolled_out_widget);
    SETUP();

    scroll_frame(ctx, &scene);
    scroll_frame(ctx, &scene); /* the content size is known from here */
    iui_set_focus(ctx, "0");
    scroll_frame(ctx, &scene);
    ASSERT_TRUE(scene.scroll.scroll_y == 0.f);

    /* Moving down the list scrolls it, a little each time */
    float last = 0.f;
    for (int i = 1; i <= 11; i++) {
        iui_focus_move(ctx, IUI_FOCUS_DOWN);
        scroll_frame(ctx, &scene);
        scroll_frame(ctx, &scene);
        char name[8];
        snprintf(name, sizeof(name), "%d", i);
        ASSERT_TRUE(iui_has_focus(ctx, name));
        ASSERT_TRUE(scene.scroll.scroll_y >= last);
        last = scene.scroll.scroll_y;
    }
    ASSERT_TRUE(last > 0.f);
    ASSERT_TRUE(last <= scene.scroll.content_h - 100.f);

    /* Wrapping to the top brings the first one back; so does Shift+Tab from the
     * end (Tab reveals like a direction)
     */
    iui_focus_move(ctx, IUI_FOCUS_DOWN);
    scroll_frame(ctx, &scene);
    scroll_frame(ctx, &scene);
    ASSERT_TRUE(iui_has_focus(ctx, "0"));
    ASSERT_TRUE(scene.scroll.scroll_y == 0.f);
    iui_focus_prev(ctx);
    scroll_frame(ctx, &scene);
    scroll_frame(ctx, &scene);
    ASSERT_TRUE(iui_has_focus(ctx, "11"));
    ASSERT_TRUE(scene.scroll.scroll_y > 0.f);

    /* The region is left where the user scrolled it while focus stays put */
    iui_scroll_to(&scene.scroll, 0.f, 0.f);
    scroll_frame(ctx, &scene);
    scroll_frame(ctx, &scene);
    ASSERT_TRUE(scene.scroll.scroll_y == 0.f);
    TEARDOWN();
    PASS();
}
#endif

/* High-contrast focus ring */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
/* Pixels of @color in the frame just drawn */
static int count_pixels(uint32_t color)
{
    int n = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++)
        n += g_pixels[i] == color;
    return n;
}
#endif

#define RING_COLOR 0xFFFF0000u /* a red no MD3 theme draws with */

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
static int ring_pixels(iui_context *ctx,
                       scene_t *scene,
                       show_t widget,
                       const char *name,
                       uint32_t ring)
{
    iui_theme_t theme = *iui_theme_light();
    theme.focus_ring = ring;
    iui_set_theme(ctx, &theme);
    iui_set_focus(ctx, name);
    clear_pixels();
    run_frame(ctx, scene, widget);
    clear_pixels();
    run_frame(ctx, scene, widget);
    return count_pixels(RING_COLOR);
}

static void test_behavior_high_contrast_ring_is_opt_in(void)
{
    TEST(behavior_high_contrast_ring_is_opt_in);
    SETUP();
    const iui_theme_t *light = iui_theme_light(), *dark = iui_theme_dark();

    /* The built-in themes keep the MD3 ring, and the field is the last one */
    ASSERT_EQ(light->focus_ring, 0u);
    ASSERT_EQ(dark->focus_ring, 0u);
    ASSERT_EQ(ring_pixels(ctx, &scene, SHOW_ALL, "A", 0), 0);

    /* Set, it draws an outline of its color on each focusable widget */
    ASSERT_TRUE(ring_pixels(ctx, &scene, SHOW_BUTTON, "A", RING_COLOR) > 0);
    ASSERT_TRUE(ring_pixels(ctx, &scene, SHOW_SWITCH, "S", RING_COLOR) > 0);
    ASSERT_TRUE(ring_pixels(ctx, &scene, SHOW_CHECKBOX, "C", RING_COLOR) > 0);
    ASSERT_TRUE(ring_pixels(ctx, &scene, SHOW_RADIO, "R", RING_COLOR) > 0);
    ASSERT_TRUE(ring_pixels(ctx, &scene, SHOW_FIELD, "T", RING_COLOR) > 0);
    ASSERT_EQ(ring_pixels(ctx, &scene, SHOW_FIELD, "T", 0), 0);

    /* It is the outline of the focused widget, not a fill: a few pixels */
    ASSERT_TRUE(ring_pixels(ctx, &scene, SHOW_BUTTON, "A", RING_COLOR) <
                SCREEN_W * 2 * 2 + SCREEN_H * 2 * 2);

    /* Nothing focused, nothing drawn */
    iui_clear_focus(ctx);
    clear_pixels();
    run_frame(ctx, &scene, SHOW_ALL);
    ASSERT_EQ(count_pixels(RING_COLOR), 0);
    TEARDOWN();
    PASS();
}
#endif

#ifdef CONFIG_FEATURE_ACCESSIBILITY
static void test_behavior_high_contrast_ring_color_contrasts_surface(void)
{
    TEST(behavior_high_contrast_ring_color_contrasts_surface);

    /* The theme's on_surface, a candidate for the ring, is at least 3:1 (WCAG
     * non-text contrast) against the surface and the containers a widget sits
     * on, in both built-in themes (not against every fill: see iui_theme_t)
     */
    const iui_theme_t *themes[] = {iui_theme_light(), iui_theme_dark()};
    for (int i = 0; i < 2; i++) {
        const iui_theme_t *t = themes[i];
        ASSERT_TRUE(iui_contrast_ratio(t->on_surface, t->surface) >= 3.f);
        ASSERT_TRUE(iui_contrast_ratio(t->on_surface, t->surface_container) >=
                    3.f);
        ASSERT_TRUE(iui_contrast_ratio(t->on_surface,
                                       t->surface_container_high) >= 3.f);
    }
    PASS();
}

/* WCAG 1.4.11 asks 3:1 for the parts of a control that identify it. The
 * indicator is two parts, and each keeps it against what it is drawn on:
 *
 * - the MD3 ring is the primary color, 2dp clear of the widget, so it lies on
 *   the surface behind the widget and never on a fill;
 * - the high-contrast outline is just inside the widget, on its fill. No one
 *   color has 3:1 on every fill: on_surface has it on the surfaces and
 *   containers but only 2.65:1 (light) and 1.32:1 (dark) on a primary fill,
 *   where on_primary has it. The outline is meant to be set to on_surface and
 *   the primary-filled widgets (filled button, switch track on, slider) to
 *   rely on the outer ring, which has 3:1 against what is behind.
 */
static void test_behavior_focus_indicator_keeps_contrast(void)
{
    TEST(behavior_focus_indicator_keeps_contrast);
    const iui_theme_t *themes[] = {iui_theme_light(), iui_theme_dark()};
    for (int i = 0; i < 2; i++) {
        const iui_theme_t *t = themes[i];
        const uint32_t behind[] = {t->surface, t->surface_container,
                                   t->surface_container_high};
        for (size_t b = 0; b < sizeof(behind) / sizeof(behind[0]); b++)
            ASSERT_TRUE(iui_contrast_ratio(t->primary, behind[b]) >= 3.f);

        /* The fills a focused widget has besides primary */
        const uint32_t fills[] = {
            t->surface_container,         t->surface_container_high,
            t->surface_container_highest, t->secondary_container,
            t->primary_container,         t->surface_variant};
        for (size_t f = 0; f < sizeof(fills) / sizeof(fills[0]); f++)
            ASSERT_TRUE(iui_contrast_ratio(t->on_surface, fills[f]) >= 3.f);

        /* On a primary fill the outline needs on_primary; on_surface does not
         * reach 3:1 there, so a theme sets the outline per its widgets
         */
        ASSERT_TRUE(iui_contrast_ratio(t->on_primary, t->primary) >= 3.f);
        ASSERT_TRUE(iui_contrast_ratio(t->on_surface, t->primary) < 3.f);
    }
    PASS();
}
#endif

void run_behavior_tests(void)
{
    SECTION_BEGIN("Behavioral Conformance");

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_focus_order_is_draw_order();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_behavior_focus_prev_reverses_order();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_enter_activates_button();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_behavior_enter_toggles_switch_checkbox_radio();
    test_behavior_enter_without_focus_activates_nothing();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_space_activates_like_enter();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_behavior_disabled_slider_ignores_pointer();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_behavior_disabled_textfield_ignores_typing();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT) && \
    defined(CONFIG_MODULE_OVERLAY)
    test_behavior_modal_traps_focus_and_keys();
#endif
#if defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_OVERLAY)
    test_behavior_escape_closes_topmost_dialog();
#endif
#if defined(CONFIG_MODULE_OVERLAY)
    test_behavior_escape_closes_fullscreen_dialog();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_behavior_escape_without_dialog_does_nothing();
#endif
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_NAVIGATION) && \
    defined(CONFIG_MODULE_OVERLAY) && defined(CONFIG_MODULE_PICKER) &&       \
    defined(CONFIG_MODULE_SEARCH)
    test_behavior_escape_closes_each_overlay();
#endif
#if defined(CONFIG_MODULE_OVERLAY)
    test_behavior_escape_closes_only_the_topmost_overlay();
#endif
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_OVERLAY)
    test_behavior_escape_leaves_a_standard_sheet_under_a_modal();
    test_behavior_escape_goes_to_a_surface_drawn_before_a_new_modal();
#endif
#if defined(CONFIG_MODULE_CONTAINER) && defined(CONFIG_MODULE_INPUT)
    test_behavior_escape_ends_editing_before_closing_a_sheet();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_hidden_field_stops_editing();
#endif
#if defined(CONFIG_MODULE_NAVIGATION) && defined(CONFIG_MODULE_SEARCH)
    test_behavior_closed_search_view_stops_editing();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_tab_reaches_slider_and_textfield();
    test_behavior_arrow_keys_move_focused_slider();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_behavior_range_slider_has_two_tab_stops();
    test_behavior_arrow_keys_move_focused_range_thumb();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_tab_starts_and_ends_text_editing();
    test_behavior_click_in_textfield_sets_the_tab_start();
    test_behavior_clear_focus_ends_text_editing();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_behavior_slider_end_holds_on_an_uneven_step();
    test_behavior_focus_moves_by_direction_in_grid();
    test_behavior_focus_move_wraps_in_its_row_or_column();
    test_behavior_focus_moves_along_a_list();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
    test_behavior_focus_reveals_scrolled_out_widget();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_INPUT)
    test_behavior_focus_indicator_on_every_widget();
    test_behavior_high_contrast_ring_is_opt_in();
#endif
#ifdef CONFIG_FEATURE_ACCESSIBILITY
    test_behavior_high_contrast_ring_color_contrasts_surface();
    test_behavior_focus_indicator_keeps_contrast();
#endif

    SECTION_END();
}
