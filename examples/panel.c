/*
 * examples/panel.c - control panel: demo toggles and action buttons
 *
 * The toggles come from the demo registry, so adding a demo needs no edit here.
 * The window height follows the number of toggles and actions.
 */

#include "demo.h"

/* Layout metrics of the panel; they mirror libiui's internal layout */
#define PANEL_FONT_HEIGHT 21.f
#define PANEL_ROW_HEIGHT (PANEL_FONT_HEIGHT * 1.5f) /* 31.5 */
#define PANEL_PADDING 8.f
#define PANEL_DIVIDER_HEIGHT 4.f

#define PANEL_TOGGLE_CELL_HEIGHT 26.f
#define PANEL_TOGGLE_GRID_PAD 4.f
#define PANEL_TOGGLE_COLS 2

#define PANEL_ACTION_CELL_HEIGHT 26.f
#define PANEL_ACTION_GRID_PAD 4.f
#define PANEL_ACTION_COLS 2

/* Text rows besides the grids: welcome, gap, menu bar (overlay module only),
 * gap and the FPS line
 */
#ifdef CONFIG_MODULE_OVERLAY
#define PANEL_CONTENT_ROWS 5
#else
#define PANEL_CONTENT_ROWS 4
#endif

typedef struct {
    const char *label;
    iui_button_style_t style;
    void (*run)(void);
} panel_action_t;

static const panel_action_t actions[] = {
#ifdef CONFIG_MODULE_OVERLAY
    {"Dialog Demo", IUI_BUTTON_FILLED, overlay_open_dialog},
#endif
    {"Snackbar", IUI_BUTTON_OUTLINED, overlay_show_snackbar},
#ifdef CONFIG_MODULE_PICKER
    {"Date Picker", IUI_BUTTON_TONAL, overlay_open_date_picker},
    {"Time Picker", IUI_BUTTON_TONAL, overlay_open_time_picker},
#endif
#ifdef CONFIG_MODULE_OVERLAY
    {"Search", IUI_BUTTON_TEXT, overlay_open_search},
    {"Fullscreen", IUI_BUTTON_TEXT, overlay_open_fullscreen},
#endif
};
#define ACTION_COUNT ((int) (sizeof(actions) / sizeof(actions[0])))

/* One toggle per demo plus the dark mode switch */
static int toggle_count(void)
{
    return (int) demo_count() + 1;
}

float demo_panel_height(void)
{
    /* Window structure (top to bottom):
     * 1. Title bar area: padding + row_height + padding
     * 2. "Welcome..." text, newline, divider, menu bar (overlay module only),
     *    newline, FPS text
     * 3. Toggle grid: one cell per demo and the dark mode switch
     * 4. Action button grid
     * 5. Bottom padding
     */
    const float title_area = PANEL_PADDING + PANEL_ROW_HEIGHT + PANEL_PADDING;
    const float content_rows = PANEL_ROW_HEIGHT * PANEL_CONTENT_ROWS;

    int toggle_rows =
        (toggle_count() + PANEL_TOGGLE_COLS - 1) / PANEL_TOGGLE_COLS;
    float toggle_grid =
        toggle_rows * (PANEL_TOGGLE_CELL_HEIGHT + PANEL_TOGGLE_GRID_PAD);

    int action_rows =
        (ACTION_COUNT + PANEL_ACTION_COLS - 1) / PANEL_ACTION_COLS;
    float action_grid =
        action_rows * (PANEL_ACTION_CELL_HEIGHT + PANEL_ACTION_GRID_PAD);

    return title_area + content_rows + PANEL_DIVIDER_HEIGHT + toggle_grid +
           action_grid + PANEL_PADDING;
}

#ifdef CONFIG_MODULE_OVERLAY
static void draw_menu_bar(iui_context *ui)
{
    iui_sizing_t menu_sizes[] = {IUI_FIXED(60), IUI_FIXED(60)};
    if (!iui_layout_begin(ui,
                          &(iui_layout_opts_t) {
                              .child_count = 2, .sizes = menu_sizes, .gap = 4}))
        return;
    iui_rect_t file_slot = iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "File",
                                              .alignment = IUI_ALIGN_CENTER,
                                              .style = IUI_BUTTON_TEXT}))
        overlay_open_menu(true, file_slot.x, file_slot.y + file_slot.height);
    iui_rect_t edit_slot = iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "Edit",
                                              .alignment = IUI_ALIGN_CENTER,
                                              .style = IUI_BUTTON_TEXT}))
        overlay_open_menu(false, edit_slot.x, edit_slot.y + edit_slot.height);
    iui_layout_end(ui);
}
#endif

/* Windows are exclusive: turning one on hides the others */
static void draw_toggles(iui_context *ui, bool *dark)
{
    const float pad = PANEL_TOGGLE_GRID_PAD;
    const float cell_w = (iui_get_layout_rect(ui).width - pad) * 0.5f;
    iui_layout_begin(ui,
                     &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                           .cols = 2,
                                           .cell_w = cell_w,
                                           .cell_h = PANEL_TOGGLE_CELL_HEIGHT,
                                           .pad = pad});
    for (size_t i = 0; i < demo_count(); i++) {
        const demo_t *demo = demo_at(i);
        bool *flag = demo_shown(i);
        if (iui_switch(ui, demo->label ? demo->label : demo->title, flag, NULL,
                       NULL)
                .changed &&
            *flag)
            demo_show_only(i);
        iui_layout_next(ui, NULL);
    }
    if (iui_switch(ui, "Dark mode", dark, NULL, NULL).changed)
        iui_set_theme(ui, *dark ? iui_theme_dark() : iui_theme_light());
    iui_layout_end(ui);
}

static void draw_actions(iui_context *ui)
{
    const float pad = PANEL_ACTION_GRID_PAD;
    const float cell_w = (iui_get_layout_rect(ui).width - pad) * 0.5f;
    iui_layout_begin(ui,
                     &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                           .cols = 2,
                                           .cell_w = cell_w,
                                           .cell_h = PANEL_ACTION_CELL_HEIGHT,
                                           .pad = pad});
    for (int i = 0; i < ACTION_COUNT; i++) {
        if (i > 0)
            iui_layout_next(ui, NULL);
        if (iui_button(ui, &(iui_button_options) {.label = actions[i].label,
                                                  .alignment = IUI_ALIGN_CENTER,
                                                  .style = actions[i].style}))
            actions[i].run();
    }
    iui_layout_end(ui);
}

void panel_draw(const demo_env_t *env, bool *dark, float fps)
{
    iui_context *ui = env->ui;

    iui_begin_window(ui, "libIUI Demo", 30, 30, 340, demo_panel_height(),
                     IUI_WINDOW_RESIZABLE);

    iui_text(ui, IUI_ALIGN_CENTER, "Welcome to immediate-mode UI");
    iui_newline(ui);
    iui_divider(ui);
#ifdef CONFIG_MODULE_OVERLAY
    draw_menu_bar(ui);
#endif
    iui_newline(ui);
    draw_toggles(ui, dark);
    draw_actions(ui);
    iui_text(ui, IUI_ALIGN_RIGHT, "FPS: %.1f", fps);

    iui_end_window(ui);
}
