/*
 * examples/overlays.c - menus, dialogs, pickers and the snackbar of the panel
 */

#include "demo.h"

#ifdef CONFIG_MODULE_OVERLAY
static iui_menu_state file_menu;
static iui_menu_state edit_menu;
static iui_dialog_state confirm_dialog;
static iui_fullscreen_dialog_state fullscreen_dialog;
static iui_search_view_state search_view;
static int dropdown_selected;

/* Dropdown options (constant, not per-state) */
static const char *dropdown_options[] = {"Option 1", "Option 2", "Option 3",
                                         "Option 4"};

void overlay_open_menu(bool file, float x, float y)
{
    iui_overlay_close(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                     .state = file ? &edit_menu : &file_menu});
    iui_overlay_open(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                     .state = file ? &file_menu : &edit_menu,
                                     .x = x,
                                     .y = y});
}

void overlay_open_dialog(void)
{
    iui_overlay_open(NULL, &(iui_overlay_opts_t) {
                               .kind = IUI_OVERLAY_DIALOG,
                               .state = &confirm_dialog,
                               .title = "Confirm Action",
                               .message = "Are you sure you want to proceed?",
                               .buttons = "Confirm"});
}

void overlay_open_search(void)
{
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search_view});
}

void overlay_open_fullscreen(void)
{
    iui_overlay_open(
        NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                     .state = &fullscreen_dialog,
                                     .title = "Full-Screen Dialog"});
}
#endif /* CONFIG_MODULE_OVERLAY */

#ifdef CONFIG_MODULE_PICKER
static iui_date_picker_state date_picker;
static iui_time_picker_state time_picker;

void overlay_open_date_picker(void)
{
    time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &date_picker,
                                            .year = t->tm_year + 1900,
                                            .month = t->tm_mon + 1,
                                            .day = t->tm_mday});
}

void overlay_open_time_picker(void)
{
    time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &time_picker,
                                            .hour = t->tm_hour,
                                            .minute = t->tm_min,
                                            .use_24h = false});
}
#endif /* CONFIG_MODULE_PICKER */

static iui_snackbar_state snackbar;
static int snackbar_count;
static char snackbar_msg[64];

void overlay_show_snackbar(void)
{
    snackbar_count++;
    snprintf(snackbar_msg, sizeof(snackbar_msg), "Message #%d shown!",
             snackbar_count);
    iui_overlay_open(NULL, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                  .state = &snackbar,
                                                  .message = snackbar_msg,
                                                  .duration = 3.f,
                                                  .buttons = NULL});
}

