/*
 * examples/pixelwall-invaders.c - Invaders design of the PixelWall demo
 */

#include "pixelwall.h"

#include <stdlib.h>
#include <string.h>

/* Design 4: Space Invaders */

#define INV_ENEMY_ROWS 3
#define INV_ENEMY_COLS 5
#define INV_ENEMY_SPACING 3
#define INV_PLAYER_ROW 14
#define INV_PLAYER_HALF 1
#define INV_MOVE_TICKS 6

typedef struct {
    bool enemies[INV_ENEMY_ROWS][INV_ENEMY_COLS];
    int enemy_x, enemy_y;
    int enemy_dir;
    int player_x;
    int bullet_x, bullet_y;
    int ebullet_x, ebullet_y;
    int tick;
    int enemies_alive;
} InvadersData;

static void invaders_reset_wave(InvadersData *id)
{
    id->enemies_alive = INV_ENEMY_ROWS * INV_ENEMY_COLS;
    for (int r = 0; r < INV_ENEMY_ROWS; r++)
        for (int c = 0; c < INV_ENEMY_COLS; c++)
            id->enemies[r][c] = true;
    id->enemy_x = 2;
    id->enemy_y = 1;
    id->enemy_dir = 1;
    id->bullet_y = -1;
    id->ebullet_y = -1;
}

static int invaders_enemy_grid_col(int c)
{
    return c * INV_ENEMY_SPACING;
}

static int invaders_nearest_col(const InvadersData *id)
{
    int best = -1, best_dist = 100;
    for (int c = 0; c < INV_ENEMY_COLS; c++) {
        for (int r = INV_ENEMY_ROWS - 1; r >= 0; r--) {
            if (!id->enemies[r][c])
                continue;
            int ex = id->enemy_x + invaders_enemy_grid_col(c);
            int dist = abs(ex - id->player_x);
            if (dist < best_dist) {
                best_dist = dist;
                best = ex;
            }
            break;
        }
    }
    return best;
}

static void *invaders_create(pw_grid_t *g)
{
    (void) g;
    InvadersData *id = calloc(1, sizeof(InvadersData));
    if (!id)
        return NULL;
    id->player_x = 11;
    invaders_reset_wave(id);
    g->moveInterval = 0.05f;
    return id;
}

