/*
 * examples/forthsalon.c - Forth Salon pixel shader demo
 *
 * A bytecode Forth interpreter compatible with the Forth Salon dialect
 * (forthsalon.appspot.com). Each pixel (x,y) is evaluated through a Forth
 * program that leaves R, G, B on the stack (each in 0..1). The compiler and the
 * interpreter live in forthsalon-compile.c and forthsalon-vm.c.
 */

#include "forthsalon.h"

#include <math.h>
#include <string.h>

static forthsalon_state_t fs_state;

/* Built-in examples from https://github.com/boomlinde/sf */

typedef struct {
    const char *name;
    const char *source;
} fs_example_t;

static const fs_example_t fs_examples[] = {
    {
        "Twister",
        ": t t pi * 2 / ;\n"
        ": l * + sin ;\n"
        ": r t 1 y t + 4 l + 1.57 ;\n"
        ": x x 4 * 2 - t y 3 l + ;\n"
        ": v 2dup x >= swap x < * -rot swap - l ;\n"
        ": a r 4 l ; : b r 1 l ;\n"
        ": c r 2 l ; : d r 3 l ;\n"
        "0 d a v a b v b c v c d v 0.1 0.2",
    },
    {
        "Rainbow",
        ": ' .5 - 2 * ;\n"
        ": d x ' dup * y ' dup * + sqrt ;\n"
        ": p 2 * pi * cos .5 * .5 + ;\n"
        ": col dup dup p swap 1 3 / + p rot 2 3 / + p ;\n"
        "y ' x ' atan2 pi 2 * / t + d t 2 pi * * sin * + col",
    },
    {
        "Checker",
        ": n .5 - 2 * ;\n"
        ": z y n 2 * / 1 mod ;\n"
        ": m 2 * 2 mod floor ;\n"
        ": c t + m swap m + 2 mod 0 = ;\n"
        "x n z 2 z c y n abs *",
    },
    {
        "Metadonut",
        ": xp t pi * 4 / sin .3 * ;\n"
        ": yp t pi * cos .3 * ;\n"
        ": d dup * swap dup * + sqrt ;\n"
        ": p y .5 - + swap x .5 - + d 1 swap - 5 pow ;\n"
        ": col dup dup .2 > swap .4 < and swap .2 - 5 * * ;\n"
        "xp yp p xp negate yp negate p + col\n"
        "dup 4 pow dup rot swap .1 +",
    },
};

#define FS_EXAMPLE_COUNT (int) (sizeof(fs_examples) / sizeof(fs_examples[0]))

/* Pixel rendering */

static uint8_t fs_clamp_byte(double v)
{
    if (!(v >= 0.0))
        return 0;
    if (v >= 1.0)
        return 255;
    return (uint8_t) (v * 255.0 + 0.5);
}

/* Evaluate the program at a single (x,y,t) point and extract RGB.
 * Returns accumulated (r,g,b) in the out[] array (values in 0..1).
 */
static void fs_eval_pixel(const fs_program_t *prog,
                          double px,
                          double py,
                          double t,
                          double dt,
                          double out[3])
{
    double d_stack[FS_D_STACK_SIZE];
    int d_top = 0;
    fs_vars_t vars = {.x = px, .y = py, .t = t, .dt = dt};

    fs_run(prog, &vars, d_stack, &d_top);

    if (d_top >= 3) {
        out[0] = d_stack[d_top - 3];
        out[1] = d_stack[d_top - 2];
        out[2] = d_stack[d_top - 1];
    } else if (d_top >= 1) {
        out[0] = out[1] = out[2] = d_stack[d_top - 1];
    } else {
        out[0] = out[1] = out[2] = 0.0;
    }
}

static void fs_render_frame(const fs_program_t *prog,
                            uint32_t canvas[][FS_CANVAS_W],
                            double t,
                            double dt)
{
    int w = prog->canvas_w;
    int h = prog->canvas_h;
    if (w > FS_CANVAS_W)
        w = FS_CANVAS_W;
    if (h > FS_CANVAS_H)
        h = FS_CANVAS_H;

    double inv_w = 1.0 / (double) w;
    double inv_h = 1.0 / (double) h;

    for (int py = 0; py < h; py++) {
        for (int px = 0; px < w; px++) {
            double rgb[3];
            double sx = ((double) px + 0.5) * inv_w;
            double sy = ((double) py + 0.5) * inv_h;
            fs_eval_pixel(prog, sx, sy, t, dt, rgb);

            uint8_t r = fs_clamp_byte(rgb[0]);
            uint8_t g = fs_clamp_byte(rgb[1]);
            uint8_t b = fs_clamp_byte(rgb[2]);

            canvas[py][px] =
                (0xFFu << 24) | ((uint32_t) r << 16) | ((uint32_t) g << 8) | b;
        }
    }
}

