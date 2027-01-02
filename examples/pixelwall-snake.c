/*
 * examples/pixelwall-snake.c - Snake design of the PixelWall demo
 */

#include "pixelwall.h"

#include <stdlib.h>
#include <string.h>

/* Design 0: Snake */

#define SNAKE_MAX_LEN 100
#define SNAKE_INIT_LEN 5

typedef struct {
    pw_pos_t position;
    Color color;
} SnakeSegment;

typedef struct {
    SnakeSegment *body;
    int length;
    int max_length;
} SnakeWorm;

typedef struct {
    SnakeWorm worm;
    pw_pos_t fruit_pos;
    Color fruit_color;
    pw_pos_t dir;
    bool game_over;
} SnakeState;

#define CELL_WORM (1u << 0)
#define CELL_FRUIT (1u << 1)

static bool snake_is_worm(const pw_grid_t *g, pw_pos_t p)
{
    return !!(pw_grid_get_data(g, p) & CELL_WORM);
}

static bool snake_is_fruit(const pw_grid_t *g, pw_pos_t p)
{
    return !!(pw_grid_get_data(g, p) & CELL_FRUIT);
}

static void snake_set_worm(pw_grid_t *g, pw_pos_t p, bool v)
{
    uintptr_t d = pw_grid_get_data(g, p);
    pw_grid_set_data(g, p, (d & ~(uintptr_t) CELL_WORM) | (v ? CELL_WORM : 0));
}

static void snake_set_fruit(pw_grid_t *g, pw_pos_t p, bool v)
{
    uintptr_t d = pw_grid_get_data(g, p);
    pw_grid_set_data(g, p,
                     (d & ~(uintptr_t) CELL_FRUIT) | (v ? CELL_FRUIT : 0));
}

static void snake_place_fruit(pw_grid_t *g, SnakeState *st)
{
    pw_pos_t p;
    int tries = 0;
    do {
        p = pw_random_pos(g->rows, g->cols);
        tries++;
    } while (snake_is_worm(g, p) && tries < 200);
    st->fruit_pos = p;
    st->fruit_color = PW_RED;
    pw_grid_set_color(g, p, st->fruit_color);
    snake_set_fruit(g, p, true);
}

static void snake_init_worm(pw_grid_t *g, SnakeState *st)
{
    st->worm.max_length = SNAKE_MAX_LEN;
    st->worm.body = malloc(SNAKE_MAX_LEN * sizeof(SnakeSegment));
    if (!st->worm.body)
        return;
    st->worm.length = SNAKE_INIT_LEN;
    int sr = g->rows / 2;
    int sc = g->cols / 2;
    for (int i = 0; i < SNAKE_INIT_LEN; i++) {
        pw_pos_t p = {sc - i, sr};
        st->worm.body[i].position = p;
        st->worm.body[i].color = PW_GREEN;
        pw_grid_set_color(g, p, PW_GREEN);
        snake_set_worm(g, p, true);
    }
}

static bool snake_safe(const pw_grid_t *g, pw_pos_t p)
{
    return p.x >= 0 && p.x < g->cols && p.y >= 0 && p.y < g->rows &&
           !snake_is_worm(g, p);
}

static void snake_ai(const pw_grid_t *g, SnakeState *st)
{
    pw_pos_t head = st->worm.body[0].position;
    pw_pos_t fp = st->fruit_pos;
    pw_pos_t desired = {0, 0};

    if (fp.x != head.x) {
        desired.x = (fp.x > head.x) ? 1 : -1;
        desired.y = 0;
    } else if (fp.y != head.y) {
        desired.x = 0;
        desired.y = (fp.y > head.y) ? 1 : -1;
    }

    pw_pos_t next = {head.x + desired.x, head.y + desired.y};
    if (snake_safe(g, next)) {
        st->dir = desired;
        return;
    }

    static const pw_pos_t dirs4[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int i = 0; i < 4; i++) {
        pw_pos_t np = {head.x + dirs4[i].x, head.y + dirs4[i].y};
        if (snake_safe(g, np)) {
            st->dir = dirs4[i];
            return;
        }
    }
}

static void *snake_create(pw_grid_t *g)
{
    SnakeState *st = malloc(sizeof(SnakeState));
    if (!st)
        return NULL;
    memset(st, 0, sizeof(*st));
    snake_init_worm(g, st);
    if (!st->worm.body) {
        free(st);
        return NULL;
    }
    snake_place_fruit(g, st);
    st->dir = pw_random_dir();
    st->game_over = false;
    g->moveInterval = 0.12f;
    return st;
}

static void snake_update(pw_grid_t *g, void *data)
{
    SnakeState *st = (SnakeState *) data;

    if (st->game_over) {
        /* reset: free old body first to avoid leak */
        free(st->worm.body);
        st->worm.body = NULL;
        pw_grid_fill_color(g, g->bg_color);
        pw_grid_fill_data(g, 0);
        snake_init_worm(g, st);
        if (!st->worm.body)
            return;
        snake_place_fruit(g, st);
        st->dir = pw_random_dir();
        st->game_over = false;
        return;
    }

    snake_ai(g, st);

    pw_pos_t head = st->worm.body[0].position;
    pw_pos_t new_head = {head.x + st->dir.x, head.y + st->dir.y};

    if (!snake_safe(g, new_head)) {
        st->game_over = true;
        return;
    }

    bool grow = snake_is_fruit(g, new_head);

    /* Always clear the tail cell: when growing at max length the tail shifts
     * but doesn't extend, so the old tail must still be erased.
     */
    pw_pos_t tail = st->worm.body[st->worm.length - 1].position;
    pw_grid_set_color(g, tail, g->bg_color);
    snake_set_worm(g, tail, false);

    if (grow) {
        /* Clear fruit marker; extend only if below max length */
        snake_set_fruit(g, new_head, false);
        if (st->worm.length < st->worm.max_length)
            st->worm.length++;
    }

    for (int i = st->worm.length - 1; i > 0; i--)
        st->worm.body[i] = st->worm.body[i - 1];
    st->worm.body[0].position = new_head;

    for (int i = 0; i < st->worm.length; i++) {
        pw_grid_set_color(g, st->worm.body[i].position, PW_GREEN);
        snake_set_worm(g, st->worm.body[i].position, true);
    }

    if (grow)
        snake_place_fruit(g, st);
}

static void snake_destroy(void *data)
{
    SnakeState *st = (SnakeState *) data;
    if (st) {
        free(st->worm.body);
        free(st);
    }
}

pw_design_t pw_design_snake = {"Snake", snake_create, snake_update,
                               snake_destroy};
