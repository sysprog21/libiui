/*
 * examples/lists.c - list component samples
 */

#include "demo.h"

static void lists_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    demo_window_begin(env, &demo_lists);

    static int list_tab = 0;
    static const char *list_tabs[] = {"Simple", "Two-line", "Controls"};
    list_tab = iui_tabs(ui, list_tab, 3, list_tabs, NULL, IUI_TAB_PRIMARY);
    iui_newline(ui);

    static iui_scroll_state list_scroll = {0};
    iui_scroll_begin(ui, &list_scroll, 0.f, 380.f, NULL);

    if (list_tab == 0) {
        /* Simple one-line lists */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "ONE-LINE LISTS");
        iui_newline(ui);

        static const char *const one_line[][2] = {
            {"Inbox", "mail"},        {"Starred", "star"},
            {"Sent", "send"},         {"Drafts", "edit"},
            {"Settings", "settings"}, {"Help & Feedback", "help"},
        };
        for (int i = 0; i < 6; i++) {
            if (i == 4)
                iui_list_divider(ui);
            iui_list_item_options item = {
                .headline = one_line[i][0],
                .leading_type = IUI_LIST_LEADING_ICON,
                .leading_icon = one_line[i][1],
            };
            if (iui_list_item(ui, &item))
                printf("%s clicked\n", one_line[i][0]);
        }

    } else if (list_tab == 1) {
        /* Two-line lists with supporting text */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "TWO-LINE LISTS");
        iui_newline(ui);

        static const char *const two_line[][3] = {
            {"John Doe", "Hey, are you free today?", "person"},
            {"Jane Smith", "Meeting rescheduled to 3pm", "person"},
            {"Project Update", "Sprint review tomorrow", "folder"},
        };
        for (int i = 0; i < 3; i++) {
            iui_list_item_options msg = {
                .type = IUI_LIST_TWO_LINE,
                .headline = two_line[i][0],
                .supporting = two_line[i][1],
                .leading_type = IUI_LIST_LEADING_ICON,
                .leading_icon = two_line[i][2],
            };
            if (iui_list_item(ui, &msg))
                printf("%s clicked\n", two_line[i][0]);
        }

        iui_list_divider(ui);

        /* With trailing meta text */
        iui_list_item_options item = {
            .type = IUI_LIST_TWO_LINE,
            .headline = "System Update",
            .supporting = "New version available",
            .leading_type = IUI_LIST_LEADING_ICON,
            .leading_icon = "refresh",
            .trailing_type = IUI_LIST_TRAILING_TEXT,
            .trailing_text = "2 min",
            .show_divider = true,
        };
        if (iui_list_item(ui, &item))
            printf("Update clicked\n");

        item.headline = "Storage Alert";
        item.supporting = "Running low on space";
        item.leading_icon = "warning";
        item.trailing_text = "5 min";
        item.show_divider = false;
        if (iui_list_item(ui, &item))
            printf("Storage clicked\n");

    } else if (list_tab == 2) {
        /* Lists with interactive controls */
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                        "LISTS WITH CONTROLS");
        iui_newline(ui);

        /* Checkbox lists */
        static bool check1 = false, check2 = true, check3 = false;

        iui_list_item_options item = {
            .type = IUI_LIST_TWO_LINE,
            .headline = "Enable notifications",
            .supporting = "Get alerts for new messages",
            .leading_type = IUI_LIST_LEADING_CHECKBOX,
            .checkbox_value = &check1,
            .show_divider = true,
        };
        iui_list_item(ui, &item);

        item.headline = "Auto-sync";
        item.supporting = "Sync data automatically";
        item.checkbox_value = &check2;
        iui_list_item(ui, &item);

        item.headline = "Dark mode";
        item.supporting = "Use dark color scheme";
        item.checkbox_value = &check3;
        item.show_divider = false;
        iui_list_item(ui, &item);

        iui_list_divider(ui);

        /* Switch lists */
        static bool switch1 = true, switch2 = false;

        item.headline = "Wi-Fi";
        item.supporting = "Connected to HomeNetwork";
        item.leading_type = IUI_LIST_LEADING_ICON;
        item.leading_icon = "wifi";
        item.trailing_type = IUI_LIST_TRAILING_SWITCH;
        item.checkbox_value = &switch1;
        item.show_divider = true;
        iui_list_item(ui, &item);

        item.headline = "Bluetooth";
        item.supporting = "Not connected";
        item.leading_icon = "bluetooth";
        item.checkbox_value = &switch2;
        item.show_divider = false;
        iui_list_item(ui, &item);

        iui_list_divider(ui);

        /* Radio button lists */
        static int sort_option = 0;
        iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Sort by:");
        iui_newline(ui);

        iui_list_item_options radio_item = {
            .headline = "Name",
            .leading_type = IUI_LIST_LEADING_RADIO,
            .radio_value = &sort_option,
            .radio_option = 0,
            .show_divider = true,
        };
        iui_list_item(ui, &radio_item);

        radio_item.headline = "Date";
        radio_item.radio_option = 1;
        iui_list_item(ui, &radio_item);

        radio_item.headline = "Size";
        radio_item.radio_option = 2;
        radio_item.show_divider = false;
        iui_list_item(ui, &radio_item);
    }

    iui_scroll_end(ui, &list_scroll);
    demo_window_end(env);
}

const demo_t demo_lists = {
    .id = "lists",
    .title = "Lists Demo",
    .label = "Lists",
    .width = 380,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = lists_draw,
};