/* Canvas rendering via libIUI draw_box */

static void fs_render_canvas(iui_port_ctx *port,
                             const uint32_t canvas[][FS_CANVAS_W],
                             int w,
                             int h,
                             iui_rect_t area)
{
    iui_renderer_t cb = g_iui_port.get_renderer_callbacks(port);

    /* Preserve square aspect ratio, centered in the available area */
    float side = (area.width < area.height) ? area.width : area.height;
    float ox = area.x + (area.width - side) * 0.5f;
    float oy = area.y + (area.height - side) * 0.5f;
    iui_rect_t sq = {ox, oy, side, side};

    /* Black background */
    cb.draw_box(sq, 0, 0xFF000000, cb.user);

    float cw = side / (float) w;
    float ch = side / (float) h;

    /* Row-based RLE with pixel-boundary snapping. Every cell edge is rounded
     * once, and the two cells that meet at an edge both use that value, so
     * neighbours neither overlap nor leave a gap, and a skipped black cell
     * stays black.
     */
    for (int py = 0; py < h; py++) {
        float y0 = roundf(oy + (float) py * ch);
        float y1 = roundf(oy + (float) (py + 1) * ch);
        int px = 0;
        while (px < w) {
            uint32_t argb = canvas[py][px];
            int run = 1;
            while (px + run < w && canvas[py][px + run] == argb)
                run++;
            if ((argb & 0x00FFFFFF) != 0) {
                float x0 = roundf(ox + (float) px * cw);
                float x1 = roundf(ox + (float) (px + run) * cw);
                iui_rect_t r = {x0, y0, x1 - x0, y1 - y0};
                cb.draw_box(r, 0, argb, cb.user);
            }
            px += run;
        }
    }
}

static void fs_switch_example(forthsalon_state_t *fs, int idx)
{
    memset(&fs->program, 0, sizeof(fs->program));
    memset(fs->canvas, 0, sizeof(fs->canvas));
    fs->compiled = fs_compile(&fs->program, fs_examples[idx].source);
    fs->time = 0.0;
}

static void forthsalon_init(void)
{
    forthsalon_state_t *fs = &fs_state;
    memset(fs, 0, sizeof(*fs));
    fs->tab = 0;
    fs_switch_example(fs, 0);
}

static void forthsalon_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    iui_port_ctx *port = env->port;
    forthsalon_state_t *fs = &fs_state;
    float dt = env->dt;

    if (!demo_window_begin(env, &demo_forthsalon))
        return;
    /* Example selector tabs */
    static const char *labels[4];
    static bool labels_init = false;
    if (!labels_init) {
        for (int i = 0; i < FS_EXAMPLE_COUNT; i++)
            labels[i] = fs_examples[i].name;
        labels_init = true;
    }

    int new_tab = fs->tab;
    if (iui_tabs(ui, &new_tab, FS_EXAMPLE_COUNT, labels, NULL, IUI_TAB_PRIMARY)
            .changed) {
        fs_switch_example(fs, new_tab);
        fs->tab = new_tab;
    }

    /* Advance time and render the pixel shader */
    if (fs->compiled) {
        fs->time += (double) dt;
        fs_render_frame(&fs->program, fs->canvas, fs->time, (double) dt);
    }

    /* Canvas render area */
    float avail_h = iui_get_remaining_height(ui);
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = avail_h})) {
        iui_rect_t area = iui_layout_next(ui, NULL);

        int cw = fs->program.canvas_w;
        int ch = fs->program.canvas_h;
        if (cw > FS_CANVAS_W)
            cw = FS_CANVAS_W;
        if (ch > FS_CANVAS_H)
            ch = FS_CANVAS_H;

        fs_render_canvas(port, fs->canvas, cw, ch, area);
        iui_layout_end(ui);
    }

    demo_window_end(env);
}


const demo_t demo_forthsalon = {
    .id = "forthsalon",
    .title = "Forth Salon",
    .width = 420,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .init = forthsalon_init,
    .draw = forthsalon_draw,
};
