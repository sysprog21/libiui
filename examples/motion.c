/*
 * examples/motion.c - easing curve visualization
 */

#include "demo.h"

static void motion_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    float delta_time = env->dt;
    demo_window_begin(env, &demo_motion);

    const iui_theme_t *theme = iui_get_theme(ui);

    static float motion_timer = 0.f;
    static bool playing = true;
    static const float duration = 1.2f;

    if (playing) {
        motion_timer += delta_time;
        if (motion_timer >= duration)
            motion_timer = 0.f;
    }

    float t = motion_timer / duration;
    static uint32_t easing_sel = 1;

    static const char *easing_names[] = {"Linear", "Standard", "Decel",
                                         "Accel"};
    iui_segmented(ui, easing_names, 4, &easing_sel);
    float eased = iui_ease(t, (enum iui_easing) easing_sel);
    iui_newline(ui);

    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 50.f})) {
        iui_rect_t track_area = iui_layout_next(ui, NULL);

        float track_y = track_area.y + track_area.height * 0.5f;
        float track_left = track_area.x + 24.f;
        float track_right = track_area.x + track_area.width - 24.f;
        float track_w = track_right - track_left;

        iui_draw_line(ui, track_left, track_y, track_left + track_w, track_y,
                      4.f, theme->surface_container_highest);

        if (eased > 0.01f) {
            iui_draw_line(ui, track_left, track_y, track_left + track_w * eased,
                          track_y, 4.f, theme->primary);
        }

        float ball_x = track_left + eased * track_w;
        iui_draw_circle(ui, ball_x, track_y, 12.f, theme->primary, 0, 0);
        iui_draw_circle(ui, ball_x, track_y, 5.f, theme->on_primary, 0, 0);

        iui_draw_circle(ui, track_left, track_y, 4.f, theme->outline, 0, 0);
        iui_draw_circle(ui, track_right, track_y, 4.f, theme->outline, 0, 0);
        iui_layout_end(ui);
    }

    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 160.f})) {
        iui_rect_t graph_area = iui_layout_next(ui, NULL);

        float gx = graph_area.x + 20.f;
        float gy = graph_area.y + graph_area.height - 20.f;
        float gw = graph_area.width - 40.f;
        float gh = graph_area.height - 40.f;

        iui_draw_line(ui, gx + gw * 0.5f, gy, gx + gw * 0.5f, gy - gh, 1.f,
                      theme->surface_container_high);
        iui_draw_line(ui, gx, gy - gh * 0.5f, gx + gw, gy - gh * 0.5f, 1.f,
                      theme->surface_container_high);

        iui_draw_line(ui, gx, gy, gx + gw, gy, 1.f, theme->outline);
        iui_draw_line(ui, gx, gy, gx, gy - gh, 1.f, theme->outline);
        iui_draw_line(ui, gx, gy, gx + gw, gy - gh, 1.f,
                      theme->outline_variant);

        float px = gx, py = gy;
        for (int i = 1; i <= 40; i++) {
            float st = (float) i / 40.f;
            float se = iui_ease(st, (enum iui_easing) easing_sel);
            float nx = gx + st * gw;
            float ny = gy - se * gh;
            iui_draw_line(ui, px, py, nx, ny, 2.f, theme->primary);
            px = nx;
            py = ny;
        }

        float dot_x = gx + t * gw;
        float dot_y = gy - eased * gh;
        iui_draw_circle(ui, dot_x, dot_y, 6.f, theme->tertiary, 0, 0);
        iui_layout_end(ui);
    }

    if (iui_layout_begin(ui,
                         &(iui_layout_opts_t) {.child_count = 2, .gap = 8})) {
        iui_layout_next(ui, NULL);
        iui_text_styled(ui, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER, "t = %.2f",
                        t);
        iui_layout_next(ui, NULL);
        iui_text_styled(ui, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_CENTER, "y = %.2f",
                        eased);
        iui_layout_end(ui);
    }

    iui_newline(ui);

    if (iui_layout_begin(ui,
                         &(iui_layout_opts_t) {.child_count = 2, .gap = 8})) {
        iui_layout_next(ui, NULL);
        if (iui_button(
                ui, &(iui_button_options) {.label = playing ? "Pause" : "Play",
                                           .alignment = IUI_ALIGN_CENTER,
                                           .style = IUI_BUTTON_FILLED})) {
            playing = !playing;
        }
        iui_layout_next(ui, NULL);
        if (iui_button(ui,
                       &(iui_button_options) {.label = "Reset",
                                              .alignment = IUI_ALIGN_CENTER,
                                              .style = IUI_BUTTON_OUTLINED})) {
            motion_timer = 0.f;
        }
        iui_layout_end(ui);
    }

    demo_window_end(env);
}

const demo_t demo_motion = {
    .id = "motion",
    .title = "Motion",
    .width = 360,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = motion_draw,
};
