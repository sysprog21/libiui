/*
 * examples/accessibility.c - WCAG contrast, focus and screen-reader samples
 */

#include "demo.h"

static void accessibility_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    demo_window_begin(env, &demo_accessibility);

    const iui_theme_t *theme = iui_get_theme(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "THEME CONTRAST (WCAG 2.1)");
    int failures = iui_theme_validate_contrast(theme);
    if (failures == 0) {
        iui_text_styled(ui, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT,
                        "All color pairs pass WCAG AA");
    } else {
        iui_text_styled(ui, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT,
                        "Warning: %d pairs fail WCAG AA", failures);
    }

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "KEY CONTRAST RATIOS");
    float surface_ratio = iui_contrast_ratio(theme->on_surface, theme->surface);
    float primary_ratio = iui_contrast_ratio(theme->on_primary, theme->primary);
    float error_ratio = iui_contrast_ratio(theme->on_error, theme->error);

    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Text/Surface: %.1f:1 %s", surface_ratio,
                    surface_ratio >= 4.5f ? "(AA)" : "(FAIL)");
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Primary btn: %.1f:1 %s", primary_ratio,
                    primary_ratio >= 3.0f ? "(AA-lg)" : "(FAIL)");
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Error btn: %.1f:1 %s", error_ratio,
                    error_ratio >= 3.0f ? "(AA-lg)" : "(FAIL)");

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "KEYBOARD FOCUS (Tab/Shift+Tab)");
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Press Tab to cycle focus");

    static iui_checkbox_state_t a11y_check = IUI_CHECKBOX_UNCHECKED;
    iui_checkbox(ui, "Checkbox (Enter to toggle)", &a11y_check);

    static int a11y_radio = 0;
    iui_radio(ui, "Option A (Enter to select)", &a11y_radio, 0);
    iui_radio(ui, "Option B", &a11y_radio, 1);
    iui_radio(ui, "Option C", &a11y_radio, 2);

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "SCREEN READER HINTS");
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Semantic descriptions for widgets:");

    static char desc_buf[256];

    iui_a11y_hint cb_hint = {
        .label = "Enable notifications",
        .role = IUI_A11Y_ROLE_CHECKBOX,
        .state = a11y_check == IUI_CHECKBOX_CHECKED ? IUI_A11Y_STATE_CHECKED
                                                    : IUI_A11Y_STATE_NONE,
    };
    iui_a11y_describe(&cb_hint, desc_buf, sizeof(desc_buf));
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "CB: \"%s\"",
                    desc_buf);

    const char *radio_labels[] = {"Option A", "Option B", "Option C"};
    iui_a11y_hint radio_hint = {
        .label = radio_labels[a11y_radio == 0   ? 0
                              : a11y_radio == 1 ? 1
                                                : 2],
        .role = IUI_A11Y_ROLE_RADIO,
        .position_in_set = a11y_radio + 1,
        .set_size = 3,
        .state = IUI_A11Y_STATE_SELECTED,
    };
    iui_a11y_describe(&radio_hint, desc_buf, sizeof(desc_buf));
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Radio: \"%s\"",
                    desc_buf);

    static float a11y_slider = 75.f;
    iui_a11y_hint slider_hint = {
        .label = "Volume",
        .role = IUI_A11Y_ROLE_SLIDER,
        .value_now = a11y_slider,
        .value_max = 100.f,
    };
    iui_a11y_describe(&slider_hint, desc_buf, sizeof(desc_buf));
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Slider: \"%s\"",
                    desc_buf);

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "RELATIVE LUMINANCE");
    float surf_lum = iui_relative_luminance(theme->surface);
    float on_surf_lum = iui_relative_luminance(theme->on_surface);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Surface: %.3f",
                    surf_lum);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "On-Surface: %.3f",
                    on_surf_lum);

    demo_window_end(env);
}

const demo_t demo_accessibility = {
    .id = "accessibility",
    .title = "Accessibility",
    .label = "A11y",
    .width = 340,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = accessibility_draw,
};
