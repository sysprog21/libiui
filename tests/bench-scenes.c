/*
 * Benchmark Scenes
 *
 * Scenes mirror real application screens (480x800 mobile form factor):
 *   settings : scrollable list with toggles, radios, section headers
 *   dashboard: metric cards, chip filters, progress bars, action buttons
 *   form     : sliders, checkboxes, buttons with varied label strings
 *   dialog   : small confirm overlay (partial-screen update)
 *   table    : 80 right-aligned values, more than the text cache holds
 *   mixed    : settings, dashboard, form and dialog in turn, one per frame
 *   live     : a dashboard where a scripted subset of widgets changes per frame
 *   vector   : many arcs and circles
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "bench-scenes.h"

#define TABLE_ROWS 80

/* Labels that do not change between frames are formatted once, so the timings
 * measure the library rather than snprintf().
 */
static char g_feature_labels[8][48], g_display_labels[8][48];
static char g_metric_titles[6][32], g_metric_details[6][64];
static char g_table_values[TABLE_ROWS][16];
static char g_live_labels[8][24];

void bench_scenes_init(void)
{
    for (int i = 0; i < 8; i++) {
        snprintf(g_feature_labels[i], sizeof(g_feature_labels[i]),
                 "Enable feature %d (recommended)", i + 1);
        snprintf(g_display_labels[i], sizeof(g_display_labels[i]),
                 "Display option %d", i + 1);
        snprintf(g_live_labels[i], sizeof(g_live_labels[i]), "Channel %d",
                 i + 1);
    }
    for (int i = 0; i < 6; i++) {
        float pct = 0.15f * (float) (i + 1);
        snprintf(g_metric_titles[i], sizeof(g_metric_titles[i]), "Metric %c",
                 'A' + i);
        snprintf(g_metric_details[i], sizeof(g_metric_details[i]),
                 "%.0f%% complete - %d of %d items", pct * 100,
                 (int) (pct * 120), 120);
    }
    for (int i = 0; i < TABLE_ROWS; i++)
        snprintf(g_table_values[i], sizeof(g_table_values[i]), "%d.%02d MB",
                 (i * 37) % 900 + 10, (i * 53) % 100);
}

/* Settings - heavy on text labels and toggles */
static void scene_settings(iui_context *ctx, unsigned frame)
{
    static bool toggles[16];
    static int radio_val = 1;
    (void) frame;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "settings", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);

    iui_text(ctx, IUI_ALIGN_LEFT, "General Settings");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 0; i < 8; i++)
        iui_checkbox(ctx, g_feature_labels[i], &toggles[i]);

    iui_text(ctx, IUI_ALIGN_LEFT, "Display");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 8; i < 16; i++)
        iui_checkbox(ctx, g_display_labels[i - 8], &toggles[i]);

    iui_text(ctx, IUI_ALIGN_LEFT, "Theme");
    iui_newline(ctx);
    iui_divider(ctx);
    static const char *themes[] = {"Light", "Dark", "System default",
                                   "High contrast"};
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

