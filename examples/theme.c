/*
 * examples/theme.c - Material 3 color token viewer
 */

#include "demo.h"

static void theme_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    iui_port_ctx *port = env->port;
    demo_window_begin(env, &demo_theme);

    const iui_theme_t *theme = iui_get_theme(ui);
    const int sw = 65, sh = 32;

    /* Primary group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Primary");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 4,
                                               .cell_w = sw,
                                               .cell_h = sh,
                                               .pad = 2});
    iui_rect_t r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->primary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_primary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->primary_container);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_primary_container);
    iui_layout_end(ui);

    /* Secondary group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Secondary");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 4,
                                               .cell_w = sw,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->secondary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_secondary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->secondary_container);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_secondary_container);
    iui_layout_end(ui);

    /* Tertiary group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Tertiary");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 4,
                                               .cell_w = sw,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->tertiary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_tertiary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->tertiary_container);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_tertiary_container);
    iui_layout_end(ui);

    /* Surface elevation */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "Surface Elevation");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 5,
                                               .cell_w = 52,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_lowest);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_low);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_high);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_highest);
    iui_layout_end(ui);

    /* Surface */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Surface");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 4,
                                               .cell_w = sw,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->surface);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_surface);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->surface_variant);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_surface_variant);
    iui_layout_end(ui);

    /* Error group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Error");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 4,
                                               .cell_w = sw,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->error);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_error);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->error_container);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_error_container);
    iui_layout_end(ui);

    /* Outline */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Outline");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 2,
                                               .cell_w = sw * 2,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->outline);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->outline_variant);
    iui_layout_end(ui);

    /* Inverse & Utility */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "Inverse & Utility");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 5,
                                               .cell_w = 52,
                                               .cell_h = sh,
                                               .pad = 2});
    r = iui_get_layout_rect(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->inverse_surface);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->inverse_on_surface);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->inverse_primary);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->shadow);
    r = iui_layout_next(ui, NULL);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->scrim);
    iui_layout_end(ui);

    demo_window_end(env);
    (void) port;
}

const demo_t demo_theme = {
    .id = "theme",
    .title = "Color Scheme",
    .label = "Colors",
    .width = 300,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = theme_draw,
};