static void invaders_update(pw_grid_t *g, void *data)
{
    InvadersData *id = (InvadersData *) data;

    id->tick++;
    if (id->tick < INV_MOVE_TICKS)
        return;
    id->tick = 0;

    /* Move enemies */
    int leftmost = 100, rightmost = -1;
    for (int c = 0; c < INV_ENEMY_COLS; c++) {
        for (int r = 0; r < INV_ENEMY_ROWS; r++) {
            if (!id->enemies[r][c])
                continue;
            int ex = id->enemy_x + invaders_enemy_grid_col(c);
            if (ex < leftmost)
                leftmost = ex;
            if (ex > rightmost)
                rightmost = ex;
            break;
        }
    }
    if (rightmost >= 0) {
        int nl = leftmost + id->enemy_dir;
        int nr = rightmost + id->enemy_dir;
        if (nl < 0 || nr >= g->cols) {
            id->enemy_dir *= -1;
            id->enemy_y++;
        } else {
            id->enemy_x += id->enemy_dir;
        }
    }

    /* Enemies reach bottom -> reset */
    int bottom = -1;
    for (int r = INV_ENEMY_ROWS - 1; r >= 0; r--) {
        for (int c = 0; c < INV_ENEMY_COLS; c++) {
            if (id->enemies[r][c]) {
                int ey = id->enemy_y + r;
                if (ey > bottom)
                    bottom = ey;
            }
        }
    }
    if (bottom >= INV_PLAYER_ROW - 1)
        invaders_reset_wave(id);

    /* Move player bullet */
    if (id->bullet_y >= 0) {
        id->bullet_y--;
        if (id->bullet_y >= 0) {
            for (int r = 0; r < INV_ENEMY_ROWS; r++) {
                for (int c = 0; c < INV_ENEMY_COLS; c++) {
                    if (!id->enemies[r][c])
                        continue;
                    int ex = id->enemy_x + invaders_enemy_grid_col(c);
                    int ey = id->enemy_y + r;
                    if (id->bullet_x == ex && id->bullet_y == ey) {
                        id->enemies[r][c] = false;
                        id->enemies_alive--;
                        id->bullet_y = -1;
                        goto bullet_done;
                    }
                }
            }
        }
    }
bullet_done:;

    /* Move enemy bullet */
    if (id->ebullet_y >= 0) {
        id->ebullet_y++;
        if (id->ebullet_y >= g->rows) {
            id->ebullet_y = -1;
        } else if (id->ebullet_y == INV_PLAYER_ROW &&
                   id->ebullet_x >= id->player_x - INV_PLAYER_HALF &&
                   id->ebullet_x <= id->player_x + INV_PLAYER_HALF) {
            id->ebullet_y = -1;
        }
    }

    /* Enemy fires */
    if (id->ebullet_y < 0 && id->enemies_alive > 0 && (rand() % 3) == 0) {
        int tries = 10;
        while (tries-- > 0) {
            int c = rand() % INV_ENEMY_COLS;
            for (int r = INV_ENEMY_ROWS - 1; r >= 0; r--) {
                if (id->enemies[r][c]) {
                    id->ebullet_x = id->enemy_x + invaders_enemy_grid_col(c);
                    id->ebullet_y = id->enemy_y + r + 1;
                    goto fire_done;
                }
            }
        }
    }
fire_done:;

    /* AI player */
    int target = invaders_nearest_col(id);
    if (target >= 0) {
        if (id->player_x < target)
            id->player_x++;
        else if (id->player_x > target)
            id->player_x--;
    }
    if (id->player_x < INV_PLAYER_HALF)
        id->player_x = INV_PLAYER_HALF;
    if (id->player_x > g->cols - 1 - INV_PLAYER_HALF)
        id->player_x = g->cols - 1 - INV_PLAYER_HALF;

    /* Player fires */
    if (id->bullet_y < 0 && (rand() % 2) == 0) {
        id->bullet_x = id->player_x;
        id->bullet_y = INV_PLAYER_ROW - 1;
    }

    /* All dead -> respawn */
    if (id->enemies_alive <= 0)
        invaders_reset_wave(id);

    /* Draw */
    pw_grid_fill_color(g, g->bg_color);

    for (int r = 0; r < INV_ENEMY_ROWS; r++) {
        for (int c = 0; c < INV_ENEMY_COLS; c++) {
            if (!id->enemies[r][c])
                continue;
            int ex = id->enemy_x + invaders_enemy_grid_col(c);
            int ey = id->enemy_y + r;
            if (ex >= 0 && ex < g->cols && ey >= 0 && ey < g->rows)
                pw_grid_set_color(g, (pw_pos_t) {ex, ey}, PW_RED);
        }
    }

    for (int i = -INV_PLAYER_HALF; i <= INV_PLAYER_HALF; i++) {
        int px = id->player_x + i;
        if (px >= 0 && px < g->cols)
            pw_grid_set_color(g, (pw_pos_t) {px, INV_PLAYER_ROW}, PW_GREEN);
    }

    if (id->bullet_y >= 0 && id->bullet_y < g->rows)
        pw_grid_set_color(g, (pw_pos_t) {id->bullet_x, id->bullet_y},
                          PW_YELLOW);

    if (id->ebullet_y >= 0 && id->ebullet_y < g->rows)
        pw_grid_set_color(g, (pw_pos_t) {id->ebullet_x, id->ebullet_y},
                          PW_MAGENTA);
}

static void invaders_destroy(void *data)
{
    free(data);
}

pw_design_t pw_design_invaders = {"Invaders", invaders_create, invaders_update,
                                  invaders_destroy};
