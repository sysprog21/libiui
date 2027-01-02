/*
 * examples/pixelwall.c - PixelWall pixel-grid animations
 *
 * Inspired by https://github.com/MusIF-MIAI/PixelWall
 * The designs live in pixelwall-<name>.c; this file holds the grid helpers and
 * the window.
 */

#include "pixelwall.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Convert RGBA Color to libIUI ARGB uint32_t */
#define COLOR_TO_IUI_ARGB(c)                               \
    (((uint32_t) (c).a << 24) | ((uint32_t) (c).r << 16) | \
     ((uint32_t) (c).g << 8) | (uint32_t) (c).b)

/* Well-known colors */
const Color PW_BLACK = {0, 0, 0, 255};
const Color PW_WHITE = {255, 255, 255, 255};
const Color PW_GREEN = {76, 175, 80, 255};    /* Material green 500 */
const Color PW_RED = {229, 57, 53, 255};      /* Material red 600  */
const Color PW_CYAN = {0, 188, 212, 255};     /* Material cyan 500 */
const Color PW_YELLOW = {255, 235, 59, 255};  /* Material yellow 500 */
const Color PW_MAGENTA = {156, 39, 176, 255}; /* Material purple 500 */

/* Grid helpers */

void pw_grid_fill_color(pw_grid_t *g, Color c)
{
    for (int r = 0; r < g->rows; r++)
        for (int col = 0; col < g->cols; col++)
            g->color[r][col] = c;
}

void pw_grid_fill_data(pw_grid_t *g, uintptr_t d)
{
    for (int r = 0; r < g->rows; r++)
        for (int col = 0; col < g->cols; col++)
            g->data[r][col] = d;
}


void pw_grid_set_color(pw_grid_t *g, pw_pos_t pos, Color c)
{
    if (pos.x < 0 || pos.x >= g->cols || pos.y < 0 || pos.y >= g->rows)
        return;
    g->color[pos.y][pos.x] = c;
}

uintptr_t pw_grid_get_data(const pw_grid_t *g, pw_pos_t pos)
{
    if (pos.x < 0 || pos.x >= g->cols || pos.y < 0 || pos.y >= g->rows)
        return 0;
    return g->data[pos.y][pos.x];
}

void pw_grid_set_data(pw_grid_t *g, pw_pos_t pos, uintptr_t d)
{
    if (pos.x < 0 || pos.x >= g->cols || pos.y < 0 || pos.y >= g->rows)
        return;
    g->data[pos.y][pos.x] = d;
}

/* Helper: random position inside grid */

pw_pos_t pw_random_pos(int rows, int cols)
{
    return (pw_pos_t) {rand() % cols, rand() % rows};
}

pw_pos_t pw_random_dir(void)
{
    static const pw_pos_t dirs[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    return dirs[rand() % 4];
}

/* Design table & pixelwall state */

static pw_design_t *pw_designs[] = {
    &pw_design_snake,    &pw_design_pong,         &pw_design_tetris,
    &pw_design_invaders, &pw_design_pacman_march,
};
#define PW_DESIGN_COUNT ((int) (sizeof(pw_designs) / sizeof(pw_designs[0])))

/* Rendering */

static void pw_render_grid(iui_context *ui,
                           iui_port_ctx *port,
                           const pw_grid_t *grid,
                           iui_rect_t area)
{
    (void) ui;
    iui_renderer_t cb = g_iui_port.get_renderer_callbacks(port);

    /* Background */
    cb.draw_box(area, 0, COLOR_TO_IUI_ARGB(grid->bg_color), cb.user);

    float cw = area.width / (float) grid->cols;
    float ch = area.height / (float) grid->rows;

    for (int row = 0; row < grid->rows; row++) {
        for (int col = 0; col < grid->cols; col++) {
            Color c = grid->color[row][col];
            /* Skip background-colored cells */
            if (c.r == grid->bg_color.r && c.g == grid->bg_color.g &&
                c.b == grid->bg_color.b)
                continue;
            iui_rect_t r = {area.x + col * cw, area.y + row * ch, cw - 1.f,
                            ch - 1.f};
            cb.draw_box(r, 0, COLOR_TO_IUI_ARGB(c), cb.user);
        }
    }
}

/* Public API */

static void pw_switch_design(pixelwall_state_t *pw, int idx)
{
    if (pw->design && pw->design_data)
        pw->design->Destroy(pw->design_data);
    pw->design = pw_designs[idx];
    pw_grid_fill_color(&pw->grid, pw->grid.bg_color);
    pw_grid_fill_data(&pw->grid, 0);
    pw->timer = 0.f;
    pw->design_data = pw->design->Create(&pw->grid);
}

static void pixelwall_init(pixelwall_state_t *pw)
{
    memset(pw, 0, sizeof(*pw));
    srand((unsigned) time(NULL)); /* seed once for all designs */
    pw->grid.rows = 16;
    pw->grid.cols = 22;
    pw->grid.bg_color = PW_BLACK;
    pw_grid_fill_color(&pw->grid, pw->grid.bg_color);
    pw_grid_fill_data(&pw->grid, 0);
    pw->design = NULL;
    pw->design_data = NULL;
    pw->timer = 0.f;
    pw->tab = 0;
    pw_switch_design(pw, 0);
}

static pixelwall_state_t pw_state;

static void pixelwall_shutdown_demo(void)
{
    if (pw_state.design && pw_state.design_data)
        pw_state.design->Destroy(pw_state.design_data);
    memset(&pw_state, 0, sizeof(pw_state));
}

static void pixelwall_init_demo(void)
{
    pixelwall_shutdown_demo(); /* a second init must not leak the first */
    pixelwall_init(&pw_state);
}

static void pixelwall_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    iui_port_ctx *port = env->port;
    pixelwall_state_t *pw = &pw_state;

    if (!demo_window_begin(env, &demo_pixelwall))
        return;

    static const char *labels[] = {
        "Snake", "Pong", "Tetris", "Invaders", "Pacman",
    };
    uint32_t tab_u = (uint32_t) pw->tab;
    iui_segmented(ui, labels, PW_DESIGN_COUNT, &tab_u);
    int new_tab = (int) tab_u;
    if (new_tab != pw->tab) {
        pw_switch_design(pw, new_tab);
        pw->tab = new_tab;
    }

    /* Tick animation */
    if (pw->design_data) {
        pw->timer += env->dt;
        if (pw->timer >= pw->grid.moveInterval) {
            pw->timer -= pw->grid.moveInterval;
            pw->design->UpdateFrame(&pw->grid, pw->design_data);
        }
    }

    /* Grid render area — fill all remaining vertical space after the tab bar */
    float avail_h = iui_get_remaining_height(ui);
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = avail_h})) {
        iui_rect_t area = iui_layout_next(ui, NULL);
        pw_render_grid(ui, port, &pw->grid, area);
        iui_layout_end(ui);
    }

    demo_window_end(env);
}


const demo_t demo_pixelwall = {
    .id = "pixelwall",
    .title = "PixelWall",
    .label = "Pixel wall",
    .width = 420,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .init = pixelwall_init_demo,
    .shutdown = pixelwall_shutdown_demo,
    .draw = pixelwall_draw,
};
