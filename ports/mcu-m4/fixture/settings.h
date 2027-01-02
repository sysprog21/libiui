/*
 * Settings-screen fixture
 *
 * One frame of a long list with toggles, radios, section headers and two
 * buttons. The benchmarks draw it at 480x800 and the Cortex-M4 port (see
 * ports/mcu-m4/) at 320x240, so both measure the same widgets. The list is
 * taller than the 320x240 frame and does not scroll: the rows below the window
 * are clipped, and the port records only the commands of the rows that show. It
 * is header only and uses no printf: every label is a constant string.
 */

#ifndef FIXTURE_SETTINGS_H
#define FIXTURE_SETTINGS_H

#include <stdbool.h>

/* Before iui.h, so the capacities match the library (see IUI_CONFIG_SIGNATURE)
 */
#include <iui_config.h>

#include "iui.h"

/* Build one frame (begin_frame .. end_frame) in a @w by @h window */
static inline void fixture_settings_frame(iui_context *ctx, float w, float h)
{
    static const char *const feature_labels[8] = {
        "Enable feature 1 (recommended)", "Enable feature 2 (recommended)",
        "Enable feature 3 (recommended)", "Enable feature 4 (recommended)",
        "Enable feature 5 (recommended)", "Enable feature 6 (recommended)",
        "Enable feature 7 (recommended)", "Enable feature 8 (recommended)",
    };
    static const char *const display_labels[8] = {
        "Display option 1", "Display option 2", "Display option 3",
        "Display option 4", "Display option 5", "Display option 6",
        "Display option 7", "Display option 8",
    };
    static const char *const themes[4] = {"Light", "Dark", "System default",
                                          "High contrast"};
    static iui_checkbox_state_t toggles[16];
    static int radio_val = 1;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "settings", 0, 0, w, h, 0);

    iui_text(ctx, IUI_ALIGN_LEFT, "General Settings");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 0; i < 8; i++)
        iui_checkbox(ctx, feature_labels[i], &toggles[i]);

    iui_text(ctx, IUI_ALIGN_LEFT, "Display");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 0; i < 8; i++)
        iui_checkbox(ctx, display_labels[i], &toggles[8 + i]);

    iui_text(ctx, IUI_ALIGN_LEFT, "Theme");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 0; i < 4; i++)
        iui_radio(ctx, themes[i], &radio_val, i);

    iui_text(ctx, IUI_ALIGN_LEFT, "About this application");
    iui_newline(ctx);
    iui_divider(ctx);
    iui_text(ctx, IUI_ALIGN_LEFT, "Version 1.4.2 (build 2891)");
    iui_newline(ctx);
    iui_text(ctx, IUI_ALIGN_LEFT,
             "Copyright 2024-2026 Example Corporation. All rights reserved.");
    iui_newline(ctx);

    iui_button(ctx, &(iui_button_options) {.label = "Check for updates",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Reset all settings",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_end_window(ctx);
    iui_end_frame(ctx);
}

#endif /* FIXTURE_SETTINGS_H */
