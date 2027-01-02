/*
 * examples/font-editor-glyph.c - glyph parsing, undo and hit testing for the
 * font editor
 */

#include "demo.h"
#include "font-editor.h"

void fe_parse_glyph(fe_glyph_t *g, int char_code)
{
    const signed char *raw = iui_get_glyph((unsigned char) char_code);

    g->left = IUI_GLYPH_LEFT(raw);
    g->right = IUI_GLYPH_RIGHT(raw);
    g->ascent = IUI_GLYPH_ASCENT(raw);
    g->descent = IUI_GLYPH_DESCENT(raw);
    g->n_ops = 0;
    g->n_points = 0;

    const signed char *it = IUI_GLYPH_DRAW(raw);
    for (;;) {
        signed char op = *it++;
        if (g->n_ops >= FE_MAX_OPS)
            break;
        switch (op) {
        case 'm':
            if (g->n_points + 1 > FE_MAX_POINTS)
                return;
            g->ops[g->n_ops].type = FE_OP_MOVE;
            g->ops[g->n_ops].n_pts = 1;
            g->ops[g->n_ops].pt_start = g->n_points;
            g->points[g->n_points].x = (float) it[0];
            g->points[g->n_points].y = (float) it[1];
            g->n_points++;
            g->n_ops++;
            it += 2;
            break;
        case 'l':
            if (g->n_points + 1 > FE_MAX_POINTS)
                return;
            g->ops[g->n_ops].type = FE_OP_LINE;
            g->ops[g->n_ops].n_pts = 1;
            g->ops[g->n_ops].pt_start = g->n_points;
            g->points[g->n_points].x = (float) it[0];
            g->points[g->n_points].y = (float) it[1];
            g->n_points++;
            g->n_ops++;
            it += 2;
            break;
        case 'c':
            if (g->n_points + 3 > FE_MAX_POINTS)
                return;
            g->ops[g->n_ops].type = FE_OP_CURVE;
            g->ops[g->n_ops].n_pts = 3;
            g->ops[g->n_ops].pt_start = g->n_points;
            g->points[g->n_points].x = (float) it[0];
            g->points[g->n_points].y = (float) it[1];
            g->points[g->n_points + 1].x = (float) it[2];
            g->points[g->n_points + 1].y = (float) it[3];
            g->points[g->n_points + 2].x = (float) it[4];
            g->points[g->n_points + 2].y = (float) it[5];
            g->n_points += 3;
            g->n_ops++;
            it += 6;
            break;
        case 'e':
            return;
        default:
            return;
        }
    }
}

void fe_push_undo(fe_state_t *st)
{
    memcpy(&st->undo_stack[st->undo_top], &st->glyph, sizeof(fe_glyph_t));
    st->undo_top = (st->undo_top + 1) % FE_UNDO_DEPTH;
    if (st->undo_count < FE_UNDO_DEPTH)
        st->undo_count++;
}

void fe_pop_undo(fe_state_t *st)
{
    if (st->undo_count <= 0)
        return;
    st->undo_top = (st->undo_top - 1 + FE_UNDO_DEPTH) % FE_UNDO_DEPTH;
    st->undo_count--;
    memcpy(&st->glyph, &st->undo_stack[st->undo_top], sizeof(fe_glyph_t));
    st->sel_first.op_idx = -1;
    st->sel_first.pt_idx = -1;
    st->sel_last.op_idx = -1;
    st->sel_last.pt_idx = -1;
}

/* Compute canvas origin: baseline sits so that the full glyph (ascent above,
 * descent below, both measured as distances from the baseline) is centered
 * vertically in the canvas. Horizontally, center the glyph width (left..right)
 * in the canvas.
 */
void fe_canvas_origin(const fe_state_t *st, float *ox, float *oy)
{
    float cw = st->canvas_rect.width;
    float ch = st->canvas_rect.height;
    float asc = (float) st->glyph.ascent;
    float desc = (float) st->glyph.descent;
    float left = (float) st->glyph.left;
    float right = (float) st->glyph.right;
    float glyph_h = (asc + desc) * st->zoom; /* total pixel height */
    float glyph_w = (right - left) * st->zoom;
    float margin = 20.0f;

    /* Baseline Y: position so ascent..descent block is centered */
    float top_y = (ch - glyph_h) * 0.5f + margin * 0.5f;
    if (top_y < margin)
        top_y = margin;
    *oy = st->canvas_rect.y + top_y + asc * st->zoom;

    /* Origin X: center glyph width */
    *ox = st->canvas_rect.x + (cw - glyph_w) * 0.5f - left * st->zoom;
}

/* Screen coords to glyph coords */
void fe_screen_to_glyph(const fe_state_t *st,
                        float sx,
                        float sy,
                        float *gx,
                        float *gy)
{
    float origin_x, origin_y;
    fe_canvas_origin(st, &origin_x, &origin_y);
    *gx = (sx - origin_x) / st->zoom;
    *gy = (sy - origin_y) / st->zoom;
}

/* Find nearest point to given glyph coordinates; returns point index or -1 */
int fe_hit_test(const fe_state_t *st, float gx, float gy, int *out_op)
{
    float threshold = 5.0f; /* glyph units */
    float best_dist = threshold * threshold;
    int best_pt = -1;
    int best_op = -1;

    for (int i = 0; i < st->glyph.n_ops; i++) {
        const fe_op_t *op = &st->glyph.ops[i];
        for (int j = 0; j < op->n_pts; j++) {
            int pi = op->pt_start + j;
            float dx = st->glyph.points[pi].x - gx;
            float dy = st->glyph.points[pi].y - gy;
            float d2 = dx * dx + dy * dy;
            if (d2 < best_dist) {
                best_dist = d2;
                best_pt = pi;
                best_op = i;
            }
        }
    }
    if (out_op)
        *out_op = best_op;
    return best_pt;
}

/* Draw grid lines on canvas background */
