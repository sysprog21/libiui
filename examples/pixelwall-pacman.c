/*
 * examples/pixelwall-pacman.c - Pacman design of the PixelWall demo
 */

#include "pixelwall.h"

#include <stdlib.h>
#include <string.h>

/* Design 5: Pacman March */

#define PM_SPRITE_W 7
#define PM_SPRITE_H 7
#define PM_NUM_FRAMES 2
#define PM_NUM_GHOSTS 2
#define PM_SPACING 9
#define PM_SPEED 4
#define PM_ANIM_SPEED 1

static const uint8_t pm_pacman_left[PM_NUM_FRAMES][PM_SPRITE_H] = {
    {0x1C, 0x3E, 0x1F, 0x07, 0x1F, 0x3E, 0x1C},
    {0x1C, 0x3E, 0x3F, 0x7F, 0x3F, 0x3E, 0x1C},
};
static const uint8_t pm_pacman_right[PM_NUM_FRAMES][PM_SPRITE_H] = {
    {0x1C, 0x3E, 0x7C, 0x70, 0x7C, 0x3E, 0x1C},
    {0x1C, 0x3E, 0x7E, 0x7F, 0x7E, 0x3E, 0x1C},
};
static const uint8_t pm_ghost_normal[PM_NUM_FRAMES][PM_SPRITE_H] = {
    {0x1C, 0x3E, 0x6B, 0x7F, 0x7F, 0x7F, 0x55},
    {0x1C, 0x3E, 0x6B, 0x7F, 0x7F, 0x7F, 0x2A},
};
static const uint8_t pm_ghost_scared[PM_NUM_FRAMES][PM_SPRITE_H] = {
    {0x1C, 0x3E, 0x55, 0x7F, 0x6B, 0x7F, 0x55},
    {0x1C, 0x3E, 0x55, 0x7F, 0x6B, 0x7F, 0x2A},
};

typedef struct {
    int x;
    int phase;
    int tick;
    int anim_tick;
    int frame;
    int cols;
} PacmanMarchData;

static const Color pm_pacman_color = {255, 235, 59, 255}; /* yellow */
static const Color pm_ghost_colors[PM_NUM_GHOSTS] = {
    {229, 57, 53, 255},  /* red */
    {156, 39, 176, 255}, /* purple */
};
static const Color pm_scared_color = {33, 150, 243, 255}; /* blue */

static void pm_start_phase(PacmanMarchData *pd, int phase)
{
    pd->phase = phase;
    int total = 2 * PM_SPACING + PM_SPRITE_W;
    pd->x = (phase == 0) ? pd->cols : -total;
}

static void pm_draw_sprite(pw_grid_t *g,
                           const uint8_t *sprite,
                           int sx,
                           int start_row,
                           Color color)
{
    for (int c = 0; c < PM_SPRITE_W; c++) {
        int gx = sx + c;
        if (gx < 0 || gx >= g->cols)
            continue;
        for (int r = 0; r < PM_SPRITE_H; r++) {
            int gy = start_row + r;
            if (gy < 0 || gy >= g->rows)
                continue;
            if ((sprite[r] >> (PM_SPRITE_W - 1 - c)) & 1)
                pw_grid_set_color(g, (pw_pos_t) {gx, gy}, color);
        }
    }
}

static void *pacman_march_create(pw_grid_t *g)
{
    PacmanMarchData *pd = calloc(1, sizeof(PacmanMarchData));
    if (!pd)
        return NULL;
    pd->cols = g->cols;
    pm_start_phase(pd, 0);
    g->moveInterval = 0.05f;
    return pd;
}

static void pacman_march_update(pw_grid_t *g, void *data)
{
    PacmanMarchData *pd = (PacmanMarchData *) data;

    pw_grid_fill_color(g, g->bg_color);

    int start_row = (g->rows - PM_SPRITE_H) / 2;
    int f = pd->frame;

    if (pd->phase == 0) {
        /* Ghosts lead, Pacman chases from behind (right side). */
        for (int i = 0; i < PM_NUM_GHOSTS; i++) {
            pm_draw_sprite(g, pm_ghost_normal[f], pd->x + i * PM_SPACING,
                           start_row, pm_ghost_colors[i]);
        }
        pm_draw_sprite(g, pm_pacman_left[f], pd->x + PM_NUM_GHOSTS * PM_SPACING,
                       start_row, pm_pacman_color);
    } else {
        for (int i = 0; i < PM_NUM_GHOSTS; i++) {
            pm_draw_sprite(g, pm_ghost_scared[f], pd->x + i * PM_SPACING,
                           start_row, pm_scared_color);
        }
        pm_draw_sprite(g, pm_pacman_right[f],
                       pd->x + PM_NUM_GHOSTS * PM_SPACING, start_row,
                       pm_pacman_color);
    }

    /* Scroll */
    pd->tick++;
    if (pd->tick >= PM_SPEED) {
        pd->tick = 0;
        if (pd->phase == 0) {
            int total = 2 * PM_SPACING + PM_SPRITE_W;
            pd->x--;
            if (pd->x + total < 0)
                pm_start_phase(pd, 1);
        } else {
            pd->x++;
            if (pd->x > pd->cols)
                pm_start_phase(pd, 0);
        }
    }

    /* Animate */
    pd->anim_tick++;
    if (pd->anim_tick >= PM_ANIM_SPEED) {
        pd->anim_tick = 0;
        pd->frame = (pd->frame + 1) % PM_NUM_FRAMES;
    }
}

static void pacman_march_destroy(void *data)
{
    free(data);
}

pw_design_t pw_design_pacman_march = {
    "Pacman", pacman_march_create, pacman_march_update, pacman_march_destroy};
