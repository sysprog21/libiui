/*
 * examples/font-editor.c - glyph editor window for the vector font
 */

#include "font-editor.h"
#include "demo.h"

static void fe_handle_mouse(iui_context *ui, fe_state_t *st)
{
    float mx = ui->mouse_pos.x, my = ui->mouse_pos.y;
    iui_rect_t cr = st->canvas_rect;

    /* Check mouse within canvas */
    if (mx < cr.x || mx > cr.x + cr.width || my < cr.y || my > cr.y + cr.height)
        return;

    if (ui->mouse_pressed & IUI_MOUSE_LEFT) {
        st->moving = false;
        float gx, gy;
        fe_screen_to_glyph(st, mx, my, &gx, &gy);
        int op_idx = -1;
        int pt_idx = fe_hit_test(st, gx, gy, &op_idx);
        st->sel_first.op_idx = op_idx;
        st->sel_first.pt_idx = pt_idx;
    }

    if (ui->mouse_pressed & IUI_MOUSE_RIGHT) {
        st->moving = false;
        float gx, gy;
        fe_screen_to_glyph(st, mx, my, &gx, &gy);
        int op_idx = -1;
        int pt_idx = fe_hit_test(st, gx, gy, &op_idx);
        st->sel_last.op_idx = op_idx;
        st->sel_last.pt_idx = pt_idx;
    }
}

/* Handle keyboard input for point movement and undo */
static void fe_handle_keys(const iui_context *ui, fe_state_t *st)
{
    int key = ui->key_pressed;
    if (key == 0) {
        st->moving = false;
        return;
    }

    /* 'u' = undo */
    if (key == 'u' || key == 'U') {
        st->moving = false;
        fe_pop_undo(st);
        return;
    }

    /* Escape = clear selection */
    if (key == IUI_KEY_ESCAPE) {
        st->moving = false;
        st->sel_first.op_idx = -1;
        st->sel_first.pt_idx = -1;
        st->sel_last.op_idx = -1;
        st->sel_last.pt_idx = -1;
        return;
    }

    /* Arrow keys move selected point */
    if (st->sel_first.pt_idx < 0)
        return;

    float dx = 0, dy = 0;
    if (key == IUI_KEY_LEFT)
        dx = -1.0f;
    else if (key == IUI_KEY_RIGHT)
        dx = 1.0f;
    else if (key == IUI_KEY_UP)
        dy = -1.0f;
    else if (key == IUI_KEY_DOWN)
        dy = 1.0f;
    else
        return;

    /* Coalesce consecutive arrow moves into a single undo entry */
    if (!st->moving)
        fe_push_undo(st);
    st->moving = true;
    int pi = st->sel_first.pt_idx;
    st->glyph.points[pi].x += dx;
    st->glyph.points[pi].y += dy;

    /* Shift + arrow: also move paired control point in curves */
    if (ui->modifiers & IUI_MOD_SHIFT) {
        int oi = st->sel_first.op_idx;
        if (oi >= 0 && st->glyph.ops[oi].type == FE_OP_CURVE) {
            int base = st->glyph.ops[oi].pt_start;
            int offset = pi - base;
            /* cp1 (offset 0) pairs with cp2 (offset 1) */
            int pair = -1;
            if (offset == 0)
                pair = base + 1;
            else if (offset == 1)
                pair = base;
            if (pair >= 0 && pair < st->glyph.n_points) {
                st->glyph.points[pair].x += dx;
                st->glyph.points[pair].y += dy;
            }
        }
    }
}

static void font_editor_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    static fe_state_t st = {
        .selected_char = 'A',
        .zoom = 4.0f,
        .undo_top = 0,
        .undo_count = 0,
        .sel_first = {-1, -1},
        .sel_last = {-1, -1},
        .prev_char = -1,
        .moving = false,
    };

    /* Re-parse glyph when character changes */
    if (st.selected_char != st.prev_char) {
        fe_parse_glyph(&st.glyph, st.selected_char);
        st.prev_char = st.selected_char;
        st.sel_first.op_idx = -1;
        st.sel_first.pt_idx = -1;
        st.sel_last.op_idx = -1;
        st.sel_last.pt_idx = -1;
        st.undo_top = 0;
        st.undo_count = 0;
        st.moving = false;
    }

    demo_window_begin(env, &demo_font_editor);

    /* Row 1: Prev/Next + character info */
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 3,
                                               .cell_w = 50.f,
                                               .cell_h = 24,
                                               .pad = 4.f});
    if (iui_button(ui, &(iui_button_options) {.label = "Prev",
                                              .alignment = IUI_ALIGN_CENTER})) {
        st.selected_char--;
        if (st.selected_char < 0x20)
            st.selected_char = 0x7E;
    }
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "Next",
                                              .alignment = IUI_ALIGN_CENTER})) {
        st.selected_char++;
        if (st.selected_char > 0x7E)
            st.selected_char = 0x20;
    }
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "'%c' 0x%02X L:%d R:%d",
                    st.selected_char >= 32 && st.selected_char <= 126
                        ? (char) st.selected_char
                        : '?',
                    st.selected_char, st.glyph.left, st.glyph.right);
    iui_layout_end(ui);

    /* Row 2: ASCII character grid */
    fe_draw_char_grid(ui, &st);

    /* Row 3: Zoom slider */
    iui_slider(
        ui, &st.zoom, 2.0f, 12.0f, 0.5f,
        &(iui_slider_options) {.start_text = "Zoom", .value_format = "%.1f"});

    /* Row 4: Canvas -- dominant element, fills remaining space */
    float canvas_h = 280.0f;
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = canvas_h})) {
        st.canvas_rect = iui_layout_next(ui, NULL);

        iui_push_clip(ui, st.canvas_rect);
        fe_draw_canvas_bg(ui, &st);
        fe_draw_glyph_path(ui, &st);
        fe_draw_control_points(ui, &st);
        iui_pop_clip(ui);
        iui_layout_end(ui);
    }

    /* Handle mouse and keyboard interaction */
    fe_handle_mouse(ui, &st);
    fe_handle_keys(ui, &st);

    /* Row 5: Compact info bar */
    iui_divider(ui);
    fe_draw_op_list(ui, &st);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "A:%d D:%d  Click=sel  Arrows=move  U=undo",
                    st.glyph.ascent, st.glyph.descent);

    demo_window_end(env);
}

const demo_t demo_font_editor = {
    .id = "font-editor",
    .title = "Font Editor",
    .label = "Font Editor",
    .width = 460,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .draw = font_editor_draw,
};
