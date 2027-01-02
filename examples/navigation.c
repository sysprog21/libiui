/*
 * examples/navigation.c - navigation bar, rail and drawer samples
 */

#include "demo.h"

static void navigation_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    demo_window_begin(env, &demo_navigation);

    static int nav_tab = 0;
    static const char *nav_tabs[] = {"Rail", "Bar", "Drawer", "Toolbar"};
    nav_tab = iui_tabs(ui, nav_tab, 4, nav_tabs, NULL, IUI_TAB_PRIMARY);
    iui_newline(ui);

    if (nav_tab == 0) {
        /* Navigation Rail Demo */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "NAVIGATION RAIL");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Vertical navigation for tablet/desktop");
        iui_newline(ui);

        static iui_nav_rail_state rail_state = {0};

#ifdef CONFIG_MODULE_BASIC
        /* Toggle button for expanded state */
        if (iui_button(ui,
                       &(iui_button_options) {
                           .label = rail_state.expanded ? "Collapse" : "Expand",
                           .alignment = IUI_ALIGN_LEFT})) {
            rail_state.expanded = !rail_state.expanded;
        }
#else
        iui_text(ui, IUI_ALIGN_LEFT,
                 "Rail: %s (MODULE_BASIC required for toggle)",
                 rail_state.expanded ? "Expanded" : "Collapsed");
#endif
        iui_newline(ui);

        /* Get available area. iui_get_remaining_height() reads the live window
         * clip rect so it correctly accounts for title bar, padding, and
         * decorations — unlike (win.y + win.height - layout.y) which uses the
         * outer frame.
         *
         * Snap rail_height to the nearest row_h multiple so skip_rows advances
         * the cursor exactly to the rail bottom with 2 rows guaranteed for the
         * status text below: given
         *   avail_rows = floor((avail - 8) / row_h)
         *   rail_height = (avail_rows - 2) * row_h - 8
         * the cursor after skip_rows equals (avail_rows-2)*row_h, leaving at
         * least 2*row_h + remainder between cursor and clip_bottom.
         */
        iui_rect_t layout = iui_get_layout_rect(ui);
        float rail_x = layout.x;
        float rail_y = layout.y + 8.f;
        float row_h = fmaxf(1.f, layout.height); /* guard against uninit ctx */
        float avail = iui_get_remaining_height(ui);
        int avail_rows = (int) floorf((avail - 8.f) / row_h);
        float rail_height = fmaxf(80.f, (float) (avail_rows - 2) * row_h - 8.f);

        iui_nav_begin(ui, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL,
                                             .state = &rail_state,
                                             .x = rail_x,
                                             .y = rail_y,
                                             .size = rail_height});

        /* FAB at top */
        if (iui_nav_item(
                ui,
                &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail_state},
                &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = "edit"}))
            printf("Rail FAB clicked\n");

        /* Navigation items */
        if (iui_nav_item(
                ui,
                &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail_state},
                &(iui_nav_item_t) {
                    .icon = "home", .label = "Home", .index = 0}))
            printf("Selected Home\n");
        if (iui_nav_item(
                ui,
                &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail_state},
                &(iui_nav_item_t) {
                    .icon = "search", .label = "Search", .index = 1}))
            printf("Selected Search\n");
        if (iui_nav_item(
                ui,
                &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail_state},
                &(iui_nav_item_t) {
                    .icon = "favorite", .label = "Favorites", .index = 2}))
            printf("Selected Favorites\n");
        if (iui_nav_item(
                ui,
                &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail_state},
                &(iui_nav_item_t) {
                    .icon = "settings", .label = "Settings", .index = 3}))
            printf("Selected Settings\n");

        iui_nav_end(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail_state});

        /* Advance layout cursor past the rail. rail_y starts 8dp below
         * layout.y, so total vertical span from layout.y is (8 + rail_height).
         * Use ceilf to avoid landing inside the rail's last row.
         *
         * Subtract a small epsilon before ceiling to prevent FP rounding (e.g.
         * 8.f + (N*row_h - 8.f) may compute as N*row_h + epsilon) from silently
         * adding an extra row.
         *
         * Scale with row_h: at large values (row_h~100, N~1000) the ULP at
         * N*row_h is ~0.008f, so a fixed 0.01f would be unreliable; 1e-4*row_h
         * stays below 1 ULP.
         */
        float eps = fmaxf(0.01f, row_h * 1e-4f);
        int skip_rows = (int) ceilf((8.f + rail_height - eps) / row_h);
        for (int i = 0; i < skip_rows; i++)
            iui_newline(ui);
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Selected: %d",
                        rail_state.selected);
        iui_newline(ui);
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "State: %s",
                        rail_state.expanded ? "Expanded" : "Collapsed");

    } else if (nav_tab == 1) {
        /* Navigation Bar Demo */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "NAVIGATION BAR");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Bottom navigation for mobile");
        iui_newline(ui);

        static iui_nav_bar_state bar_state = {0};

        /* Content area simulation */
        iui_text_styled(ui, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER,
                        "Content Area");
        for (int i = 0; i < 6; i++)
            iui_newline(ui);

        const char *section_names[] = {"Home", "Search", "Favorites", "Profile",
                                       "Settings"};
        iui_text_styled(ui, IUI_TEXT_BODY_LARGE, IUI_ALIGN_CENTER,
                        "Current: %s", section_names[bar_state.selected]);
        iui_newline(ui);
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER,
                        "Tap items below to navigate");

        /* Push down to bottom */
        for (int i = 0; i < 5; i++)
            iui_newline(ui);

        /* Get position for bottom bar */
        iui_rect_t bar_layout = iui_get_layout_rect(ui);
        float bar_x = bar_layout.x;
        float bar_y = bar_layout.y + 60.f;
        float bar_width = bar_layout.width;

        iui_nav_begin(ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                             .state = &bar_state,
                                             .x = bar_x,
                                             .y = bar_y,
                                             .size = bar_width,
                                             .total_items = 5});

        iui_nav_item(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar_state},
            &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
        iui_nav_item(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar_state},
            &(iui_nav_item_t) {
                .icon = "search", .label = "Search", .index = 1});
        iui_nav_item(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar_state},
            &(iui_nav_item_t) {
                .icon = "favorite", .label = "Favorites", .index = 2});
        iui_nav_item(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar_state},
            &(iui_nav_item_t) {
                .icon = "person", .label = "Profile", .index = 3});
        iui_nav_item(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar_state},
            &(iui_nav_item_t) {
                .icon = "settings", .label = "Settings", .index = 4});

        iui_nav_end(
            ui, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar_state});

    } else if (nav_tab == 2) {
        /* Navigation Drawer Demo */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "NAVIGATION DRAWER");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Slide-out side panel");
        iui_newline(ui);

        static iui_nav_drawer_state drawer_state = {.modal = true};

