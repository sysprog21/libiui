/*
 * examples/clock.c - analog clock with smooth second hand
 */

#define _POSIX_C_SOURCE 200809L

#include <sys/time.h>

#include "demo.h"

#define CLOCK_BACKGROUND 0xff3b80ae
#define CLOCK_HOUR 0xffdedede
#define CLOCK_MINUTE 0xffffffff
#define CLOCK_SECOND 0xfff5a97f
#define CLOCK_TICK 0xffbababa
#define CLOCK_NUMBER 0xffdedede
#define CLOCK_BORDER 0xffbababa

static void clock_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    iui_port_ctx *port = env->port;
    demo_window_begin(env, &demo_clock);
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 200.f})) {
        iui_rect_t rect = iui_layout_next(ui, NULL);

        struct timeval tv;
        gettimeofday(&tv, NULL);
        struct tm now_tm;
        localtime_r(&tv.tv_sec, &now_tm);

        float size = fminf(rect.width, rect.height), radius = size * 0.45f,
              cx = rect.x + rect.width * 0.5f, cy = rect.y + rect.height * 0.5f;

        /* Draw clock face using libiui primitives */
        iui_draw_circle(ui, cx, cy, radius + 4.f, CLOCK_BORDER, 0, 0);
        iui_draw_circle(ui, cx, cy, radius, CLOCK_BACKGROUND, 0, 0);

        /* Tick marks */
        for (int i = 0; i < 60; ++i) {
            float a =
                ((float) M_PI * 2.f * (float) i) / 60.f - (float) M_PI / 2.f;
            float inner = (i % 5 == 0) ? radius * 0.72f : radius * 0.82f,
                  outer = radius * 0.92f, x0 = cx + cosf(a) * inner,
                  y0 = cy + sinf(a) * inner, x1 = cx + cosf(a) * outer,
                  y1 = cy + sinf(a) * outer;
            iui_draw_line(ui, x0, y0, x1, y1, 1.f,
                          (i % 5 == 0) ? CLOCK_NUMBER : CLOCK_TICK);
        }

        float seconds = (float) now_tm.tm_sec + (float) tv.tv_usec / 1000000.f;
        float minutes = (float) now_tm.tm_min + seconds / 60.f;
        float hours = (float) (now_tm.tm_hour % 12) + minutes / 60.f;

        float second_angle = seconds * (float) M_PI / 30.f - (float) M_PI / 2.f;
        float minute_angle = minutes * (float) M_PI / 30.f - (float) M_PI / 2.f;
        float hour_angle = hours * (float) M_PI / 6.f - (float) M_PI / 2.f;

        /* Hour hand */
        float hx = cx + cosf(hour_angle) * radius * 0.55f;
        float hy = cy + sinf(hour_angle) * radius * 0.55f;
        iui_draw_line(ui, cx, cy, hx, hy, 6.f, CLOCK_HOUR);

        /* Minute hand */
        float mx = cx + cosf(minute_angle) * radius * 0.75f;
        float my = cy + sinf(minute_angle) * radius * 0.75f;
        iui_draw_line(ui, cx, cy, mx, my, 4.f, CLOCK_MINUTE);

        /* Second hand */
        float sx = cx + cosf(second_angle) * radius * 0.85f;
        float sy = cy + sinf(second_angle) * radius * 0.85f;
        iui_draw_line(ui, cx, cy, sx, sy, 2.f, CLOCK_SECOND);

        /* Center pivot */
        iui_draw_circle(ui, cx, cy, 6.f, CLOCK_BORDER, 0, 0);
        iui_draw_circle(ui, cx, cy, 4.f, CLOCK_SECOND, 0, 0);

        iui_layout_end(ui);
    }
    demo_window_end(env);
    (void) port;
}

const demo_t demo_clock = {
    .id = "clock",
    .title = "Analog Clock",
    .label = "Analog Clock",
    .width = 320,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = clock_draw,
};
