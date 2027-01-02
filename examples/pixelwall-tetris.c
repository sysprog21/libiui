/*
 * examples/pixelwall-tetris.c - Tetris design of the PixelWall demo
 */

#include "pixelwall.h"

#include <stdlib.h>
#include <string.h>

/* Design 3: Tetris */

#define FIELD_W 10
#define FIELD_H 16
#define FIELD_X 6
#define NUM_PIECES 7
#define DROP_TICKS 4

static const uint16_t tetris_pieces[NUM_PIECES][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444}, /* I */
    {0x6600, 0x6600, 0x6600, 0x6600}, /* O */
    {0x0E40, 0x4C40, 0x4E00, 0x4640}, /* T */
    {0x06C0, 0x8C40, 0x6C00, 0x4620}, /* S */
    {0x0C60, 0x4C80, 0xC600, 0x2640}, /* Z */
    {0x0E80, 0xC440, 0x2E00, 0x44C0}, /* L */
    {0x0E20, 0x44C0, 0x8E00, 0xC880}, /* J */
};

static const Color tetris_colors[NUM_PIECES] = {
    {85, 255, 255, 255}, /* I - Cyan */
    {255, 255, 85, 255}, /* O - Yellow */
    {255, 85, 255, 255}, /* T - Magenta */
    {85, 255, 85, 255},  /* S - Green */
    {255, 85, 85, 255},  /* Z - Red */
    {255, 170, 0, 255},  /* L - Orange */
    {85, 85, 255, 255},  /* J - Blue */
};

typedef struct {
    int field[FIELD_H][FIELD_W];
    int field_color[FIELD_H][FIELD_W];
    int piece, rotation;
    int piece_x, piece_y;
    int tick;
    int target_x, target_rot;
} TetrisData;

static bool tetris_piece_cell(int type, int rot, int r, int c)
{
    uint16_t bits = tetris_pieces[type][rot];
    int idx = r * 4 + c;
    return (bits >> (15 - idx)) & 1;
}

static bool tetris_collides(const TetrisData *td,
                            int type,
                            int rot,
                            int px,
                            int py)
{
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!tetris_piece_cell(type, rot, r, c))
                continue;
            int fx = px + c;
            int fy = py + r;
            if (fx < 0 || fx >= FIELD_W || fy >= FIELD_H)
                return true;
            if (fy >= 0 && td->field[fy][fx])
                return true;
        }
    }
    return false;
}

static int tetris_field_height(const TetrisData *td)
{
    int h = 0;
    for (int c = 0; c < FIELD_W; c++) {
        for (int r = 0; r < FIELD_H; r++) {
            if (td->field[r][c]) {
                int col_h = FIELD_H - r;
                if (col_h > h)
                    h = col_h;
                break;
            }
        }
    }
    return h;
}

static int tetris_count_holes(const TetrisData *td)
{
    int holes = 0;
    for (int c = 0; c < FIELD_W; c++) {
        bool found = false;
        for (int r = 0; r < FIELD_H; r++) {
            if (td->field[r][c])
                found = true;
            else if (found)
                holes++;
        }
    }
    return holes;
}

static int tetris_count_complete(const TetrisData *td)
{
    int n = 0;
    for (int r = 0; r < FIELD_H; r++) {
        bool full = true;
        for (int c = 0; c < FIELD_W; c++) {
            if (!td->field[r][c]) {
                full = false;
                break;
            }
        }
        if (full)
            n++;
    }
    return n;
}

static void tetris_ai_choose(TetrisData *td)
{
    int best_score = -100000;
    int best_x = td->piece_x;
    int best_rot = td->rotation;

    for (int rot = 0; rot < 4; rot++) {
        for (int x = -2; x < FIELD_W; x++) {
            if (tetris_collides(td, td->piece, rot, x, td->piece_y))
                continue;
            int y = td->piece_y;
            while (!tetris_collides(td, td->piece, rot, x, y + 1))
                y++;
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    if (tetris_piece_cell(td->piece, rot, r, c) && y + r >= 0 &&
                        y + r < FIELD_H && x + c >= 0 && x + c < FIELD_W)
                        td->field[y + r][x + c] = 1;
            int score = tetris_count_complete(td) * 100 -
                        tetris_field_height(td) * 10 -
                        tetris_count_holes(td) * 30;
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    if (tetris_piece_cell(td->piece, rot, r, c) && y + r >= 0 &&
                        y + r < FIELD_H && x + c >= 0 && x + c < FIELD_W)
                        td->field[y + r][x + c] = 0;
            if (score > best_score) {
                best_score = score;
                best_x = x;
                best_rot = rot;
            }
        }
    }
    td->target_x = best_x;
    td->target_rot = best_rot;
}

