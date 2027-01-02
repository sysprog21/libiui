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
    iui_menu_close(file ? &edit_menu : &file_menu);
    iui_menu_open(file ? &file_menu : &edit_menu, x, y);
}

void overlay_open_dialog(void)
{
    iui_dialog_show(&confirm_dialog, "Confirm Action",
                    "Are you sure you want to proceed?", "Confirm");
}

void overlay_open_search(void)
{
    iui_search_view_open(&search_view);
}

void overlay_open_fullscreen(void)
{
    iui_fullscreen_dialog_open(&fullscreen_dialog, "Full-Screen Dialog");
}
#endif /* CONFIG_MODULE_OVERLAY */

#ifdef CONFIG_MODULE_PICKER
static iui_date_picker_state date_picker;
static iui_time_picker_state time_picker;

void overlay_open_date_picker(void)
{
    time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    iui_date_picker_show(&date_picker, t->tm_year + 1900, t->tm_mon + 1,
                         t->tm_mday);
}

void overlay_open_time_picker(void)
{
    time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    iui_time_picker_show(&time_picker, t->tm_hour, t->tm_min, false);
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
    iui_snackbar_show(&snackbar, snackbar_msg, 3.f, NULL);
}

void overlay_draw(iui_context *ui, int win_w, int win_h)
{
#ifdef CONFIG_MODULE_OVERLAY
    /* Menus */
    if (iui_menu_begin(ui, &file_menu, NULL)) {
        if (iui_menu_add_item(ui, &file_menu,
                              &(iui_menu_item) {
                                  .text = "New",
                                  .leading_icon = "doc",
                                  .trailing_text = "Ctrl+N",
                              })) {
            printf("File > New clicked\n");
            iui_menu_close(&file_menu);
        }
        if (iui_menu_add_item(ui, &file_menu,
                              &(iui_menu_item) {
                                  .text = "Open...",
                                  .leading_icon = "folder",
                                  .trailing_text = "Ctrl+O",
                              })) {
            printf("File > Open clicked\n");
            iui_menu_close(&file_menu);
        }
        if (iui_menu_add_item(ui, &file_menu,
                              &(iui_menu_item) {
                                  .text = "Save",
                                  .leading_icon = "save",
                                  .trailing_text = "Ctrl+S",
                              })) {
            printf("File > Save clicked\n");
            iui_menu_close(&file_menu);
        }
        iui_menu_add_item(ui, &file_menu,
                          &(iui_menu_item) {.is_divider = true});
        iui_menu_add_item(
            ui, &file_menu,
            &(iui_menu_item) {.text = "Export", .disabled = true});
        iui_menu_add_item(ui, &file_menu,
                          &(iui_menu_item) {.is_divider = true});
        if (iui_menu_add_item(ui, &file_menu,
                              &(iui_menu_item) {
                                  .text = "Exit",
                                  .trailing_text = "Alt+F4",
                              })) {
            printf("File > Exit clicked\n");
            iui_menu_close(&file_menu);
        }
        iui_menu_end(ui, &file_menu);
    }

    if (iui_menu_begin(ui, &edit_menu, NULL)) {
        if (iui_menu_add_item(ui, &edit_menu,
                              &(iui_menu_item) {
                                  .text = "Undo",
                                  .leading_icon = "undo",
                                  .trailing_text = "Ctrl+Z",
                              })) {
            printf("Edit > Undo clicked\n");
            iui_menu_close(&edit_menu);
        }
        if (iui_menu_add_item(ui, &edit_menu,
                              &(iui_menu_item) {
                                  .text = "Redo",
                                  .leading_icon = "redo",
                                  .trailing_text = "Ctrl+Y",
                              })) {
            printf("Edit > Redo clicked\n");
            iui_menu_close(&edit_menu);
        }
        iui_menu_add_item(ui, &edit_menu,
                          &(iui_menu_item) {.is_divider = true});
        if (iui_menu_add_item(ui, &edit_menu,
                              &(iui_menu_item) {
                                  .text = "Cut",
                                  .trailing_text = "Ctrl+X",
                              })) {
            printf("Edit > Cut clicked\n");
            iui_menu_close(&edit_menu);
        }
        if (iui_menu_add_item(ui, &edit_menu,
                              &(iui_menu_item) {
                                  .text = "Copy",
                                  .trailing_text = "Ctrl+C",
                              })) {
            printf("Edit > Copy clicked\n");
            iui_menu_close(&edit_menu);
        }
        if (iui_menu_add_item(ui, &edit_menu,
                              &(iui_menu_item) {
                                  .text = "Paste",
                                  .trailing_text = "Ctrl+V",
                              })) {
            printf("Edit > Paste clicked\n");
            iui_menu_close(&edit_menu);
        }
        iui_menu_add_item(ui, &edit_menu, &(iui_menu_item) {.is_gap = true});
        if (iui_menu_add_item(ui, &edit_menu,
                              &(iui_menu_item) {
                                  .text = "Select All",
                                  .trailing_text = "Ctrl+A",
                              })) {
            printf("Edit > Select All clicked\n");
            iui_menu_close(&edit_menu);
        }
        iui_menu_end(ui, &edit_menu);
    }

    /* Dialog */
    {
        int result =
            iui_dialog(ui, &confirm_dialog, (float) win_w, (float) win_h);
        if (result >= 0) {
            if (result == 0) {
                printf("Dialog: Cancel clicked\n");
            } else if (result == 1) {
                printf("Dialog: Confirm clicked\n");
            }
        }
    }

    /* Full-Screen Dialog */
    if (iui_fullscreen_dialog_begin(ui, &fullscreen_dialog, (float) win_w,
                                    (float) win_h)) {
        if (iui_fullscreen_dialog_action(ui, &fullscreen_dialog, "Save")) {
            printf("Full-Screen Dialog: Save clicked\n");
            iui_fullscreen_dialog_close(&fullscreen_dialog);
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
        if (iui_dropdown(ui, &opts)) {
            printf("Dropdown selected: %s\n",
                   dropdown_options[dropdown_selected]);
        }
        iui_fullscreen_dialog_end(ui, &fullscreen_dialog);
    }

    /* Search View */
    if (iui_search_view_begin(ui, &search_view, (float) win_w, (float) win_h,
                              "Search...")) {
        /* Add search suggestions */
        if (iui_search_view_suggestion(ui, &search_view, "search",
                                       "Recent search 1")) {
            printf("Search suggestion 1 selected\n");
            iui_search_view_close(&search_view);
        }
        if (iui_search_view_suggestion(ui, &search_view, "search",
                                       "Recent search 2")) {
            printf("Search suggestion 2 selected\n");
            iui_search_view_close(&search_view);
        }
        if (iui_search_view_suggestion(ui, &search_view, "star",
                                       "Saved item")) {
            printf("Saved item selected\n");
            iui_search_view_close(&search_view);
        }
        iui_search_view_end(ui, &search_view);
    }
#endif /* CONFIG_MODULE_OVERLAY */

#ifdef CONFIG_MODULE_PICKER
    /* Pickers */
    if (iui_date_picker(ui, &date_picker, (float) win_w, (float) win_h)) {
        printf("Date selected: %04d-%02d-%02d\n", date_picker.year,
               date_picker.month, date_picker.day);
    }

    if (iui_time_picker(ui, &time_picker, (float) win_w, (float) win_h)) {
        if (time_picker.use_24h) {
            printf("Time selected: %02d:%02d\n", time_picker.hour,
                   time_picker.minute);
        } else {
            printf("Time selected: %02d:%02d %s\n", time_picker.hour,
                   time_picker.minute, time_picker.is_pm ? "PM" : "AM");
        }
    }
#endif /* CONFIG_MODULE_PICKER */

    if (iui_snackbar(ui, &snackbar, (float) win_w, (float) win_h)) {
        printf("Snackbar action clicked!\n");
    }
}
