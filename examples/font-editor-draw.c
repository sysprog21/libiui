/*
 * examples/font-editor-draw.c - canvas rendering for the font editor
 */

#include "demo.h"
#include "font-editor.h"

void fe_draw_canvas_bg(iui_context *ui, const fe_state_t *st)
{
    const iui_theme_t *theme = iui_get_theme(ui);
    iui_rect_t cr = st->canvas_rect;
    float ox, oy;
    fe_canvas_origin(st, &ox, &oy);
    float z = st->zoom;

    /* Canvas background */
    ui->renderer.draw_box(cr, 0, theme->surface_container, ui->renderer.user);

    /* Pre-compute screen-space bounds for grid extent */
    float sy_top = oy + -64.0f * z;
    float sy_bot = oy + 20.0f * z;
    float sx_left = ox + -80.0f * z;
    float sx_right = ox + 80.0f * z;
    float cr_right = cr.x + cr.width;
    float cr_bottom = cr.y + cr.height;

    /* Grid lines at 10-unit glyph intervals */
    uint32_t grid_color = (theme->outline_variant & 0x00FFFFFF) | 0x30000000;
    float step = 10.0f;
    /* Vertical grid lines */
    for (float gx = -80.0f; gx <= 80.0f; gx += step) {
        float sx = ox + gx * z;
        if (sx >= cr.x && sx <= cr_right)
            iui_draw_line(ui, sx, fmaxf(sy_top, cr.y), sx,
                          fminf(sy_bot, cr_bottom), 1.0f, grid_color);
    }
    /* Horizontal grid lines */
    for (float gy = -60.0f; gy <= 20.0f; gy += step) {
        float sy = oy + gy * z;
        if (sy >= cr.y && sy <= cr_bottom)
            iui_draw_line(ui, fmaxf(sx_left, cr.x), sy,
                          fminf(sx_right, cr_right), sy, 1.0f, grid_color);
    }

    /* Baseline (y=0) in red */
    if (oy >= cr.y && oy <= cr_bottom)
        iui_draw_line(ui, fmaxf(sx_left, cr.x), oy, fminf(sx_right, cr_right),
                      oy, 1.5f, 0xFFCC3333);

    /* Ascent line in blue */
    if (st->glyph.ascent != 0) {
        float sy = oy + (float) -st->glyph.ascent * z;
        if (sy >= cr.y && sy <= cr_bottom)
            iui_draw_line(ui, fmaxf(sx_left, cr.x), sy,
                          fminf(sx_right, cr_right), sy, 1.0f, 0xFF3366CC);
    }

    /* Descent line in blue */
    if (st->glyph.descent != 0) {
        float sy = oy + (float) -st->glyph.descent * z;
        if (sy >= cr.y && sy <= cr_bottom)
            iui_draw_line(ui, fmaxf(sx_left, cr.x), sy,
                          fminf(sx_right, cr_right), sy, 1.0f, 0xFF3366CC);
    }

    /* Left bearing in green */
    {
        float sx = ox + (float) st->glyph.left * z;
        if (sx >= cr.x && sx <= cr_right)
            iui_draw_line(ui, sx, fmaxf(sy_top, cr.y), sx,
                          fminf(sy_bot, cr_bottom), 1.0f, 0xFF33AA33);
    }

    /* Right bearing in green */
    {
        float sx = ox + (float) st->glyph.right * z;
        if (sx >= cr.x && sx <= cr_right)
            iui_draw_line(ui, sx, fmaxf(sy_top, cr.y), sx,
                          fminf(sy_bot, cr_bottom), 1.0f, 0xFF33AA33);
    }
}

