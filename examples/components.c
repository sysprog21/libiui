/*
 * examples/components.c - tabbed window hosting the widget-family samples
 */

#include "components.h"
#include "demo.h"

void components_tab_buttons(iui_context *ui)
{
    /* Buttons Tab */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "BUTTON STYLES");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 2,
                                               .cell_w = 170,
                                               .cell_h = 30,
                                               .pad = 4});
    iui_button(ui, &(iui_button_options) {.label = "Filled",
                                          .alignment = IUI_ALIGN_CENTER,
                                          .style = IUI_BUTTON_FILLED});
    iui_layout_next(ui, NULL);
    iui_button(ui, &(iui_button_options) {.label = "Tonal",
                                          .alignment = IUI_ALIGN_CENTER,
                                          .style = IUI_BUTTON_TONAL});
    iui_layout_next(ui, NULL);
    iui_button(ui, &(iui_button_options) {.label = "Elevated",
                                          .alignment = IUI_ALIGN_CENTER,
                                          .style = IUI_BUTTON_ELEVATED});
    iui_layout_next(ui, NULL);
    iui_button(ui, &(iui_button_options) {.label = "Text",
                                          .alignment = IUI_ALIGN_CENTER,
                                          .style = IUI_BUTTON_TEXT});
    iui_layout_end(ui);

#ifdef CONFIG_MODULE_ACTION
    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "ICON BUTTONS");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 6,
                                               .cell_w = 60,
                                               .cell_h = 44,
                                               .pad = 4});
    iui_button(ui,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "settings",
                                      .icon_style = IUI_ICON_BUTTON_STANDARD});
    iui_layout_next(ui, NULL);
    iui_button(ui,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "search",
                                      .icon_style = IUI_ICON_BUTTON_STANDARD});
    iui_layout_next(ui, NULL);
    iui_button(ui,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "menu",
                                      .icon_style = IUI_ICON_BUTTON_STANDARD});
    iui_layout_next(ui, NULL);
    iui_button(ui,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "favorite",
                                      .icon_style = IUI_ICON_BUTTON_FILLED});
    iui_layout_next(ui, NULL);
    iui_button(ui, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                          .icon = "share",
                                          .icon_style = IUI_ICON_BUTTON_TONAL});
    iui_layout_next(ui, NULL);
    iui_button(ui,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "add",
                                      .icon_style = IUI_ICON_BUTTON_OUTLINED});
    iui_layout_end(ui);

    static bool icon_toggle_1 = false;
    static bool icon_toggle_2 = true;
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 2,
                                               .cell_w = 60,
                                               .cell_h = 44,
                                               .pad = 4});
    iui_button(ui,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "favorite",
                                      .icon_style = IUI_ICON_BUTTON_STANDARD,
                                      .selected = &icon_toggle_1});
    iui_layout_next(ui, NULL);
    iui_button(ui, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                          .icon = "bookmark",
                                          .icon_style = IUI_ICON_BUTTON_FILLED,
                                          .selected = &icon_toggle_2});
    iui_layout_end(ui);

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "FAB");
    iui_rect_t win_rect = iui_get_window_rect(ui);
    iui_rect_t layout = iui_get_layout_rect(ui);
    float fab_y = layout.y + 8.f;
    float x = win_rect.x + 12.f;

    iui_button(ui, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB,
                                          .x = x,
                                          .y = fab_y,
                                          .icon = "add",
                                          .fab_size = IUI_FAB_STANDARD});
    x += 64.f;
    iui_button(ui, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB,
                                          .x = x,
                                          .y = fab_y,
                                          .icon = "compose",
                                          .label = "New"});
    /* The menu opens upward over the rows above, at the right of the window */
    static bool fab_menu_open;
    static const char *const fab_items[] = {"Share", "Edit"};
    static const char *const fab_item_icons[] = {"share", "edit"};
    iui_button(ui, &(iui_button_options) {
                       .kind = IUI_BUTTON_KIND_FAB_MENU,
                       .x = win_rect.x + win_rect.width - IUI_FAB_SIZE - 16.f,
                       .y = fab_y,
                       .icon = "add",
                       .items = fab_items,
                       .item_icons = fab_item_icons,
                       .count = 2,
                       .open = &fab_menu_open});

    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 64.f})) {
        iui_layout_next(ui, NULL);
        iui_layout_end(ui);
    }

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "BUTTON GROUPS");
    static uint32_t group_sel = 1;
    static const char *const group_labels[] = {"Day", "Week", "Month"};
    iui_button_group(
        ui, &(iui_button_group_options) {
                .labels = group_labels, .count = 3, .selected = &group_sel});
    iui_button_group(
        ui, &(iui_button_group_options) {.kind = IUI_BUTTON_GROUP_STANDARD,
                                         .labels = group_labels,
                                         .count = 3,
                                         .style = IUI_BUTTON_FILLED});
    static bool split_open = false;
    static const char *const split_labels[] = {"Save"};
    iui_button_group(
        ui, &(iui_button_group_options) {.kind = IUI_BUTTON_GROUP_SPLIT,
                                         .labels = split_labels,
                                         .style = IUI_BUTTON_FILLED,
                                         .menu_open = &split_open});
