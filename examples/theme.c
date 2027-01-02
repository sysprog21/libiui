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
    iui_rect_t r = iui_grid_begin(ui, 4, sw, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->primary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_primary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->primary_container);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_primary_container);
    iui_grid_end(ui);

    /* Secondary group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Secondary");
    r = iui_grid_begin(ui, 4, sw, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->secondary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_secondary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->secondary_container);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_secondary_container);
    iui_grid_end(ui);

    /* Tertiary group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Tertiary");
    r = iui_grid_begin(ui, 4, sw, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->tertiary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_tertiary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->tertiary_container);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_tertiary_container);
    iui_grid_end(ui);

    /* Surface elevation */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "Surface Elevation");
    r = iui_grid_begin(ui, 5, 52, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_lowest);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_low);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_high);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->surface_container_highest);
    iui_grid_end(ui);

    /* Surface */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Surface");
    r = iui_grid_begin(ui, 4, sw, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->surface);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_surface);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->surface_variant);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_surface_variant);
    iui_grid_end(ui);

    /* Error group */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Error");
    r = iui_grid_begin(ui, 4, sw, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->error);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->on_error);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->error_container);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->on_error_container);
    iui_grid_end(ui);

    /* Outline */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Outline");
    r = iui_grid_begin(ui, 2, sw * 2, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->outline);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->outline_variant);
    iui_grid_end(ui);

    /* Inverse & Utility */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "Inverse & Utility");
    r = iui_grid_begin(ui, 5, 52, sh, 2);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->inverse_surface);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0,
                          theme->inverse_on_surface);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->inverse_primary);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->shadow);
    r = iui_grid_next(ui);
    iui_draw_elevated_box(ui, r, 4.f, IUI_ELEVATION_0, theme->scrim);
    iui_grid_end(ui);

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