/* Render the glyph path using line segments (flatten beziers) */
void fe_draw_glyph_path(iui_context *ui, const fe_state_t *st)
{
    const fe_glyph_t *g = &st->glyph;
    const iui_theme_t *theme = iui_get_theme(ui);
    uint32_t path_color = theme->on_surface;
    float ox, oy;
    fe_canvas_origin(st, &ox, &oy);
    float z = st->zoom;
    float pen_x = 0, pen_y = 0;

    for (int i = 0; i < g->n_ops; i++) {
        const fe_op_t *op = &g->ops[i];
        const fe_point_t *pts = &g->points[op->pt_start];

        switch (op->type) {
        case FE_OP_MOVE:
            pen_x = pts[0].x;
            pen_y = pts[0].y;
            break;
        case FE_OP_LINE: {
            float sx0 = ox + pen_x * z, sy0 = oy + pen_y * z;
            float sx1 = ox + pts[0].x * z, sy1 = oy + pts[0].y * z;
            iui_draw_line(ui, sx0, sy0, sx1, sy1, 1.5f, path_color);
            pen_x = pts[0].x;
            pen_y = pts[0].y;
            break;
        }
        case FE_OP_CURVE: {
            float x0 = pen_x, y0 = pen_y;
            float x1 = pts[0].x, y1 = pts[0].y;
            float x2 = pts[1].x, y2 = pts[1].y;
            float x3 = pts[2].x, y3 = pts[2].y;
            int segments = 16;
            float inv = 1.0f / (float) segments;
            float prev_sx = ox + x0 * z, prev_sy = oy + y0 * z;
            for (int s = 1; s <= segments; s++) {
                float t = (float) s * inv;
                float u = 1.0f - t;
                float bx = u * u * u * x0 + 3 * u * u * t * x1 +
                           3 * u * t * t * x2 + t * t * t * x3;
                float by = u * u * u * y0 + 3 * u * u * t * y1 +
                           3 * u * t * t * y2 + t * t * t * y3;
                float cur_sx = ox + bx * z, cur_sy = oy + by * z;
                iui_draw_line(ui, prev_sx, prev_sy, cur_sx, cur_sy, 1.5f,
                              path_color);
                prev_sx = cur_sx;
                prev_sy = cur_sy;
            }
            pen_x = x3;
            pen_y = y3;
            break;
        }
        }
    }
}

/* Draw a control point; enlarged with white ring when selected */
static void fe_draw_point(iui_context *ui,
                          const fe_state_t *st,
                          float sx,
                          float sy,
                          int pt_idx,
                          uint32_t color)
{
    bool selected =
        (st->sel_first.pt_idx == pt_idx) || (st->sel_last.pt_idx == pt_idx);
    if (selected)
        iui_draw_circle(ui, sx, sy, 6.0f, color, 0xFFFFFFFF, 2.0f);
    else
        iui_draw_circle(ui, sx, sy, 4.0f, color, 0, 0);
}

/* Draw control points with color coding */
void fe_draw_control_points(iui_context *ui, const fe_state_t *st)
{
    const fe_glyph_t *g = &st->glyph;
    float ox, oy;
    fe_canvas_origin(st, &ox, &oy);
    float z = st->zoom;

    /* Colors: move=yellow, line=red, curve ctrl=blue, curve end=green */
    uint32_t col_move = 0xFFCCCC00;
    uint32_t col_line = 0xFFCC3333;
    uint32_t col_ctrl = 0xFF3366CC;
    uint32_t col_end = 0xFF33AA33;
    uint32_t col_handle = 0x80888888;

    for (int i = 0; i < g->n_ops; i++) {
        const fe_op_t *op = &g->ops[i];
        const fe_point_t *pts = &g->points[op->pt_start];

        if (op->type == FE_OP_CURVE) {
            /* Find pen position from previous op's endpoint */
            float pen_gx = 0, pen_gy = 0;
            if (i > 0) {
                const fe_op_t *prev = &g->ops[i - 1];
                int last_pt = prev->pt_start + prev->n_pts - 1;
                pen_gx = g->points[last_pt].x;
                pen_gy = g->points[last_pt].y;
            }
            float sx_pen = ox + pen_gx * z, sy_pen = oy + pen_gy * z;
            float sx_c0 = ox + pts[0].x * z, sy_c0 = oy + pts[0].y * z;
            float sx_c1 = ox + pts[1].x * z, sy_c1 = oy + pts[1].y * z;
            float sx_end = ox + pts[2].x * z, sy_end = oy + pts[2].y * z;

            /* Handle lines */
            iui_draw_line(ui, sx_pen, sy_pen, sx_c0, sy_c0, 1.0f, col_handle);
            iui_draw_line(ui, sx_end, sy_end, sx_c1, sy_c1, 1.0f, col_handle);

            fe_draw_point(ui, st, sx_c0, sy_c0, op->pt_start, col_ctrl);
            fe_draw_point(ui, st, sx_c1, sy_c1, op->pt_start + 1, col_ctrl);
            fe_draw_point(ui, st, sx_end, sy_end, op->pt_start + 2, col_end);
        } else {
            uint32_t col = (op->type == FE_OP_MOVE) ? col_move : col_line;
            float sx = ox + pts[0].x * z, sy = oy + pts[0].y * z;
            fe_draw_point(ui, st, sx, sy, op->pt_start, col);
        }
    }
}