#endif /* CONFIG_MODULE_ACTION */
}

void components_tab_widgets(iui_context *ui)
{
    /* Widgets Tab */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "SELECTION");

    static uint32_t seg_sel = 0;
    const char *seg_opts[] = {"Day", "Week", "Month"};
    iui_segmented(ui, seg_opts, 3, &seg_sel);

    static iui_checkbox_state_t chk1 = IUI_CHECKBOX_CHECKED;
    iui_checkbox(ui, "Remember me", &chk1);

    static int radio_val = 1;
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 3,
                                               .cell_w = 115,
                                               .cell_h = 24,
                                               .pad = 4});
    iui_radio(ui, "Small", &radio_val, 0);
    iui_layout_next(ui, NULL);
    iui_radio(ui, "Medium", &radio_val, 1);
    iui_layout_next(ui, NULL);
    iui_radio(ui, "Large", &radio_val, 2);
    iui_layout_end(ui);

    iui_divider(ui);

    static bool sw1 = true;
    iui_switch(ui, "Notifications", &sw1, "+", "-");

#ifdef CONFIG_MODULE_SELECTION
    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "CHIPS");

    iui_layout_begin(
        ui, &(iui_layout_opts_t) {
                .child_count = 3, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Add event", IUI_CHIP_ASSIST, "add", NULL);
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Settings", IUI_CHIP_ASSIST, "settings", NULL);
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Search", IUI_CHIP_ASSIST, "search", NULL);
    iui_layout_end(ui);

    static bool filter1 = false, filter2 = true, filter3 = false;
    iui_layout_begin(
        ui, &(iui_layout_opts_t) {
                .child_count = 3, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Active", IUI_CHIP_FILTER, NULL, &filter1);
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Pending", IUI_CHIP_FILTER, NULL, &filter2);
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Archived", IUI_CHIP_FILTER, NULL, &filter3);
    iui_layout_end(ui);

    static bool input1_vis = true, input2_vis = true;
    bool input1_removed = false, input2_removed = false;
    iui_layout_begin(
        ui, &(iui_layout_opts_t) {
                .child_count = 2, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
    iui_layout_next(ui, NULL);
    if (input1_vis) {
        iui_chip(ui, "user@mail.com", IUI_CHIP_INPUT, NULL, &input1_removed);
        if (input1_removed)
            input1_vis = false;
    }
    iui_layout_next(ui, NULL);
    if (input2_vis) {
        iui_chip(ui, "tag:important", IUI_CHIP_INPUT, NULL, &input2_removed);
        if (input2_removed)
            input2_vis = false;
    }
    iui_layout_end(ui);

    iui_layout_begin(
        ui, &(iui_layout_opts_t) {
                .child_count = 3, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Try this", IUI_CHIP_SUGGESTION, NULL, NULL);
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Popular", IUI_CHIP_SUGGESTION, NULL, NULL);
    iui_layout_next(ui, NULL);
    iui_chip(ui, "Recent", IUI_CHIP_SUGGESTION, NULL, NULL);
    iui_layout_end(ui);
#endif /* CONFIG_MODULE_SELECTION */

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "SCROLLABLE");

    static iui_scroll_state widget_scroll = {0};
    iui_scroll_begin(ui, &widget_scroll, 0.f, 60.f, NULL);
    for (int i = 0; i < 20; i++) {
        iui_text(ui, IUI_ALIGN_LEFT, "Scroll item %d", i + 1);
        iui_newline(ui);
    }
    iui_scroll_end(ui, &widget_scroll);
}

static void components_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    int screen_w = 0, screen_h = 0;
    g_iui_port.get_window_size(env->port, &screen_w, &screen_h);

    demo_window_begin(env, &demo_components);

    static int tab_sel = 0;
    static const char *tab_labels[] = {"Buttons", "Widgets", "Elevation",
                                       "Progress", "Extras"};
    tab_sel = iui_tabs(ui, tab_sel, 5, tab_labels, NULL, IUI_TAB_PRIMARY);
    iui_newline(ui);

    switch (tab_sel) {
    case 0:
        components_tab_buttons(ui);
        break;
    case 1:
        components_tab_widgets(ui);
        break;
    case 2:
        components_tab_elevation(ui);
        break;
    case 3:
        components_tab_progress(ui, env->dt);
        break;
    case 4:
        components_tab_extras(ui, (float) screen_w, (float) screen_h);
        break;
    }

    demo_window_end(env);
}

const demo_t demo_components = {
    .id = "components",
    .title = "UI Components",
    .label = "Components",
    .width = 420,
    .window_flags = IUI_WINDOW_RESIZABLE | IUI_WINDOW_AUTO_SIZE,
    .draw = components_draw,
};
