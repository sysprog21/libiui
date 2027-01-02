/*
 * examples/textfield.c - text field samples
 */

#include "demo.h"

static void textfield_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    static char basic_text[64] = "";
    static iui_edit_state basic_edit = {0};
    static char password_text[64] = "";
    static iui_edit_state password_edit = {0};
    static bool password_visible = false;
    static char readonly_text[64] = "Read-only content";
    static iui_edit_state readonly_edit = {0};
    static char disabled_text[64] = "Disabled field";
    static iui_edit_state disabled_edit = {0};
    static char validated_text[64] = "";
    static iui_edit_state validated_edit = {0};
    /* Text selection demo state */
    static char selection_text[128] = "Select me with mouse drag";
    static iui_edit_state selection_edit = {0};
    /* Scroll state for the window content */
    static iui_scroll_state scroll = {0};

    demo_window_begin(env, &demo_textfield);

    /* Scrollable content area */
    iui_scroll_begin(ui, &scroll, 0.f, 360.f, NULL);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "BASIC (FILLED)");
    {
        iui_textfield_options opts = {
            .style = IUI_TEXTFIELD_FILLED,
            .placeholder = "Enter text...",
        };
        iui_textfield(ui, basic_text, sizeof(basic_text), &basic_edit, &opts);
    }
    iui_newline(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "SELECTION");
    {
        iui_textfield_options opts = {
            .style = IUI_TEXTFIELD_OUTLINED,
            .placeholder = "Select with mouse or Shift+arrows",
        };
        iui_textfield(ui, selection_text, sizeof(selection_text),
                      &selection_edit, &opts);
    }
    iui_newline(ui);

#ifdef CONFIG_MODULE_SEARCH
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "SEARCH BAR");
    {
        static char searchbar_text[256] = "";
        static size_t searchbar_cursor = 0;
        iui_value_result r = iui_search_bar(
            ui, searchbar_text, sizeof(searchbar_text), &searchbar_cursor,
            &(iui_search_bar_options) {.placeholder = "Search anything..."});
        if (r.committed) {
            printf("Search submitted: %s\n", searchbar_text);
        }
        if (r.changed && r.activated && !r.committed) {
            printf("Search cleared\n");
        }
    }
    iui_newline(ui);
#endif /* CONFIG_MODULE_SEARCH */

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "PASSWORD FIELD");
    {
        iui_textfield_options opts = {
            .style = IUI_TEXTFIELD_OUTLINED,
            .placeholder = "Enter password...",
            .trailing_icon = password_visible
                                 ? IUI_TEXTFIELD_ICON_VISIBILITY
                                 : IUI_TEXTFIELD_ICON_VISIBILITY_OFF,
            .password_mode = !password_visible,
        };
        iui_textfield(ui, password_text, sizeof(password_text), &password_edit,
                      &opts);
        if (password_edit.trailing_icon_clicked) {
            password_visible = !password_visible;
        }
    }
    iui_newline(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "VALIDATED FIELD");
    {
        size_t len = strlen(validated_text);
        enum iui_textfield_icon trailing = IUI_TEXTFIELD_ICON_NONE;
        if (len >= 3) {
            trailing = IUI_TEXTFIELD_ICON_CHECK;
        } else if (len > 0) {
            trailing = IUI_TEXTFIELD_ICON_ERROR;
        }
        iui_textfield_options opts = {
            .style = IUI_TEXTFIELD_FILLED,
            .placeholder = "Min 3 characters...",
            .trailing_icon = trailing,
        };
        iui_textfield(ui, validated_text, sizeof(validated_text),
                      &validated_edit, &opts);
    }
    iui_newline(ui);

    iui_divider(ui);
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "STATES");

    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Read-only:");
    {
        iui_textfield_options opts = {
            .style = IUI_TEXTFIELD_OUTLINED,
            .read_only = true,
        };
        iui_textfield(ui, readonly_text, sizeof(readonly_text), &readonly_edit,
                      &opts);
    }
    iui_newline(ui);

    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Disabled:");
    {
        iui_textfield_options opts = {
            .style = IUI_TEXTFIELD_FILLED,
            .disabled = true,
        };
        iui_textfield(ui, disabled_text, sizeof(disabled_text), &disabled_edit,
                      &opts);
    }

    iui_scroll_end(ui, &scroll);
    demo_window_end(env);
}

const demo_t demo_textfield = {
    .id = "textfield",
    .title = "TextField",
    .label = "TextField",
    .width = 390,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = textfield_draw,
};