void overlay_draw(iui_context *ui, int win_w, int win_h)
{
#ifdef CONFIG_MODULE_OVERLAY
    /* Menus */
    if (iui_overlay_begin(ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &file_menu})) {
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &file_menu},
                             &(iui_overlay_item_t) {
                                 .text = "New",
                                 .leading_icon = "doc",
                                 .trailing_text = "Ctrl+N",
                             })) {
            printf("File > New clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &file_menu});
        }
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &file_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Open...",
                                 .leading_icon = "folder",
                                 .trailing_text = "Ctrl+O",
                             })) {
            printf("File > Open clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &file_menu});
        }
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &file_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Save",
                                 .leading_icon = "save",
                                 .trailing_text = "Ctrl+S",
                             })) {
            printf("File > Save clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &file_menu});
        }
        iui_overlay_item(ui,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                .state = &file_menu},
                         &(iui_overlay_item_t) {.is_divider = true});
        iui_overlay_item(
            ui,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                   .state = &file_menu},
            &(iui_overlay_item_t) {.text = "Export", .disabled = true});
        iui_overlay_item(ui,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                .state = &file_menu},
                         &(iui_overlay_item_t) {.is_divider = true});
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &file_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Exit",
                                 .trailing_text = "Alt+F4",
                             })) {
            printf("File > Exit clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &file_menu});
        }
        iui_overlay_end(ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                   .state = &file_menu});
    }

    if (iui_overlay_begin(ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu})) {
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &edit_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Undo",
                                 .leading_icon = "undo",
                                 .trailing_text = "Ctrl+Z",
                             })) {
            printf("Edit > Undo clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu});
        }
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &edit_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Redo",
                                 .leading_icon = "redo",
                                 .trailing_text = "Ctrl+Y",
                             })) {
            printf("Edit > Redo clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu});
        }
        iui_overlay_item(ui,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                .state = &edit_menu},
                         &(iui_overlay_item_t) {.is_divider = true});
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &edit_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Cut",
                                 .trailing_text = "Ctrl+X",
                             })) {
            printf("Edit > Cut clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu});
        }
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &edit_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Copy",
                                 .trailing_text = "Ctrl+C",
                             })) {
            printf("Edit > Copy clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu});
        }
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &edit_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Paste",
                                 .trailing_text = "Ctrl+V",
                             })) {
            printf("Edit > Paste clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu});
        }
        iui_overlay_item(ui,
                         &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                .state = &edit_menu},
                         &(iui_overlay_item_t) {.is_gap = true});
        if (iui_overlay_item(ui,
                             &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                    .state = &edit_menu},
                             &(iui_overlay_item_t) {
                                 .text = "Select All",
                                 .trailing_text = "Ctrl+A",
                             })) {
            printf("Edit > Select All clicked\n");
            iui_overlay_close(ui,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &edit_menu});
        }
        iui_overlay_end(ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                   .state = &edit_menu});
    }

    /* Dialog */
    {
        int result = iui_overlay_begin(
            ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                       .state = &confirm_dialog,
                                       .screen_w = (float) win_w,
                                       .screen_h = (float) win_h});
        if (result >= 0) {
            if (result == 0) {
                printf("Dialog: Cancel clicked\n");
            } else if (result == 1) {
                printf("Dialog: Confirm clicked\n");
            }
        }
    }

    /* Full-Screen Dialog */
    if (iui_overlay_begin(
            ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = &fullscreen_dialog,
                                       .screen_w = (float) win_w,
                                       .screen_h = (float) win_h})) {
        if (iui_overlay_item(
                ui,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = &fullscreen_dialog},
                &(iui_overlay_item_t) {.text = "Save"})) {
            printf("Full-Screen Dialog: Save clicked\n");
            iui_overlay_close(ui, &(iui_overlay_opts_t) {
                                      .kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                      .state = &fullscreen_dialog});
        }
        /* Content area - demonstrate dropdown */
        iui_dropdown_options opts = {
            .options = dropdown_options,
            .option_count = 4,
            .selected_index = &dropdown_selected,
            .label = "Select Option",
            .helper_text = "Choose one of the options above",
            .disabled = false,
        };
        if (iui_dropdown(ui, &opts).changed) {
            printf("Dropdown selected: %s\n",
                   dropdown_options[dropdown_selected]);
        }
        iui_overlay_end(
            ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                       .state = &fullscreen_dialog});
    }

    /* Search View */
    if (iui_overlay_begin(
            ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                       .state = &search_view,
                                       .screen_w = (float) win_w,
                                       .screen_h = (float) win_h,
                                       .placeholder = "Search..."})) {
        /* Add search suggestions */
        if (iui_overlay_item(
                ui,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                       .state = &search_view},
                &(iui_overlay_item_t) {.leading_icon = "search",
                                       .text = "Recent search 1"})) {
            printf("Search suggestion 1 selected\n");
            iui_overlay_close(
                ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                           .state = &search_view});
        }
        if (iui_overlay_item(
                ui,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                       .state = &search_view},
                &(iui_overlay_item_t) {.leading_icon = "search",
                                       .text = "Recent search 2"})) {
            printf("Search suggestion 2 selected\n");
            iui_overlay_close(
                ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                           .state = &search_view});
        }
        if (iui_overlay_item(
                ui,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                       .state = &search_view},
                &(iui_overlay_item_t) {.leading_icon = "star",
                                       .text = "Saved item"})) {
            printf("Saved item selected\n");
            iui_overlay_close(
                ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                           .state = &search_view});
        }
        iui_overlay_end(ui,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                               .state = &search_view});
    }
#endif /* CONFIG_MODULE_OVERLAY */

#ifdef CONFIG_MODULE_PICKER
    /* Pickers */
    if (iui_overlay_begin(
            ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                       .state = &date_picker,
                                       .screen_w = (float) win_w,
                                       .screen_h = (float) win_h})) {
        printf("Date selected: %04d-%02d-%02d\n", date_picker.year,
               date_picker.month, date_picker.day);
    }

    if (iui_overlay_begin(
            ui, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                       .state = &time_picker,
                                       .screen_w = (float) win_w,
                                       .screen_h = (float) win_h})) {
        if (time_picker.use_24h) {
            printf("Time selected: %02d:%02d\n", time_picker.hour,
                   time_picker.minute);
        } else {
            printf("Time selected: %02d:%02d %s\n", time_picker.hour,
                   time_picker.minute, time_picker.is_pm ? "PM" : "AM");
        }
    }
#endif /* CONFIG_MODULE_PICKER */

    if (iui_overlay_begin(ui,
                          &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SNACKBAR,
                                                 .state = &snackbar,
                                                 .screen_w = (float) win_w,
                                                 .screen_h = (float) win_h})) {
        printf("Snackbar action clicked!\n");
    }
}
