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
 *   tiles    : a tiled background, whole boxes that touch edge to edge
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "bench-scenes.h"
#include "mcu-m4/fixture/settings.h"

#define TABLE_ROWS 80

/* Labels that do not change between frames are formatted once, so the timings
 * measure the library rather than snprintf().
 */
static char g_metric_titles[6][32], g_metric_details[6][64];
static char g_table_values[TABLE_ROWS][16];
static char g_live_labels[8][24];

void bench_scenes_init(void)
{
    for (int i = 0; i < 8; i++) {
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

/* Settings - heavy on text labels and toggles (mcu-m4/fixture/settings.h) */
static void scene_settings(iui_context *ctx, unsigned frame)
{
    (void) frame;
    fixture_settings_frame(ctx, BENCH_SCREEN_W, BENCH_SCREEN_H);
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
    static iui_checkbox_state_t checks[8];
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
        iui_slider(ctx, &sliders[i], 0.f, 1.f, 0.01f,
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
 * use-case for ink-bounds: only the dialog region (roughly 60% x 30% of screen)
 * needs to be blitted to the display.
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

/* Table - a file list whose right-aligned size column has more distinct strings
 * than the text cache holds, as a long list or table screen does.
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
    for (int i = 0; i < 4; i++) {
        float live = live_value(8 + i, frame, i < sliders_changing);
        iui_slider(ctx, &live, 0.f, 1.f, 0.f,
                   &(iui_slider_options) {.start_text = g_live_labels[i]});
    }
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

/* Tiles - a 480x800 background of 16 rows of 8 tiles (60 x 50 pixels), each row
 * one color and the next rows other colors, so the boxes of a row touch edge to
 * edge in one color: the command buffer's merge pass folds each row into one
 * box. The colors shift with the frame.
 */
static void scene_tiles(iui_context *ctx, unsigned frame)
{
    static const uint32_t colors[] = {0xFF3366CC, 0xFFCC6633, 0xFF33AA66};
    const float tile_w = BENCH_SCREEN_W / 8.f, tile_h = BENCH_SCREEN_H / 16.f;

    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "tiles", 0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H, 0);

    for (int row = 0; row < 16; row++) {
        uint32_t color = colors[(frame + (unsigned) row) % 3u];
        for (int col = 0; col < 8; col++)
            iui_draw_elevated_box(
                ctx,
                (iui_rect_t) {(float) col * tile_w, (float) row * tile_h,
                              tile_w, tile_h},
                0.f, IUI_ELEVATION_0, color);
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
    {"tiles", "Tiles (16 rows of 8 touching boxes)", scene_tiles, false, 1},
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

/* Preflight: each scene runs untimed on a private context, and what it did is
 * compared with what its table row says
 */
static void check_draw_box(iui_rect_t r, float radius, uint32_t c, void *u)
{
    (void) r, (void) radius, (void) c, (void) u;
}

static void check_draw_text(float x,
                            float y,
                            const char *t,
                            uint32_t c,
                            void *u)
{
    (void) x, (void) y, (void) t, (void) c, (void) u;
}

static void check_clip(uint16_t a, uint16_t b, uint16_t c, uint16_t d, void *u)
{
    (void) a, (void) b, (void) c, (void) d, (void) u;
}

static float check_text_width(const char *t, void *u)
{
    (void) u;
    return 8.f * (float) strlen(t);
}

/* Frames a scene runs: enough for the longest cycle (the flush-only shrinking
 * list of bench-raster.c repeats every 16 frames)
 */
#define PREFLIGHT_FRAMES 32

/* A context for the preflight; the benchmarks share one context across scenes
 * too, so the scenes of a real run are checked on one
 */
static iui_context *preflight_context(void)
{
    static union {
        unsigned char buf[65536];
        void *align;
    } mem;
    iui_config_t cfg = {.buffer = mem.buf,
                        .buffer_size = sizeof(mem.buf),
                        .font_height = 14.f,
                        .renderer = {.draw_box = check_draw_box,
                                     .draw_text = check_draw_text,
                                     .set_clip_rect = check_clip,
                                     .text_width = check_text_width}};
    iui_context *ctx = iui_init(&cfg);
    if (!ctx)
        fprintf(stderr,
                "bench preflight: iui_init failed (buffer %zu B, "
                "library needs %zu B)\n",
                sizeof(mem.buf), iui_min_memory_size());
    return ctx;
}

/* Run @sc on @ctx and check that no frame reports an error (a full window table
 * among them) and, with @count, that the windows it adds to the table are its
 * windows field (a context that already ran other scenes holds their windows).
 * A failure is described on @out (NULL: silent).
 *
 * Returns true when the scene is as declared.
 */
static bool preflight_scene(iui_context *ctx,
                            const bench_scene_t *sc,
                            bool count,
                            FILE *out)
{
    iui_memory_stats_t before, after;
    if (!ctx || !iui_get_memory_stats(ctx, &before, false))
        return false;
    for (unsigned frame = 0; frame < PREFLIGHT_FRAMES; frame++) {
        sc->fn(ctx, frame);
        iui_status status = iui_get_status(ctx);
        if (status != IUI_OK) {
            if (out)
                fprintf(out,
                        "bench scene %s, frame %u: status %d, detail %d "
                        "(IUI_MAX_WINDOWS is %d)\n",
                        sc->name, frame, (int) status,
                        (int) iui_get_status_detail(ctx), IUI_MAX_WINDOWS);
            return false;
        }
    }
    if (!iui_get_memory_stats(ctx, &after, false))
        return false;
    uint32_t opened = after.windows_used.peak - before.windows_used.peak;
    if (count && opened != sc->windows) {
        if (out)
            fprintf(out, "bench scene %s opens %u windows, its row says %u\n",
                    sc->name, (unsigned) opened, sc->windows);
        return false;
    }
    return true;
}

/* Two scenes that must fail the preflight: one whose row undercounts its
 * windows, one that needs more windows than the library holds. A preflight that
 * accepted either would let a benchmark run on wrong data.
 */
static void scene_selftest_one_window(iui_context *ctx, unsigned frame)
{
    (void) frame;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "only", 0, 0, 100, 100, 0);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void scene_selftest_too_many(iui_context *ctx, unsigned frame)
{
    static char names[IUI_MAX_WINDOWS + 1][8];
    (void) frame;
    iui_begin_frame(ctx, 0.016f);
    for (int i = 0; i <= IUI_MAX_WINDOWS; i++) {
        snprintf(names[i], sizeof(names[i]), "w%d", i);
        iui_begin_window(ctx, names[i], 0, 0, 10, 10, 0);
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
}

bool bench_scenes_check(void)
{
    const bench_scene_t wrong_count = {"selftest", "",
                                       scene_selftest_one_window, false, 2};
    const bench_scene_t over_capacity = {
        "selftest", "", scene_selftest_too_many, false, IUI_MAX_WINDOWS + 1};
    const bench_scene_t right = {"selftest", "", scene_selftest_one_window,
                                 false, 1};
    if (preflight_scene(preflight_context(), &wrong_count, true, NULL) ||
        preflight_scene(preflight_context(), &over_capacity, true, NULL) ||
        !preflight_scene(preflight_context(), &right, true, NULL)) {
        fprintf(stderr, "bench scene preflight self-test failed\n");
        return false;
    }

    /* Each scene on its own context gives its own window count; then all of
     * them on one, as the benchmarks run them, must still fit the table
     */
    bool ok = true;
    for (size_t i = 0; i < bench_scene_count(); i++)
        ok = preflight_scene(preflight_context(), &g_scenes[i], true, stderr) &&
             ok;
    iui_context *shared = preflight_context();
    for (size_t i = 0; i < bench_scene_count(); i++)
        ok = preflight_scene(shared, &g_scenes[i], false, stderr) && ok;
    return ok;
}

bool bench_scene_preflight(const bench_scene_t *sc)
{
    return preflight_scene(preflight_context(), sc, true, stderr);
}
