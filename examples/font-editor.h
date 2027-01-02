/*
 * examples/font-editor.h - private types shared by the font editor files
 */

#pragma once

#include "../src/font.h"
#include "../src/internal.h"
#include "demo.h"

#define FE_MAX_OPS 64
#define FE_MAX_POINTS 192
#define FE_UNDO_DEPTH 8

typedef enum {
    FE_OP_MOVE,
    FE_OP_LINE,
    FE_OP_CURVE,
} fe_op_type_t;

typedef struct {
    fe_op_type_t type;
    int n_pts;    /* 1 for move/line, 3 for curve */
    int pt_start; /* index into points[] */
} fe_op_t;

typedef struct {
    float x, y;
} fe_point_t;

typedef struct {
    fe_op_t ops[FE_MAX_OPS];
    int n_ops;
    fe_point_t points[FE_MAX_POINTS];
    int n_points;
    int left, right, ascent, descent;
} fe_glyph_t;

typedef struct {
    int op_idx; /* -1 = none */
    int pt_idx; /* index into glyph points[], -1 = none */
} fe_selection_t;

typedef struct {
    int selected_char;
    float zoom;
    fe_glyph_t glyph;
    fe_glyph_t undo_stack[FE_UNDO_DEPTH];
    int undo_top;   /* next write slot (circular) */
    int undo_count; /* number of valid entries */
    fe_selection_t sel_first;
    fe_selection_t sel_last;
    iui_rect_t canvas_rect;
    int prev_char; /* track character changes to re-parse */
    bool moving;   /* true during arrow-key moves for undo coalescing */
} fe_state_t;


void fe_parse_glyph(fe_glyph_t *g, int char_code);
void fe_push_undo(fe_state_t *st);
void fe_pop_undo(fe_state_t *st);
void fe_canvas_origin(const fe_state_t *st, float *ox, float *oy);
void fe_screen_to_glyph(const fe_state_t *st,
                        float sx,
                        float sy,
                        float *gx,
                        float *gy);
int fe_hit_test(const fe_state_t *st, float gx, float gy, int *out_op);
void fe_draw_canvas_bg(iui_context *ui, const fe_state_t *st);
void fe_draw_glyph_path(iui_context *ui, const fe_state_t *st);
void fe_draw_control_points(iui_context *ui, const fe_state_t *st);
void fe_draw_char_grid(iui_context *ui, fe_state_t *st);
void fe_draw_op_list(iui_context *ui, const fe_state_t *st);
