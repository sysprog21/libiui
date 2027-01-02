/*
 * examples/appbar.c - top app bar samples
 */

#include "demo.h"

static void appbar_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    demo_window_begin(env, &demo_appbar);

    static int appbar_tab = 0;
    static const char *appbar_tabs[] = {"Small", "Center", "Medium", "Large"};
    appbar_tab =
        iui_tabs(ui, appbar_tab, 4, appbar_tabs, NULL, IUI_TAB_PRIMARY);
    iui_newline(ui);

    /* Scroll state for collapsible variants */
    static iui_scroll_state appbar_scroll = {0};

    /* Get scroll offset for collapse animation */
    float scroll_offset = appbar_scroll.scroll_y;

    if (appbar_tab == 0) {
        /* Small App Bar (64dp, fixed) */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "SMALL APP BAR (64dp)");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Fixed height, title on left");
        iui_newline(ui);

        /* Draw app bar - returns true if nav icon clicked */
        if (iui_top_app_bar(ui, "Small Title", IUI_APPBAR_SMALL, 0))
            printf("Navigation icon clicked (Small)\n");
        /* Add action icons */
        if (iui_top_app_bar_action(ui, "search"))
            printf("Search action clicked\n");
        if (iui_top_app_bar_action(ui, "settings"))
            printf("Settings action clicked\n");

        iui_newline(ui);
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Click hamburger menu or action icons");

    } else if (appbar_tab == 1) {
        /* Center-aligned App Bar (64dp, fixed) */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "CENTER-ALIGNED (64dp)");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Fixed height, centered title");
        iui_newline(ui);

        if (iui_top_app_bar(ui, "Centered", IUI_APPBAR_CENTER, 0))
            printf("Navigation icon clicked (Center)\n");
        if (iui_top_app_bar_action(ui, "favorite"))
            printf("Favorite action clicked\n");

        iui_newline(ui);
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Title is centered in the bar");

    } else if (appbar_tab == 2) {
        /* Medium App Bar (112dp -> 64dp on scroll) */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "MEDIUM APP BAR (112dp)");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Collapses to 64dp on scroll, title at bottom");
        iui_newline(ui);

        if (iui_top_app_bar(ui, "Medium Bar", IUI_APPBAR_MEDIUM,
                            scroll_offset)) {
            printf("Navigation icon clicked (Medium)\n");
        }
        if (iui_top_app_bar_action(ui, "share"))
            printf("Share action clicked\n");
        if (iui_top_app_bar_action(ui, "bookmark"))
            printf("Bookmark action clicked\n");

        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Scroll content below:");
        iui_scroll_begin(ui, &appbar_scroll, 0.f, 180.f, NULL);
        for (int i = 0; i < 30; i++) {
            iui_text(ui, IUI_ALIGN_LEFT,
                     "Scrollable item %d - scroll to collapse", i + 1);
            iui_newline(ui);
        }
        iui_scroll_end(ui, &appbar_scroll);

    } else if (appbar_tab == 3) {
        /* Large App Bar (152dp -> 64dp on scroll) */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "LARGE APP BAR (152dp)");
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Collapses to 64dp, prominent title");
        iui_newline(ui);

        if (iui_top_app_bar(ui, "Large Title", IUI_APPBAR_LARGE,
                            scroll_offset)) {
            printf("Navigation icon clicked (Large)\n");
        }
        if (iui_top_app_bar_action(ui, "add"))
            printf("Add action clicked\n");
        if (iui_top_app_bar_action(ui, "edit"))
            printf("Edit action clicked\n");
        if (iui_top_app_bar_action(ui, "delete"))
            printf("Delete action clicked\n");

        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Scroll content below:");
        iui_scroll_begin(ui, &appbar_scroll, 0.f, 150.f, NULL);
        for (int i = 0; i < 30; i++) {
            iui_text(ui, IUI_ALIGN_LEFT,
                     "Large bar item %d - scroll to see collapse", i + 1);
            iui_newline(ui);
        }
        iui_scroll_end(ui, &appbar_scroll);
    }

    iui_divider(ui);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Scroll offset: %.0f px", scroll_offset);

    demo_window_end(env);
}

const demo_t demo_appbar = {
    .id = "appbar",
    .title = "Top App Bar",
    .label = "App Bar",
    .width = 420,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = appbar_draw,
};
