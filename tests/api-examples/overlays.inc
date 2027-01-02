/* Overlay and navigation examples */

static void api_example_overlays(iui_context *ctx)
{
    /* example: iui_overlay_open iui_overlay_begin iui_overlay_item iui_overlay_end */
    static iui_menu_state menu;
    iui_overlay_opts_t menu_opts = {.kind = IUI_OVERLAY_MENU, .state = &menu};
    menu_opts.x = 16.f; /* where the menu appears */
    menu_opts.y = 40.f;
    iui_overlay_open(ctx, &menu_opts);
    if (iui_overlay_begin(ctx, &menu_opts)) { /* 1: draw the items */
        if (iui_overlay_item(ctx, &menu_opts,
                             &(iui_overlay_item_t) {.text = "Open",
                                                    .trailing_text = "Ctrl+O"}))
            puts("open");
        iui_overlay_item(ctx, &menu_opts, &(iui_overlay_item_t) {.is_divider = true});
        iui_overlay_end(ctx, &menu_opts);
    }
    /* end */

    /* example: iui_overlay_close iui_overlay_is_open */
    if (iui_overlay_is_open(ctx, &menu_opts))
        iui_overlay_close(ctx, &menu_opts); /* state and modal are released */
    /* end */

    /* example: iui_overlay_dismissed */
    iui_overlay_opts_t modal = {.kind = IUI_OVERLAY_MODAL, .id = "confirm"};
    if (iui_overlay_begin(ctx, &modal)) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Sure?");
        iui_overlay_end(ctx, &modal);
        if (iui_overlay_dismissed(ctx)) /* a click outside the modal */
            iui_overlay_close(ctx, &modal);
    }
    /* end */

#if defined(CONFIG_MODULE_NAVIGATION)
    /* example: iui_nav_begin iui_nav_item iui_nav_end */
    static iui_nav_bar_state bar;
    iui_nav_opts_t nav = {.kind = IUI_NAV_BAR,
                          .state = &bar,
                          .y = 200.f,
                          .size = 320.f,
                          .total_items = 2};
    if (iui_nav_begin(ctx, &nav)) { /* only a closed drawer returns false */
        if (iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0}))
            puts("home");
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
        iui_nav_end(ctx, &nav);
    }
    /* end */
#endif
}