/* Draw clickable ASCII grid (0x20..0x7E). Dynamically fits columns to window
 * width for consistent layout.
 */
void fe_draw_char_grid(iui_context *ui, fe_state_t *st)
{
    const iui_theme_t *theme = iui_get_theme(ui);
    int start_char = 0x20;
    int end_char = 0x7E;
    int total_chars = end_char - start_char + 1; /* 95 printable chars */
    float cell_h = 14.0f;

    /* Determine column count from current layout width */
    float avail_w = ui->layout.width;
    if (avail_w < 40.0f)
        avail_w = 300.0f;
    float cell_w = 13.0f;
    int cols = (int) (avail_w / cell_w);
    if (cols < 10)
        cols = 10;
    if (cols > 32)
        cols = 32;

    int rows = (total_chars + cols - 1) / cols;
    float total_h = (float) rows * cell_h;

    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = total_h})) {
        iui_rect_t area = iui_layout_next(ui, NULL);

        /* Recompute cell_w to fill the allocated width evenly */
        cell_w = area.width / (float) cols;

        for (int ch = start_char; ch <= end_char; ch++) {
            int idx = ch - start_char;
            int col = idx % cols;
            int row = idx / cols;
            iui_rect_t cell = {area.x + (float) col * cell_w,
                               area.y + (float) row * cell_h, cell_w, cell_h};

            /* Highlight selected character */
            if (ch == st->selected_char)
                ui->renderer.draw_box(cell, 2.0f, theme->primary_container,
                                      ui->renderer.user);

            /* Draw character label */
            const char label[2] = {(char) ch, '\0'};
            float tw = iui_text_width_vec(label, ui->font_height);
            float tx = cell.x + (cell_w - tw) * 0.5f;
            float ty = cell.y + (cell_h - ui->font_height) * 0.5f;
            iui_draw_text_vec(ui, tx, ty, label,
                              ch == st->selected_char
                                  ? theme->on_primary_container
                                  : theme->on_surface);

            /* Hit test for mouse click */
            float mx = ui->mouse_pos.x, my = ui->mouse_pos.y;
            if ((ui->mouse_pressed & IUI_MOUSE_LEFT) && mx >= cell.x &&
                mx < cell.x + cell.width && my >= cell.y &&
                my < cell.y + cell.height) {
                st->selected_char = ch;
            }
        }
        iui_layout_end(ui);
    }
}

/* Draw compact operation list -- show selected op's neighborhood */
void fe_draw_op_list(iui_context *ui, const fe_state_t *st)
{
    const fe_glyph_t *g = &st->glyph;
    static const char *tn[] = {"m", "l", "c"};
    int max_show = 4;

    /* Center the view around the selected op if possible */
    int center = st->sel_first.op_idx >= 0 ? st->sel_first.op_idx : 0;
    int start = center - max_show / 2;
    if (start < 0)
        start = 0;
    int end = start + max_show;
    if (end > g->n_ops)
        end = g->n_ops;

    for (int i = start; i < end; i++) {
        const fe_op_t *op = &g->ops[i];
        const fe_point_t *pts = &g->points[op->pt_start];
        bool is_sel = (st->sel_first.op_idx == i) || (st->sel_last.op_idx == i);
        const char *type_str = (unsigned) op->type < 3 ? tn[op->type] : "?";

        if (op->type == FE_OP_CURVE) {
            iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                            "%s%d:%s(%.0f,%.0f %.0f,%.0f %.0f,%.0f)",
                            is_sel ? ">" : " ", i, type_str, pts[0].x, pts[0].y,
                            pts[1].x, pts[1].y, pts[2].x, pts[2].y);
        } else {
            iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                            "%s%d:%s(%.0f,%.0f)", is_sel ? ">" : " ", i,
                            type_str, pts[0].x, pts[0].y);
        }
    }
    if (g->n_ops > max_show)
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "  [%d/%d ops]", end, g->n_ops);
}

/* Handle mouse clicks on the canvas for point selection */
