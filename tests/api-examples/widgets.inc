/* Input and display widget examples */

static void api_example_widgets(iui_context *ctx)
{
    /* example: iui_button */
    if (iui_button(ctx, &(iui_button_options) {.label = "Save",
                                               .alignment = IUI_ALIGN_CENTER,
                                               .style = IUI_BUTTON_FILLED}))
        puts("saved");
    /* kinds: text (default), IUI_BUTTON_KIND_ICON, _FAB, _EXTENDED_FAB, _FAB_MENU */
    iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "settings"});
    iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = 260.f, .y = 180.f, .icon = "add"});
    static bool fab_open;
    static const char *const fab_items[] = {"Share", "Edit"};
    int which = -1;
    if (iui_button(ctx, &(iui_button_options) {
                            .kind = IUI_BUTTON_KIND_FAB_MENU,
                            .x = 300.f,
                            .y = 200.f,
                            .icon = "add",
                            .items = fab_items,
                            .count = 2,
                            .open = &fab_open,
                            .chosen = &which}))
        printf("item %d\n", which); /* the menu closes itself */
    /* end */

#if defined(CONFIG_MODULE_ACTION)
    /* example: iui_button_group */
    static uint32_t range = 1;
    static const char *const range_labels[] = {"Day", "Week", "Month"};
    iui_button_group(ctx, &(iui_button_group_options) {.labels = range_labels,
                                                       .count = 3,
                                                       .selected = &range});
    /* kinds: connected (default), IUI_BUTTON_GROUP_STANDARD, _SPLIT */
    static bool menu_open;
    static const char *const split_labels[] = {"Save"};
    int part = iui_button_group(ctx, &(iui_button_group_options) {
                                         .kind = IUI_BUTTON_GROUP_SPLIT,
                                         .labels = split_labels,
                                         .menu_open = &menu_open});
    if (part == 0)
        puts("saved"); /* 1 is the chevron, which toggles menu_open */
    /* end */
#endif

#if defined(CONFIG_MODULE_INPUT)
    /* example: iui_checkbox iui_radio iui_switch */
    static iui_checkbox_state_t agreed;
    static int size = 1;
    static bool wifi;
    iui_checkbox(ctx, "I agree", &agreed);
    iui_radio(ctx, "Small", &size, 0);
    iui_radio(ctx, "Large", &size, 1);
    iui_switch(ctx, "Wi-Fi", &wifi, NULL, NULL);
    /* end */
#endif

#if defined(CONFIG_MODULE_BASIC)
    /* example: iui_slider iui_range_slider */
    static float volume = 40.f;
    static iui_range_slider_state price = {.value_low = 20.f, .value_high = 80.f};
    /* changed: the value moved this frame; committed: the drag ended */
    if (iui_slider(ctx, &volume, 0.f, 100.f, 1.f, NULL).committed)
        printf("volume %.0f\n", volume);
    /* show_ticks marks each step of a stepped slider with a dot */
    if (iui_range_slider(ctx, &price, 0.f, 100.f, 10.f,
                         &(iui_slider_options) {.show_ticks = true})
            .changed)
        printf("range %.0f-%.0f\n", price.value_low, price.value_high);
    /* end */
#endif

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_NAVIGATION)
    /* example: iui_segmented iui_tabs */
    static uint32_t view;
    static int tab;
    const char *views[] = {"Day", "Week", "Month"};
    iui_segmented(ctx, views, 3, &view);
    iui_tabs(ctx, &tab, 3, views, NULL, IUI_TAB_PRIMARY);
    /* end */
#endif

#if defined(CONFIG_MODULE_SELECTION)
    /* example: iui_chip */
    static bool filter_on;
    iui_chip(ctx, "Open", IUI_CHIP_FILTER, NULL, &filter_on);
    /* end */
#endif

#if defined(CONFIG_MODULE_INPUT)
    /* example: iui_dropdown */
    static int choice;
    const char *fruits[] = {"Apple", "Pear", "Plum"};
    if (iui_dropdown(ctx, &(iui_dropdown_options) {.options = fruits,
                                                   .option_count = 3,
                                                   .selected_index = &choice,
                                                   .label = "Fruit"}).changed)
        printf("picked %s\n", fruits[choice]);
    /* end */

    /* example: iui_textfield */
    static char name[32] = "";
    static iui_edit_state name_edit;
    iui_value_result field = iui_textfield(
        ctx, name, sizeof(name), &name_edit,
        &(iui_textfield_options) {.placeholder = "Your name"});
    if (field.committed)
        printf("hello %s\n", name);
    /* end */
#endif

#if defined(CONFIG_MODULE_SEARCH)
    /* example: iui_search_bar */
    static char query[64] = "";
    static size_t query_cursor;
    iui_value_result found = iui_search_bar(
        ctx, query, sizeof(query), &query_cursor,
        &(iui_search_bar_options) {.placeholder = "Search"});
    if (found.committed)
        printf("search %s\n", query);
    /* end */
#endif

#if defined(CONFIG_MODULE_CONTAINER)
    /* example: iui_progress_linear iui_progress_circular */
    iui_progress_linear(ctx, 30.f, 100.f, false);
    iui_progress_circular(ctx, 0.f, 0.f, 32.f, true); /* indeterminate spinner */
    /* end */

    /* example: iui_loading_indicator */
    iui_loading_indicator(ctx, NULL); /* short wait of unknown length */
    iui_loading_indicator(ctx, &(iui_loading_options) {.contained = true});
    /* end */

    /* example: iui_tooltip iui_tooltip_rich */
    iui_button(ctx, &(iui_button_options) {.label = "Help"});
    iui_tooltip(ctx, "Opens the manual"); /* shows while the row above is hovered */
    iui_tooltip_rich(ctx, "Manual", "Opens the full manual", "Open");
    /* end */

    /* example: iui_badge_dot iui_badge_number */
    iui_badge_dot(ctx, 100.f, 20.f);       /* anchor: top right of an icon */
    iui_badge_number(ctx, 140.f, 20.f, 12, 99);
    /* end */

    /* example: iui_banner */
    int pressed = iui_banner(ctx, &(iui_banner_options) {.message = "Offline",
                                                         .action1 = "Retry",
                                                         .action2 = "Dismiss",
                                                         .icon = "info"});
    /* pressed is 0 for no action, 1 for action1, 2 for action2 */
    /* end */
    (void) pressed;
#endif

#if defined(CONFIG_MODULE_NAVIGATION)
    /* example: iui_top_app_bar iui_top_app_bar_action */
    if (iui_top_app_bar(ctx, "Inbox", IUI_APPBAR_SMALL, 0.f))
        puts("navigation icon clicked");
    if (iui_top_app_bar_action(ctx, "search"))
        puts("search clicked");
    /* end */
#endif
}