#ifdef CONFIG_MODULE_BASIC
        /* Button to open drawer */
        if (iui_button(ui, &(iui_button_options) {.label = "Open Drawer",
                                                  .alignment = IUI_ALIGN_LEFT}))
            iui_overlay_open(
                ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_NAV_DRAWER,
                                           .state = &drawer_state});
#else
        iui_text(ui, IUI_ALIGN_LEFT,
                 "Drawer: %s (MODULE_BASIC required for button)",
                 drawer_state.open ? "Open" : "Closed");
#endif
        iui_newline(ui);

        /* Show current selection */
        const char *drawer_items[] = {"Inbox", "Starred", "Sent", "Drafts",
                                      "Trash"};
        iui_text_styled(ui, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT,
                        "Selected: %s", drawer_items[drawer_state.selected]);
        iui_newline(ui);

        /* Modal toggle */
        static bool drawer_modal = true;
        if (iui_switch(ui, "Modal (click outside to close)", &drawer_modal,
                       NULL, NULL)
                .changed) {
            drawer_state.modal = drawer_modal;
        }
        iui_newline(ui);

        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Animation progress: %.2f", drawer_state.anim_progress);

        /* Get position for drawer (left edge of window) */
        iui_rect_t drawer_layout = iui_get_layout_rect(ui);
        float drawer_x = drawer_layout.x - 8.f;
        float drawer_y = drawer_layout.y - 200.f;
        float drawer_height = 400.f;

        if (iui_nav_begin(ui, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                 .state = &drawer_state,
                                                 .x = drawer_x,
                                                 .y = drawer_y,
                                                 .size = drawer_height})) {
            iui_nav_item(ui,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                            .state = &drawer_state},
                         &(iui_nav_item_t) {
                             .icon = "inbox", .label = "Inbox", .index = 0});
            iui_nav_item(ui,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                            .state = &drawer_state},
                         &(iui_nav_item_t) {
                             .icon = "star", .label = "Starred", .index = 1});
            iui_nav_item(ui,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                            .state = &drawer_state},
                         &(iui_nav_item_t) {
                             .icon = "send", .label = "Sent", .index = 2});
            iui_nav_item(ui,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                            .state = &drawer_state},
                         &(iui_nav_item_t) {
                             .icon = "drafts", .label = "Drafts", .index = 3});
            iui_nav_item(ui,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                            .state = &drawer_state},
                         &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER});
            iui_nav_item(ui,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                            .state = &drawer_state},
                         &(iui_nav_item_t) {
                             .icon = "delete", .label = "Trash", .index = 4});

            iui_nav_end(ui, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                               .state = &drawer_state});
        }
    } else if (nav_tab == 3) {
        /* Toolbars: one docked across the window, one floating above it */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "TOOLBARS");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Docked and floating action bars");
        iui_newline(ui);

        static iui_toolbar_state docked = {0};
        static iui_toolbar_state floating = {.floating = true};
        static const char *const icons[] = {"edit", "share", "delete"};
        iui_rect_t area = iui_get_layout_rect(ui);
        for (int k = 0; k < 2; k++) {
            iui_nav_opts_t nav = {
                .kind = IUI_NAV_TOOLBAR,
                .state = k ? (void *) &floating : (void *) &docked,
                .x = area.x,
                .y = area.y + 8.f + (float) k * 88.f,
                .size = area.width,
                .total_items = 3};
            iui_nav_begin(ui, &nav);
            for (int i = 0; i < 3; i++)
                iui_nav_item(ui, &nav, &(iui_nav_item_t) {.icon = icons[i]});
            iui_nav_end(ui, &nav);
        }
    }

    demo_window_end(env);
}

const demo_t demo_navigation = {
    .id = "navigation",
    .title = "Navigation Demo",
    .label = "Nav",
    .width = 410,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = navigation_draw,
};