/* Dashboard - cards, chips, progress, mixed widgets */
static void scene_dashboard(iui_context *ctx, unsigned frame)
{
    static bool filters[6] = {true, false, true, false, true, false};
    (void) frame;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "dash", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);

    /* Filter chip bar */
    iui_chip(ctx, "All items", IUI_CHIP_FILTER, NULL, &filters[0]);
    iui_chip(ctx, "Active", IUI_CHIP_FILTER, NULL, &filters[1]);
    iui_chip(ctx, "Pending review", IUI_CHIP_FILTER, NULL, &filters[2]);
    iui_chip(ctx, "Archived", IUI_CHIP_FILTER, NULL, &filters[3]);
    iui_chip(ctx, "Starred", IUI_CHIP_FILTER, NULL, &filters[4]);
    iui_chip(ctx, "Flagged", IUI_CHIP_FILTER, NULL, &filters[5]);

    /* Metric cards */
    for (int i = 0; i < 6; i++) {
        float cx = (float) (i % 2) * (BENCH_SCREEN_W / 2);
        float cy = 80.f + (float) (i / 2) * 150.f;
        iui_card_begin(ctx, cx, cy, BENCH_SCREEN_W / 2 - 8, 140,
                       IUI_CARD_ELEVATED);

        iui_text(ctx, IUI_ALIGN_LEFT, g_metric_titles[i]);
        iui_newline(ctx);
        iui_progress_linear(ctx, 0.15f * (float) (i + 1), 1.f, false);
        iui_text(ctx, IUI_ALIGN_LEFT, "%s", g_metric_details[i]);
        iui_newline(ctx);
    }

    /* Action row */
    iui_button(ctx, &(iui_button_options) {.label = "Export Report",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Refresh Data",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Share Dashboard",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Print Summary",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Form - sliders, checkboxes, buttons with varied labels */
static void scene_form(iui_context *ctx, unsigned frame)
{
    static float sliders[8] = {0.3f, 0.5f, 0.7f, 0.1f, 0.9f, 0.4f, 0.6f, 0.2f};
    static bool checks[8];
    (void) frame;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "form", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);

    iui_text(ctx, IUI_ALIGN_LEFT, "Image Processing Configuration");
    iui_newline(ctx);
    iui_divider(ctx);

    static const char *slider_labels[] = {
        "Brightness",    "Contrast",    "Saturation", "Sharpness",
        "Exposure bias", "Gamma curve", "Highlights", "Shadows",
    };
    for (int i = 0; i < 8; i++)
        sliders[i] =
            iui_slider(ctx, sliders[i], 0.f, 1.f, 0.01f,
                       &(iui_slider_options) {.start_text = slider_labels[i]});

    iui_text(ctx, IUI_ALIGN_LEFT, "Processing Options");
    iui_newline(ctx);
    iui_divider(ctx);

    static const char *check_labels[] = {
        "Auto white balance",       "Noise reduction (luminance)",
        "HDR tone mapping",         "Lens distortion correction",
        "Chromatic aberration fix", "Vignette removal",
        "Perspective correction",   "Auto-crop to content",
    };
    for (int i = 0; i < 8; i++)
        iui_checkbox(ctx, check_labels[i], &checks[i]);

    iui_text(ctx, IUI_ALIGN_LEFT, "Output");
    iui_newline(ctx);
    iui_divider(ctx);
    iui_text(ctx, IUI_ALIGN_LEFT,
             "Processed images will be saved to the output directory.");
    iui_newline(ctx);

    iui_button(ctx, &(iui_button_options) {.label = "Apply Changes",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Reset to Defaults",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Preview Result",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Cancel",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Dialog - small overlay window (partial-screen update). This is the primary
 * use-case for ink-bounds: only the dialog region (roughly 60% x 30% of
 * screen) needs to be blitted to the display.
 */
static void scene_dialog(iui_context *ctx, unsigned frame)
{
    (void) frame;
    iui_begin_frame(ctx, 0.016f);

    /* Dialog overlay: centered, 280x240 on 480x800 screen */
    float dw = 280, dh = 240;
    float dx = (BENCH_SCREEN_W - dw) * 0.5f;
    float dy = (BENCH_SCREEN_H - dh) * 0.5f;
    iui_begin_window(ctx, "dialog", dx, dy, dw, dh, 0);

    iui_text(ctx, IUI_ALIGN_LEFT, "Confirm Action");
    iui_newline(ctx);
    iui_divider(ctx);
    iui_text(ctx, IUI_ALIGN_LEFT, "Are you sure you want to proceed?");
    iui_newline(ctx);
    iui_text(ctx, IUI_ALIGN_LEFT, "This action cannot be undone.");
    iui_newline(ctx);

    iui_button(ctx, &(iui_button_options) {.label = "Confirm",
                                           .alignment = IUI_ALIGN_CENTER});
    iui_button(ctx, &(iui_button_options) {.label = "Cancel",
                                           .alignment = IUI_ALIGN_CENTER});

    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Table - a file list whose right-aligned size column has more distinct
 * strings than the text cache holds, as a long list or table screen does.
 */
static void scene_table(iui_context *ctx, unsigned frame)
{
    (void) frame;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "table", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);
    for (int i = 0; i < TABLE_ROWS; i++) {
        iui_text(ctx, IUI_ALIGN_RIGHT, g_table_values[i]);
        iui_newline(ctx);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Mixed - the four scenes in turn, one per frame, as an application that
 * switches screens does. Their labels together outnumber what a single scene
 * keeps in the text cache.
 */
static void scene_mixed(iui_context *ctx, unsigned frame)
{
    static const bench_scene_fn scenes[] = {scene_settings, scene_dashboard,
                                            scene_form, scene_dialog};
    scenes[frame % 4](ctx, frame);
}

/* Live - a dashboard of eight progress bars, four sliders and four switches.
 * Which of them change from frame to frame depends on the mode; a changing
 * widget moves on every frame, so the changed area is the same each time.
 */
static bench_live_mode_t g_live_mode = BENCH_LIVE_SUBSET;

void bench_live_set_mode(bench_live_mode_t mode)
{
    g_live_mode = mode;
}

/* Value in [0.02, 0.98] that steps by a different amount per widget. Steps of
 * 1/50 move a 400px bar by about eight pixels, so each is visible.
 */
static float live_value(int widget, unsigned frame, bool changing)
{
    unsigned step = changing ? frame * (unsigned) (widget % 5 + 1) : 0;
    return 0.02f +
           0.96f * (float) ((step + (unsigned) widget * 7u) % 50u) / 49.f;
}

static void scene_live(iui_context *ctx, unsigned frame)
{
    static bool switches[4];
    int progress_changing, sliders_changing;
    bool flip = false;

    switch (g_live_mode) {
    case BENCH_LIVE_IDLE:
        progress_changing = 0;
        sliders_changing = 0;
        break;
    case BENCH_LIVE_ONE:
        progress_changing = 1;
        sliders_changing = 0;
        break;
    case BENCH_LIVE_SUBSET:
        progress_changing = 2;
        sliders_changing = 1;
        break;
    default:
        progress_changing = 8;
        sliders_changing = 4;
        flip = true;
        break;
    }
    /* Start every run from the same switch state */
    for (int i = 0; i < 4; i++)
        switches[i] = flip && ((frame + (unsigned) i) & 1u) != 0;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "live", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);

    iui_text(ctx, IUI_ALIGN_LEFT, "Live Telemetry");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 0; i < 8; i++) {
        iui_text(ctx, IUI_ALIGN_LEFT, g_live_labels[i]);
        iui_newline(ctx);
        iui_progress_linear(ctx, live_value(i, frame, i < progress_changing),
                            1.f, false);
    }

    iui_text(ctx, IUI_ALIGN_LEFT, "Controls");
    iui_newline(ctx);
    iui_divider(ctx);
    for (int i = 0; i < 4; i++)
        iui_slider(ctx, live_value(8 + i, frame, i < sliders_changing), 0.f,
                   1.f, 0.f,
                   &(iui_slider_options) {.start_text = g_live_labels[i]});
    static const char *switch_labels[] = {"Wi-Fi", "Bluetooth", "Location",
                                          "Sync"};
    for (int i = 0; i < 4; i++)
        iui_switch(ctx, switch_labels[i], &switches[i], NULL, NULL);

    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Vector - a 6x10 grid of gauges: an arc whose sweep grows with the frame, and
 * a filled circle with an outline. Stresses draw_arc and draw_circle.
 */
static void scene_vector(iui_context *ctx, unsigned frame)
{
    const float pi = 3.14159265f;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "vector", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);

    for (int row = 0; row < 10; row++) {
        for (int col = 0; col < 6; col++) {
            int n = row * 6 + col;
            float cx = 40.f + (float) col * 80.f;
            float cy = 40.f + (float) row * 80.f;
            float sweep =
                2.f * pi * (float) ((frame + (unsigned) n) % 40u) / 40.f + 0.2f;
            iui_draw_arc(ctx, cx, cy, 30.f, -pi * 0.5f, -pi * 0.5f + sweep, 4.f,
                         0xFF3366CC);
            iui_draw_circle(ctx, cx, cy, 14.f, 0xFFCCE0FF, 0xFF224488, 2.f);
        }
    }

    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static const bench_scene_t g_scenes[] = {
    {"settings", "Settings (16 toggles, 4 radios, labels)", scene_settings,
     false, 1},
    {"dashboard", "Dashboard (6 cards, 6 chips, 4 buttons)", scene_dashboard,
     false, 1},
    {"form", "Form (8 sliders, 8 checks, 4 buttons)", scene_form, false, 1},
    {"dialog", "Dialog (confirm overlay, partial screen)", scene_dialog, false,
     1},
    {"mixed", "Mixed (the four scenes in turn)", scene_mixed, false, 4},
    {"table", "Table (80 right-aligned values)", scene_table, false, 1},
    {"live", "Live (8 bars, 4 sliders, 4 switches; a subset changes)",
     scene_live, false, 1},
    {"vector", "Vector (60 arcs, 60 circles)", scene_vector, true, 1},
};

size_t bench_scene_count(void)
{
    return sizeof(g_scenes) / sizeof(g_scenes[0]);
}

const bench_scene_t *bench_scene_at(size_t index)
{
    return index < bench_scene_count() ? &g_scenes[index] : NULL;
}

const bench_scene_t *bench_scene_find(const char *name)
{
    for (size_t i = 0; i < bench_scene_count(); i++)
        if (!strcmp(g_scenes[i].name, name))
            return &g_scenes[i];
    return NULL;
}
