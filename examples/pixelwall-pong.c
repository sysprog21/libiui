/*
 * examples/pixelwall-pong.c - Pong design of the PixelWall demo
 */

#include "pixelwall.h"

#include <stdlib.h>
#include <string.h>

/* Design 1: Pong */

typedef struct {
    int rows, cols;
    pw_pos_t ball;
    pw_pos_t direction;
    int paddle1_y;
    int paddle2_y;
    int prev_paddle1_y;
    int prev_paddle2_y;
    int margin;
    int paddle_len;
} PongData;

static void *pong_create(pw_grid_t *g)
{
    PongData *pd = malloc(sizeof(PongData));
    if (!pd)
        return NULL;
    pd->margin = 1;
    pd->paddle_len = 1;
    pd->rows = g->rows - 2 * pd->margin;
    pd->cols = g->cols - 2 * pd->margin;
    pd->paddle1_y = pd->rows / 2;
    pd->paddle2_y = pd->rows / 2;
    pd->ball = (pw_pos_t) {pd->cols / 2, pd->rows / 2};
    pd->direction = (pw_pos_t) {1, 1};
    pd->prev_paddle1_y = pd->paddle1_y;
    pd->prev_paddle2_y = pd->paddle2_y;
    g->moveInterval = 0.05f;
    return pd;
}

static void pong_update(pw_grid_t *g, void *data)
{
    PongData *pd = (PongData *) data;

    /* Clear previous ball */
    pw_pos_t pb = {pd->margin + pd->ball.x, pd->margin + pd->ball.y};
    pw_grid_set_color(g, pb, g->bg_color);

    /* Clear previous paddles */
    for (int i = -pd->paddle_len; i <= pd->paddle_len; i++) {
        pw_pos_t p1 = {pd->margin, pd->margin + pd->prev_paddle1_y + i};
        pw_pos_t p2 = {pd->margin + pd->cols - 1,
                       pd->margin + pd->prev_paddle2_y + i};
        pw_grid_set_color(g, p1, g->bg_color);
        pw_grid_set_color(g, p2, g->bg_color);
    }

    /* Move ball */
    pd->ball.x += pd->direction.x;
    pd->ball.y += pd->direction.y;

    /* Wall bounce */
    if (pd->ball.y < 0 || pd->ball.y >= pd->rows) {
        pd->direction.y *= -1;
        pd->ball.y += pd->direction.y;
    }

    /* Paddle bounces */
    if (pd->ball.x == 1 && pd->ball.y >= pd->paddle1_y - pd->paddle_len &&
        pd->ball.y <= pd->paddle1_y + pd->paddle_len)
        pd->direction.x *= -1;
    if (pd->ball.x == pd->cols - 2 &&
        pd->ball.y >= pd->paddle2_y - pd->paddle_len &&
        pd->ball.y <= pd->paddle2_y + pd->paddle_len)
        pd->direction.x *= -1;

    /* Ball out of bounds: reset — capture exit side before recentering */
    if (pd->ball.x < 0 || pd->ball.x >= pd->cols) {
        int exited_left = (pd->ball.x < 0);
        pd->ball.x = pd->cols / 2;
        pd->ball.y = pd->rows / 2;
        pd->direction.x = exited_left ? 1 : -1;
    }

    /* Simple paddle AI */
    if (pd->ball.y > pd->paddle1_y)
        pd->paddle1_y++;
    if (pd->ball.y < pd->paddle1_y)
        pd->paddle1_y--;
    if (pd->ball.y > pd->paddle2_y)
        pd->paddle2_y++;
    if (pd->ball.y < pd->paddle2_y)
        pd->paddle2_y--;

    /* Clamp paddles */
    if (pd->paddle1_y < pd->paddle_len)
        pd->paddle1_y = pd->paddle_len;
    if (pd->paddle1_y >= pd->rows - pd->paddle_len)
        pd->paddle1_y = pd->rows - pd->paddle_len - 1;
    if (pd->paddle2_y < pd->paddle_len)
        pd->paddle2_y = pd->paddle_len;
    if (pd->paddle2_y >= pd->rows - pd->paddle_len)
        pd->paddle2_y = pd->rows - pd->paddle_len - 1;

    /* Draw paddles */
    for (int i = -pd->paddle_len; i <= pd->paddle_len; i++) {
        pw_pos_t p1 = {pd->margin, pd->margin + pd->paddle1_y + i};
        pw_pos_t p2 = {pd->margin + pd->cols - 1,
                       pd->margin + pd->paddle2_y + i};
        pw_grid_set_color(g, p1, PW_WHITE);
        pw_grid_set_color(g, p2, PW_WHITE);
    }

    /* Draw ball */
    pw_pos_t ball_pos = {pd->margin + pd->ball.x, pd->margin + pd->ball.y};
    pw_grid_set_color(g, ball_pos, PW_CYAN);

    pd->prev_paddle1_y = pd->paddle1_y;
    pd->prev_paddle2_y = pd->paddle2_y;
}

static void pong_destroy(void *data)
{
    free(data);
}

pw_design_t pw_design_pong = {"Pong", pong_create, pong_update, pong_destroy};
