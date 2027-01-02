/*
 * examples/vector.c - progress rings, gauge and starburst on vector primitives
 */

#include "demo.h"

/* Animation clock in [0, 1), advanced by update() every frame */
static float vector_progress;

static void vector_update(float dt)
{
    vector_progress += dt * 0.2f;
    if (vector_progress > 1.f)
        vector_progress -= 1.f;
}

static void vector_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    float progress_value = vector_progress;
    demo_window_begin(env, &demo_vector);

    const uint32_t COLOR_RED = 0xFFE53935;
    const uint32_t COLOR_ORANGE = 0xFFFB8C00;
    const uint32_t COLOR_YELLOW = 0xFFFFEB3B;
    const uint32_t COLOR_GREEN = 0xFF43A047;
    const uint32_t COLOR_CYAN = 0xFF00BCD4;
    const uint32_t COLOR_BLUE = 0xFF1E88E5;
    const uint32_t COLOR_PURPLE = 0xFF8E24AA;
    const uint32_t COLOR_PINK = 0xFFE91E63;
    const uint32_t COLOR_GRAY = 0xFF455A64;
    const uint32_t COLOR_WHITE = 0xFFFFFFFF;

    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 220.f})) {
        iui_rect_t area = iui_layout_next(ui, NULL);

        /* Multi-ring progress indicator */
        float cx1 = area.x + 55.f;
        float cy1 = area.y + 55.f;

        iui_draw_arc(ui, cx1, cy1, 45.f, 0, (float) M_PI * 2.f, 5.f,
                     COLOR_GRAY);
        iui_draw_arc(ui, cx1, cy1, 45.f, -(float) M_PI / 2.f,
                     -(float) M_PI / 2.f + progress_value * (float) M_PI * 2.f,
                     5.f, COLOR_CYAN);

        float mid_progress = fmodf(progress_value + 0.33f, 1.f);
        iui_draw_arc(ui, cx1, cy1, 35.f, 0, (float) M_PI * 2.f, 5.f,
                     COLOR_GRAY);
        iui_draw_arc(ui, cx1, cy1, 35.f, -(float) M_PI / 2.f,
                     -(float) M_PI / 2.f + mid_progress * (float) M_PI * 2.f,
                     5.f, COLOR_PINK);

        float inner_progress = fmodf(progress_value + 0.66f, 1.f);
        iui_draw_arc(ui, cx1, cy1, 25.f, 0, (float) M_PI * 2.f, 5.f,
                     COLOR_GRAY);
        iui_draw_arc(ui, cx1, cy1, 25.f, -(float) M_PI / 2.f,
                     -(float) M_PI / 2.f + inner_progress * (float) M_PI * 2.f,
                     5.f, COLOR_YELLOW);
        iui_draw_circle(ui, cx1, cy1, 8.f, COLOR_WHITE, 0, 0);

        /* Speedometer gauge */
        float cx2 = area.x + 180.f;
        float cy2 = area.y + 70.f;
        float radius2 = 55.f;

        /* Bands from the needle's rest angle (PI) down to 0, each drawn with
         * its start below its end: an arc whose end is below its start runs the
         * long way round through 0
         */
        iui_draw_arc(ui, cx2, cy2, radius2, (float) M_PI * 0.7f, (float) M_PI,
                     10.f, COLOR_GREEN);
        iui_draw_arc(ui, cx2, cy2, radius2, (float) M_PI * 0.4f,
                     (float) M_PI * 0.7f, 10.f, COLOR_YELLOW);
        iui_draw_arc(ui, cx2, cy2, radius2, (float) M_PI * 0.15f,
                     (float) M_PI * 0.4f, 10.f, COLOR_ORANGE);
        iui_draw_arc(ui, cx2, cy2, radius2, 0, (float) M_PI * 0.15f, 10.f,
                     COLOR_RED);

        float needle_angle = (float) M_PI - progress_value * (float) M_PI;
        float needle_x = cx2 + cosf(needle_angle) * (radius2 - 18.f);
        float needle_y = cy2 + sinf(needle_angle) * (radius2 - 18.f);
        iui_draw_line(ui, cx2, cy2, needle_x, needle_y, 3.f, COLOR_WHITE);
        iui_draw_circle(ui, cx2, cy2, 8.f, COLOR_BLUE, COLOR_WHITE, 2.f);

        for (int i = 0; i <= 10; i++) {
            float tick_angle = (float) M_PI - (float) i * (float) M_PI / 10.f;
            float tick_inner = radius2 - 25.f;
            float tick_outer = radius2 - 15.f;
            float tx0 = cx2 + cosf(tick_angle) * tick_inner;
            float ty0 = cy2 + sinf(tick_angle) * tick_inner;
            float tx1 = cx2 + cosf(tick_angle) * tick_outer;
            float ty1 = cy2 + sinf(tick_angle) * tick_outer;
            iui_draw_line(ui, tx0, ty0, tx1, ty1, 2.f, COLOR_WHITE);
        }

        /* Concentric circles with rotating dots */
        float cx3 = area.x + 310.f;
        float cy3 = area.y + 55.f;
        const uint32_t ring_colors[] = {COLOR_PURPLE, COLOR_BLUE, COLOR_CYAN};

        for (int ring = 0; ring < 3; ring++) {
            float r = 20.f + ring * 15.f;
            iui_draw_circle(ui, cx3, cy3, r, 0, ring_colors[ring], 2.f);
            float dot_angle =
                progress_value * (float) M_PI * 2.f * (ring % 2 ? -1.f : 1.f) +
                ring * (float) M_PI / 3.f;
            float dot_x = cx3 + cosf(dot_angle) * r;
            float dot_y = cy3 + sinf(dot_angle) * r;
            iui_draw_circle(ui, dot_x, dot_y, 5.f, ring_colors[ring], 0, 0);
        }

        /* Multi-line chart */
        float chart_x = area.x + 10.f;
        float chart_y = area.y + 125.f;
        float chart_w = 100.f;
        float chart_h = 70.f;

        for (int i = 0; i <= 4; i++) {
            float gy = chart_y + (float) i * chart_h / 4.f;
            iui_draw_line(ui, chart_x, gy, chart_x + chart_w, gy, 1.f,
                          COLOR_GRAY);
        }
        iui_draw_line(ui, chart_x, chart_y, chart_x, chart_y + chart_h, 2.f,
                      COLOR_WHITE);
        iui_draw_line(ui, chart_x, chart_y + chart_h, chart_x + chart_w,
                      chart_y + chart_h, 2.f, COLOR_WHITE);

        float prev_x = chart_x;
        float prev_y = chart_y + chart_h / 2.f;
        for (int i = 1; i <= 10; i++) {
            float t = (float) i / 10.f;
            float x = chart_x + t * chart_w;
            float y = chart_y + chart_h / 2.f -
                      sinf((t + progress_value) * (float) M_PI * 2.f) *
                          chart_h * 0.35f;
            iui_draw_line(ui, prev_x, prev_y, x, y, 2.f, COLOR_CYAN);
            prev_x = x;
            prev_y = y;
        }

        prev_x = chart_x;
        prev_y = chart_y + chart_h / 2.f;
        for (int i = 1; i <= 10; i++) {
            float t = (float) i / 10.f;
            float x = chart_x + t * chart_w;
            float y = chart_y + chart_h / 2.f -
                      cosf((t + progress_value) * (float) M_PI * 2.f) *
                          chart_h * 0.35f;
            iui_draw_line(ui, prev_x, prev_y, x, y, 2.f, COLOR_PINK);
            prev_x = x;
            prev_y = y;
        }

        /* Starburst */
        float cx5 = area.x + 180.f;
        float cy5 = area.y + 160.f;
        const uint32_t star_colors[] = {
            COLOR_RED,  COLOR_ORANGE, COLOR_YELLOW, COLOR_GREEN,
            COLOR_CYAN, COLOR_BLUE,   COLOR_PURPLE, COLOR_PINK};
        for (int i = 0; i < 16; i++) {
            float angle =
                (float) i * (float) M_PI / 8.f + progress_value * (float) M_PI;
            float len = 25.f + 15.f * sinf(progress_value * (float) M_PI * 4.f +
                                           (float) i * 0.5f);
            float ex = cx5 + cosf(angle) * len;
            float ey = cy5 + sinf(angle) * len;
            iui_draw_line(ui, cx5, cy5, ex, ey, 2.f, star_colors[i % 8]);
        }
        iui_draw_circle(ui, cx5, cy5, 8.f, COLOR_WHITE, 0, 0);

        /* Bezier curve with dots */
        float bx = area.x + 250.f, by = area.y + 125.f;
        float bw = 100.f, bh = 70.f;

        prev_x = bx;
        prev_y = by + bh;
        const uint32_t colors[] = {COLOR_PURPLE, COLOR_BLUE, COLOR_CYAN,
                                   COLOR_GREEN};
        for (int i = 1; i <= 12; i++) {
            float t = (float) i / 12.f;
            float x = bx + t * bw;
            float ctrl_y =
                by - 20.f + sinf(progress_value * (float) M_PI * 2.f) * 30.f;
            float y = (1.f - t) * (1.f - t) * (by + bh) +
                      2.f * (1.f - t) * t * ctrl_y + t * t * (by + bh * 0.3f);
            iui_draw_line(ui, prev_x, prev_y, x, y, 3.f, colors[i % 4]);
            iui_draw_circle(ui, x, y, 4.f, colors[i % 4], 0, 0);
            prev_x = x;
            prev_y = y;
        }

        iui_layout_end(ui);
    }
    demo_window_end(env);
}

const demo_t demo_vector = {
    .id = "vector",
    .title = "Vector Primitives",
    .label = "Vector",
    .width = 390,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .update = vector_update,
    .draw = vector_draw,
};