static void tetris_spawn(TetrisData *td)
{
    td->piece = rand() % NUM_PIECES;
    td->rotation = 0;
    td->piece_x = FIELD_W / 2 - 2;
    td->piece_y = -1;
    tetris_ai_choose(td);
}

static void tetris_clear_rows(TetrisData *td)
{
    for (int r = FIELD_H - 1; r >= 0; r--) {
        bool full = true;
        for (int c = 0; c < FIELD_W; c++) {
            if (!td->field[r][c]) {
                full = false;
                break;
            }
        }
        if (full) {
            for (int rr = r; rr > 0; rr--) {
                for (int c = 0; c < FIELD_W; c++) {
                    td->field[rr][c] = td->field[rr - 1][c];
                    td->field_color[rr][c] = td->field_color[rr - 1][c];
                }
            }
            for (int c = 0; c < FIELD_W; c++) {
                td->field[0][c] = 0;
                td->field_color[0][c] = 0;
            }
            r++;
        }
    }
}

static void *tetris_create(pw_grid_t *g)
{
    (void) g;
    TetrisData *td = calloc(1, sizeof(TetrisData));
    if (!td)
        return NULL;
    tetris_spawn(td);
    g->moveInterval = 0.05f;
    return td;
}

static void tetris_update(pw_grid_t *g, void *data)
{
    TetrisData *td = (TetrisData *) data;

    td->tick++;
    if (td->tick < DROP_TICKS)
        return;
    td->tick = 0;

    /* Rotate toward target */
    if (td->rotation != td->target_rot) {
        int nr = (td->rotation + 1) % 4;
        if (!tetris_collides(td, td->piece, nr, td->piece_x, td->piece_y))
            td->rotation = nr;
    }
    /* Slide toward target x */
    if (td->piece_x < td->target_x) {
        if (!tetris_collides(td, td->piece, td->rotation, td->piece_x + 1,
                             td->piece_y))
            td->piece_x++;
    } else if (td->piece_x > td->target_x) {
        if (!tetris_collides(td, td->piece, td->rotation, td->piece_x - 1,
                             td->piece_y))
            td->piece_x--;
    }

    /* Drop */
    if (!tetris_collides(td, td->piece, td->rotation, td->piece_x,
                         td->piece_y + 1)) {
        td->piece_y++;
    } else {
        /* Lock */
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                if (!tetris_piece_cell(td->piece, td->rotation, r, c))
                    continue;
                int fy = td->piece_y + r;
                int fx = td->piece_x + c;
                if (fy >= 0 && fy < FIELD_H && fx >= 0 && fx < FIELD_W) {
                    td->field[fy][fx] = 1;
                    td->field_color[fy][fx] = td->piece;
                }
            }
        }
        tetris_clear_rows(td);
        tetris_spawn(td);
        if (tetris_collides(td, td->piece, td->rotation, td->piece_x,
                            td->piece_y)) {
            memset(td->field, 0, sizeof(td->field));
            memset(td->field_color, 0, sizeof(td->field_color));
            tetris_spawn(td);
        }
    }

    /* Draw */
    pw_grid_fill_color(g, g->bg_color);

    /* Locked cells */
    for (int r = 0; r < FIELD_H; r++) {
        for (int c = 0; c < FIELD_W; c++) {
            if (td->field[r][c]) {
                Color col = tetris_colors[td->field_color[r][c]];
                pw_pos_t p = {FIELD_X + c, r};
                pw_grid_set_color(g, p, col);
            }
        }
    }

    /* Current piece */
    Color pc = tetris_colors[td->piece];
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!tetris_piece_cell(td->piece, td->rotation, r, c))
                continue;
            int gy = td->piece_y + r;
            int gx = td->piece_x + c;
            if (gy >= 0 && gy < FIELD_H && gx >= 0 && gx < FIELD_W) {
                pw_pos_t p = {FIELD_X + gx, gy};
                pw_grid_set_color(g, p, pc);
            }
        }
    }

    /* Borders */
    Color border = {170, 170, 170, 255};
    for (int r = 0; r < FIELD_H; r++) {
        pw_grid_set_color(g, (pw_pos_t) {FIELD_X - 1, r}, border);
        pw_grid_set_color(g, (pw_pos_t) {FIELD_X + FIELD_W, r}, border);
    }
}

static void tetris_destroy(void *data)
{
    free(data);
}

pw_design_t pw_design_tetris = {"Tetris", tetris_create, tetris_update,
                                tetris_destroy};
