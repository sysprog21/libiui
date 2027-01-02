/*
 * examples/theme.c - Material 3 color token viewer
 */

#include "demo.h"

#define SWATCH_H 32 /* swatch height */
#define SWATCH_PAD 2

/* One labelled row of swatches in a grid of cols cells of cell_w, each filled
 * with the color at the same index. A grid the window is too narrow to hold
 * does not open, and none of its swatches are drawn.
 */
static void theme_swatches(iui_context *ui,
                           const char *label,
                           int cols,
                           float cell_w,
                           const uint32_t *colors)
{
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "%s", label);
    if (!iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                    .cols = cols,
                                                    .cell_w = cell_w,
                                                    .cell_h = SWATCH_H,
                                                    .pad = SWATCH_PAD}))
        return;
    iui_rect_t r = iui_get_layout_rect(ui);
    for (int i = 0; i < cols; i++) {
        iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, colors[i]);
        r = iui_layout_next(ui, NULL);
    }
    iui_layout_end(ui);
}

static void theme_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    demo_window_begin(env, &demo_theme);

    const iui_theme_t *t = iui_get_theme(ui);
    const float sw = 65.f;

    theme_swatches(
        ui, "Primary", 4, sw,
        (uint32_t[]) {t->primary, t->on_primary, t->primary_container,
                      t->on_primary_container});
    theme_swatches(
        ui, "Secondary", 4, sw,
        (uint32_t[]) {t->secondary, t->on_secondary, t->secondary_container,
                      t->on_secondary_container});
    theme_swatches(
        ui, "Tertiary", 4, sw,
        (uint32_t[]) {t->tertiary, t->on_tertiary, t->tertiary_container,
                      t->on_tertiary_container});
    theme_swatches(
        ui, "Surface Elevation", 5, 52.f,
        (uint32_t[]) {t->surface_container_lowest, t->surface_container_low,
                      t->surface_container, t->surface_container_high,
                      t->surface_container_highest});
    theme_swatches(ui, "Surface", 4, sw,
                   (uint32_t[]) {t->surface, t->on_surface, t->surface_variant,
                                 t->on_surface_variant});
    theme_swatches(ui, "Error", 4, sw,
                   (uint32_t[]) {t->error, t->on_error, t->error_container,
                                 t->on_error_container});
    theme_swatches(ui, "Outline", 2, sw * 2.f,
                   (uint32_t[]) {t->outline, t->outline_variant});
    theme_swatches(ui, "Inverse & Utility", 5, 52.f,
                   (uint32_t[]) {t->inverse_surface, t->inverse_on_surface,
                                 t->inverse_primary, t->shadow, t->scrim});

    demo_window_end(env);
}

const demo_t demo_theme = {
    .id = "theme",
    .title = "Color Scheme",
    .label = "Colors",
    .width = 300,
    .window_flags = IUI_WINDOW_RESIZABLE | IUI_WINDOW_AUTO_WIDTH,
    .draw = theme_draw,
};
