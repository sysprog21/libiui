/*
 * examples/pixelwall.h - PixelWall pixel-grid demo for libIUI
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "demo.h"

/* Grid limits */
#define PW_MAX_ROWS 32
#define PW_MAX_COLS 64

/* RGBA color — no Raylib dependency. Intentionally named 'Color' to match
 * PixelWall source conventions and to avoid type-mismatch errors when the .c
 * file includes this header.
 */
typedef struct {
    unsigned char r, g, b, a;
} Color;

/* 2D integer position */
typedef struct {
    int x, y;
} pw_pos_t;

/* Pixel grid — static storage, no heap */
typedef struct {
    Color color[PW_MAX_ROWS][PW_MAX_COLS];
    uintptr_t data[PW_MAX_ROWS][PW_MAX_COLS];
    int rows, cols;
    Color bg_color;
    float moveInterval;
} pw_grid_t;

/* Design vtable */
typedef struct pw_design_t {
    const char *name;
    void *(*Create)(pw_grid_t *grid);
    void (*UpdateFrame)(pw_grid_t *grid, void *data);
    void (*Destroy)(void *data);
} pw_design_t;

/* Per-window state — embed this in demo_state_t */
typedef struct {
    pw_grid_t grid;
    pw_design_t *design;
    void *design_data;
    float timer;
    int tab; /* active tab index — persists across window open/close */
} pixelwall_state_t;

/* Well-known colors (no Raylib dependency) */
extern const Color PW_BLACK;
extern const Color PW_WHITE;
extern const Color PW_GREEN;
extern const Color PW_RED;
extern const Color PW_CYAN;
extern const Color PW_YELLOW;
extern const Color PW_MAGENTA;

/* Grid helpers (pixelwall.c) */
void pw_grid_fill_color(pw_grid_t *g, Color c);
void pw_grid_fill_data(pw_grid_t *g, uintptr_t d);
void pw_grid_set_color(pw_grid_t *g, pw_pos_t pos, Color c);
uintptr_t pw_grid_get_data(const pw_grid_t *g, pw_pos_t pos);
void pw_grid_set_data(pw_grid_t *g, pw_pos_t pos, uintptr_t d);
pw_pos_t pw_random_pos(int rows, int cols);
pw_pos_t pw_random_dir(void);

/* Designs, one per pixelwall-<name>.c */
extern pw_design_t pw_design_snake;
extern pw_design_t pw_design_pong;
extern pw_design_t pw_design_tetris;
extern pw_design_t pw_design_invaders;
extern pw_design_t pw_design_pacman_march;
