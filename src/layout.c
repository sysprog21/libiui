#include "internal.h"

/* Box Container Layout */

/* Resolve main-axis sizes for box children */
static void box_resolve_sizes(float container_main,
                              int count,
                              const iui_sizing_t *sizes,
                              float gap,
                              float *out)
{
    float total_gaps = gap * (float) (count > 1 ? count - 1 : 0);
    float available = fmaxf(0.f, container_main - total_gaps);

    /* Pass 1: resolve FIXED and PERCENT, sum GROW weights */
    float used = 0.f, total_grow = 0.f;
    for (int i = 0; i < count; i++) {
        iui_sizing_t s =
            sizes ? sizes[i] : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
        switch (s.type) {
        case IUI_SIZE_FIXED:
            out[i] = fmaxf(0.f, s.value); /* also NaN */
            used += out[i];
            break;
        case IUI_SIZE_PERCENT:
            out[i] = fmaxf(0.f, available * s.value);
            used += out[i];
            break;
        case IUI_SIZE_GROW:
        default:
            out[i] = -1.f; /* sentinel: resolve in pass 2 */
            total_grow += (s.value > 0.f) ? s.value : 1.f;
            break;
        }
    }

    /* Pass 2: distribute remaining to GROW children */
    float remaining = fmaxf(0.f, available - used);
    for (int i = 0; i < count; i++) {
        if (out[i] >= 0.f)
            continue;
        iui_sizing_t s =
            sizes ? sizes[i] : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
        float weight = (s.value > 0.f) ? s.value : 1.f;
        out[i] = (total_grow > 0.f) ? remaining * weight / total_grow : 0.f;
    }

    /* Pass 3: clamp to min/max, then redistribute surplus/deficit among
     * unclamped GROW siblings. Once a child is frozen at its constraint it
     * stays frozen across iterations (like CSS flexbox freeze semantics).
     * Iterate until no new clamping occurs.
     */
    bool frozen[IUI_MAX_LAYOUT_CHILDREN] = {false};
    for (int iter = 0; iter < count; iter++) {
        float surplus = 0.f; /* space freed by max-clamped children */
        float deficit = 0.f; /* extra space consumed by min-clamped children */
        float grow_pool = 0.f;

        for (int i = 0; i < count; i++) {
            if (frozen[i])
                continue;
            iui_sizing_t s =
                sizes ? sizes[i] : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
            if (s.min > 0.f && out[i] < s.min) {
                deficit += s.min - out[i];
                out[i] = s.min;
                frozen[i] = true;
            }
            if (s.max > 0.f && out[i] > s.max) {
                surplus += out[i] - s.max;
                out[i] = s.max;
                frozen[i] = true;
            }
            if (s.type == IUI_SIZE_GROW && !frozen[i])
                grow_pool += out[i];
        }

        float net = surplus - deficit;
        if (net > 0.001f || net < -0.001f) {
            if (grow_pool > 0.f) {
                /* Distribute proportionally to current sizes */
                for (int i = 0; i < count; i++) {
                    iui_sizing_t s =
                        sizes ? sizes[i]
                              : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
                    if (s.type != IUI_SIZE_GROW || frozen[i])
                        continue;
                    float share = out[i] / grow_pool * net;
                    out[i] = fmaxf(0.f, out[i] + share);
                }
            } else {
                /* All grow children are at zero; distribute by weight */
                float total_w = 0.f;
                for (int i = 0; i < count; i++) {
                    iui_sizing_t s =
                        sizes ? sizes[i]
                              : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
                    if (s.type == IUI_SIZE_GROW && !frozen[i])
                        total_w += (s.value > 0.f) ? s.value : 1.f;
                }
                if (total_w > 0.f) {
                    for (int i = 0; i < count; i++) {
                        iui_sizing_t s =
                            sizes ? sizes[i]
                                  : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
                        if (s.type != IUI_SIZE_GROW || frozen[i])
                            continue;
                        float w = (s.value > 0.f) ? s.value : 1.f;
                        out[i] = fmaxf(0.f, out[i] + w / total_w * net);
                    }
                } else {
                    break; /* no recipients at all */
                }
            }
        } else {
            break; /* stable */
        }
    }
}

/* MD3 spacing tokens */

float iui_spacing_snap(float value)
{
    if (value <= 0.f)
        return 0.f;
    return roundf(value / 4.f) * 4.f;
}

static bool box_begin(iui_context *ctx, const iui_layout_opts_t *config)
{
    if (config->child_count <= 0)
        return false;
    if (config->child_count > IUI_MAX_LAYOUT_CHILDREN) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_LAYOUT_CHILDREN);
        return false;
    }
    if (ctx->box_depth >= IUI_MAX_LAYOUT_DEPTH) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_LAYOUT_DEPTH);
        return false;
    }

    iui_mark(&ctx->marks.box_depth, ctx->box_depth + 1);
    iui_box_entry_t *e = &ctx->box_stack[ctx->box_depth++];
    e->config = (iui_box_config_t) {
        .direction = config->direction,
        .child_count = config->child_count,
        .sizes = config->sizes,
        .cross = config->cross,
        .gap = config->gap,
        .padding = config->padding,
        .align = config->align,
    };
    e->child_index = 0;
    e->saved_layout = ctx->layout;

    /* Snap gap and padding to 4dp grid */
    float gap = iui_spacing_snap(config->gap);
    float pad_l = iui_spacing_snap(config->padding.left);
    float pad_r = iui_spacing_snap(config->padding.right);
    float pad_t = iui_spacing_snap(config->padding.top);
    float pad_b = iui_spacing_snap(config->padding.bottom);

    /* Container bounds from current layout. cross is the cross-axis size: WIDTH
     * for columns, HEIGHT for rows. box_depth was already incremented, so >1
     * means nested.
     */
    float cx = ctx->layout.x;
    float cy = ctx->layout.y;
    float cw, ch;

    if (config->direction == IUI_DIR_COLUMN) {
        /* Column: main=vertical, cross=horizontal (width) */
        cw = (config->cross > 0) ? config->cross : ctx->layout.width;
        ch = (ctx->box_depth > 1 || ctx->in_grid)
                 ? ctx->layout.height
                 : (ctx->current_window->pos.y + ctx->current_window->height -
                    cy - ctx->padding * 2.f);
    } else {
        /* Row: main=horizontal, cross=vertical (height) */
        cw = ctx->layout.width;
        ch = (config->cross > 0) ? config->cross : ctx->layout.height;
    }

    /* Remember the resolved cross-axis size so box_end advances correctly */
    e->resolved_cross = (config->direction == IUI_DIR_COLUMN) ? cw : ch;

    /* Content area after padding */
    e->origin_x = cx + pad_l;
    e->origin_y = cy + pad_t;
    e->content_w = fmaxf(0.f, cw - pad_l - pad_r);
    e->content_h = fmaxf(0.f, ch - pad_t - pad_b);

    /* Determine container main-axis size */
    float container_main =
        (config->direction == IUI_DIR_COLUMN) ? e->content_h : e->content_w;

    /* Resolve child sizes */
    box_resolve_sizes(container_main, config->child_count, config->sizes, gap,
                      e->computed);

    /* Report required width for auto-sizing windows (row direction). Sum
     * guaranteed minimum widths: FIXED values plus min constraints on
     * GROW/PERCENT children that the solver cannot shrink below.
     */
    if (config->direction == IUI_DIR_ROW) {
        float total_min = 0.f;
        for (int i = 0; i < config->child_count; i++) {
            iui_sizing_t s = config->sizes
                                 ? config->sizes[i]
                                 : (iui_sizing_t) {IUI_SIZE_GROW, 1, 0, 0};
            if (s.type == IUI_SIZE_FIXED) {
                float w = s.value;
                if (s.min > 0.f && s.min > w)
                    w = s.min;
                total_min += w;
            } else if (s.min > 0.f) {
                total_min += s.min;
            }
        }
        if (total_min > 0.f) {
            float req =
                total_min + gap * (config->child_count - 1) + pad_l + pad_r;
            iui_require_content_width(ctx, req);
        }
    }

    /* Initialize cursor */
    e->next_pos =
        (config->direction == IUI_DIR_COLUMN) ? e->origin_y : e->origin_x;
    e->config.gap = gap; /* store snapped value */

    return true;
}

static iui_rect_t box_next(iui_context *ctx)
{
    iui_rect_t rect = {0};
    if (ctx->box_depth <= 0)
        return rect;

    iui_box_entry_t *e = &ctx->box_stack[ctx->box_depth - 1];
    if (e->child_index >= e->config.child_count)
        return rect;

    float size = e->computed[e->child_index];
    float cross_total, cross_size, cross_pos;
    bool is_col = (e->config.direction == IUI_DIR_COLUMN);

    if (is_col) {
        cross_total = e->content_w;
        cross_size = cross_total;
        cross_pos = e->origin_x;
    } else {
        cross_total = e->content_h;
        cross_size = cross_total;
        cross_pos = e->origin_y;
    }

    /* Apply cross-axis alignment.
     *
     * In immediate-mode we do not know the child's intrinsic cross size, so
     * START/CENTER/END reduce the cross dimension to the main-axis size (making
     * the slot square-ish) and offset accordingly. Widgets that know their own
     * height can further refine; STRETCH gives the full cross extent.
     */
    switch (e->config.align) {
    case IUI_CROSS_START:
        cross_size = fminf(size, cross_total);
        break;
    case IUI_CROSS_CENTER:
        cross_size = fminf(size, cross_total);
        cross_pos += (cross_total - cross_size) * 0.5f;
        break;
    case IUI_CROSS_END:
        cross_size = fminf(size, cross_total);
        cross_pos += cross_total - cross_size;
        break;
    case IUI_CROSS_STRETCH:
    default:
        break;
    }

    if (is_col) {
        rect = (iui_rect_t) {cross_pos, e->next_pos, cross_size, size};
    } else {
        rect = (iui_rect_t) {e->next_pos, cross_pos, size, cross_size};
    }

    e->next_pos += size + e->config.gap;
    e->child_index++;

    /* Update ctx->layout so widgets can read it */
    ctx->layout = rect;
    return rect;
}

static void box_end(iui_context *ctx)
{
    if (ctx->box_depth <= 0 || !ctx->current_window)
        return;

    iui_box_entry_t *e = &ctx->box_stack[ctx->box_depth - 1];
    ctx->layout = e->saved_layout;

    bool is_col = (e->config.direction == IUI_DIR_COLUMN);
    float pad_t = iui_spacing_snap(e->config.padding.top);
    float pad_b = iui_spacing_snap(e->config.padding.bottom);

    if (is_col) {
        /* origin_y already excludes top padding, so add it back. next_pos
         * includes a trailing gap after the last child; subtract it. If no
         * child was consumed, just advance by padding (no gap to remove).
         */
        float children_h = e->next_pos - e->origin_y;
        if (e->child_index > 0)
            children_h -= e->config.gap;
        float total_h = pad_t + fmaxf(0.f, children_h) + pad_b;
        ctx->layout.y += total_h;
    } else {
        ctx->layout.y += e->resolved_cross + ctx->padding;
    }

    ctx->box_depth--;
}

iui_layout_metrics_t iui_layout_metrics(float width)
{
    if (width < IUI_BREAKPOINT_MEDIUM || isnan(width)) {
        return (iui_layout_metrics_t) {
            .size_class = IUI_SIZE_CLASS_COMPACT,
            .columns = IUI_LAYOUT_COLUMNS_COMPACT,
            .margin = IUI_LAYOUT_MARGIN_COMPACT,
            .gutter = IUI_LAYOUT_GUTTER_COMPACT,
        };
    }
    if (width < IUI_BREAKPOINT_EXPANDED) {
        return (iui_layout_metrics_t) {
            .size_class = IUI_SIZE_CLASS_MEDIUM,
            .columns = IUI_LAYOUT_COLUMNS_MEDIUM,
            .margin = IUI_LAYOUT_MARGIN_MEDIUM,
            .gutter = IUI_LAYOUT_GUTTER_MEDIUM,
        };
    }
    iui_size_class_t size_class = IUI_SIZE_CLASS_EXPANDED;
    if (width >= IUI_BREAKPOINT_XLARGE)
        size_class = IUI_SIZE_CLASS_XLARGE;
    else if (width >= IUI_BREAKPOINT_LARGE)
        size_class = IUI_SIZE_CLASS_LARGE;

    return (iui_layout_metrics_t) {
        .size_class = size_class,
        .columns = IUI_LAYOUT_COLUMNS_EXPANDED,
        .margin = IUI_LAYOUT_MARGIN_EXPANDED,
        .gutter = IUI_LAYOUT_GUTTER_EXPANDED,
    };
}

/* Frame and Window Management */

/* End the window move or resize and the scrollbar drag in progress */
static void end_drag_captures(iui_context *ctx)
{
    ctx->resizing_window = NULL;
    ctx->dragging_window = NULL;
    ctx->scroll_dragging = NULL;
}

void iui_begin_frame(iui_context *ctx, float delta_time)
{
    if (!ctx)
        return;
    ctx->current_window = NULL;
    ctx->status = IUI_OK;
    ctx->status_detail = IUI_DETAIL_NONE;
    /* Store for widget use (e.g., snackbar timer) */
    delta_time = isfinite(delta_time) ? fmaxf(0.f, delta_time) : 0.f;
    ctx->delta_time = delta_time;
    ctx->animation.t =
        fminf(1.f, ctx->animation.t + delta_time / IUI_DURATION_SHORT_4);
    ctx->cursor_blink += fmodf(delta_time, 1.f);
    if (ctx->cursor_blink >= 1.f)
        ctx->cursor_blink -= 1.f;

    /* A negative or NaN step is no time passing: the cast would be undefined
     * and fminf() turns a NaN into the cap
     */
    if (delta_time > 0.f)
        ctx->progress_clock +=
            (uint64_t) (fminf(delta_time, 86400.f) * 4294967296.f);

    /* Age open modal owners and reset their per-click tracking */
    iui_modal_frame_begin(ctx);

    /* MD3 runtime validation checks each frame on its own */
    iui_md3_frame_begin(ctx);

    /* Input layer system: swap double buffers for new frame */
    iui_input_layer_frame_begin(ctx);

    /* Per-frame field tracking: reset registration arrays */
    iui_field_tracking_frame_begin(ctx);

    /* Reset focus tracking and widget IDs for new frame */
    ctx->focus_count = 0;
    ctx->focus_index = -1;
    ctx->focus_seen = false;
    ctx->focus_key_match = 0;
    ctx->focus_key_ambiguous = false;
    ctx->frame_id_count = 0;
    memset(ctx->frame_ids, 0, sizeof(ctx->frame_ids));

    /* Reset app bar state for new frame */
    ctx->appbar_active = false;

    /* A release delivered before this frame's press ends the drag of its own
     * click now, before the new press can start one.
     */
    if (ctx->left_release_first && (ctx->mouse_pressed & IUI_MOUSE_LEFT))
        end_drag_captures(ctx);

    /* Clear focus on mouse click (MD3: focus is keyboard-only) */
    if (ctx->mouse_pressed & IUI_MOUSE_LEFT)
        iui_clear_focus(ctx);

    /* NOTE: scroll_wheel_dx/dy are NOT reset here - they are accumulated from
     * events processed BEFORE iui_begin_frame() and consumed by
     * iui_scroll_begin() during the frame. Reset happens in iui_end_frame().
     */

    /* Reset box layout state for new frame */
    ctx->box_depth = 0;
    ctx->table = NULL;

    /* Reset ink-bounds for new frame */
    iui_ink_bounds_reset(ctx);
}

bool iui_begin_window(iui_context *ctx,
                      const char *name,
                      float x,
                      float y,
                      float width,
                      float height,
                      uint32_t options)
{
    if (!ctx || !name || ctx->current_window)
        return false;
    if (ctx->clip.depth >= IUI_CLIP_STACK_SIZE) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_CLIP_STACK);
        return false;
    }

    uint32_t id = iui_hash_str(name);
    float title_w = iui_get_text_width(ctx, name);
    ctx->window_title_min_width = title_w + ctx->padding * 2.f;

    /* already created? */
    for (uint32_t i = 0; i < ctx->num_windows; ++i) {
        if (ctx->windows[i].id == id) {
            ctx->current_window = &ctx->windows[i];
            break;
        }
    }

    /* not found, create one */
    if (!ctx->current_window) {
        /* Guard: window limit reached */
        if (ctx->num_windows >= IUI_MAX_WINDOWS) {
            iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_WINDOWS);
            return false;
        }

        ctx->current_window = &ctx->windows[ctx->num_windows++];
        *ctx->current_window = (iui_window) {
            .id = id,
            .pos = {.x = x, .y = y},
            .min_width = ctx->window_title_min_width,
            .min_height = ctx->row_height * 2.f,
            .width = width,
            .height = height,
            .options = options,
        };
    }

    iui_window *w = ctx->current_window;

    /* Content of this window is its own input layer, so a window drawn later
     * (on top) blocks this one where it covers it, title bar included.
     */
    if (!iui_push_layer(ctx, &w->layer_id))
        w->layer_id = 0;

    /* Reset content width tracker for this frame */
    ctx->window_content_min_width = 0.f;

    /* Apply auto-sizing from previous frame's measurements */
    if (w->options & IUI_WINDOW_AUTO_WIDTH) {
        if (w->min_width > w->width)
            w->width = w->min_width;
    }
    if (w->options & IUI_WINDOW_AUTO_HEIGHT) {
        if (w->min_height > w->height)
            w->height = w->min_height;
    }

    /* resize. A move or resize grabs the window where it was pressed, so motion
     * delivered with the press already moves it.
     */
    iui_rect_t handle_rect = {
        w->pos.x + w->width - ctx->corner,
        w->pos.y + w->height - ctx->corner,
        ctx->corner,
        ctx->corner,
    };
    if ((w->options & IUI_WINDOW_RESIZABLE) &&
        iui_get_component_state(ctx, handle_rect, false) == IUI_STATE_PRESSED) {
        ctx->resizing_window = w;
        ctx->dragging_offset =
            iui_vec2_sub(iui_vec2_add(w->pos, (iui_vec2) {w->width, w->height}),
                         iui_hit_pos(ctx));
    }

    /* The move or resize ends with the button, or when a modal opens over this
     * window
     */
    if (!iui_drag_held(ctx)) {
        if (ctx->resizing_window == w)
            ctx->resizing_window = NULL;
        if (ctx->dragging_window == w)
            ctx->dragging_window = NULL;
    }

    if (ctx->resizing_window == w) {
        w->width = fmaxf(ctx->mouse_pos.x + ctx->dragging_offset.x - w->pos.x,
                         w->min_width);
        w->height = fmaxf(ctx->mouse_pos.y + ctx->dragging_offset.y - w->pos.y,
                          w->min_height);
    }

    iui_rect_t title_rect = {
        w->pos.x + ctx->padding,
        w->pos.y + ctx->padding,
        w->width - ctx->padding * 2.f,
        ctx->row_height,
    };

    if (!(w->options & IUI_WINDOW_PINNED) && ctx->resizing_window != w &&
        iui_get_component_state(ctx, title_rect, false) == IUI_STATE_PRESSED) {
        ctx->dragging_window = w;
        ctx->dragging_offset = iui_vec2_sub(iui_hit_pos(ctx), w->pos);
    }

    if (ctx->dragging_window == w) {
        w->pos = iui_vec2_sub(ctx->mouse_pos, ctx->dragging_offset);
        title_rect.x = w->pos.x + ctx->padding;
        title_rect.y = w->pos.y + ctx->padding;
    }

    /* Use the updated window bounds for the visible resize handle. */
    handle_rect.x = w->pos.x + w->width - ctx->corner;
    handle_rect.y = w->pos.y + w->height - ctx->corner;

    /* Windows drawn before this one take no input where it covers them. A
     * window drawn as modal content is also part of that modal: a press on its
     * empty background is a click inside, not a dismissal. Only the part an
     * enclosing clip shows counts: what is clipped away covers nothing.
     */
    iui_register_region(
        ctx,
        iui_clip_visible(
            ctx, (iui_rect_t) {w->pos.x, w->pos.y, w->width, w->height}),
        true);

    /* MD3 Card/Dialog: unified surface_container_high background with outline
     */
    iui_emit_box(ctx, (iui_rect_t) {w->pos.x, w->pos.y, w->width, w->height},
                 ctx->corner, ctx->colors.outline_variant);
    iui_emit_box(ctx,
                 (iui_rect_t) {w->pos.x + 1.f, w->pos.y + 1.f, w->width - 2.f,
                               w->height - 2.f},
                 ctx->corner, ctx->colors.surface_container_high);

    ctx->layout = (iui_rect_t) {
        .x = w->pos.x + ctx->padding,
        .y = title_rect.y + title_rect.height + ctx->padding,
        .width = w->width - ctx->padding * 2.f,
        .height = ctx->row_height,
    };

    ctx->layout.x += ctx->padding;
    ctx->layout.width -= 2.f * ctx->padding;

    /* MD3: Title uses on_surface (headline style), centered */
    iui_internal_draw_text_w(
        ctx, title_rect.x + title_rect.width * .5f - title_w * .5f,
        title_rect.y, name, title_w, ctx->colors.on_surface);

    /* draw resize handle */
    if (w->options & IUI_WINDOW_RESIZABLE)
        iui_emit_box(ctx, handle_rect, 0.f, ctx->colors.outline_variant);

    /* Push window content clip so nested clips (scroll, banners) intersect with
     * window bounds instead of escaping when depth == 0.
     */
    iui_rect_t win_clip = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = w->pos.y + w->height - ctx->padding - ctx->layout.y,
    };
    if (!iui_push_clip(ctx, win_clip)) {
        iui_remove_layer(ctx, w->layer_id);
        ctx->current_window = NULL;
        return false;
    }
    ctx->window_clip_depth = ctx->clip.depth;
    return true;
}

void iui_newline(iui_context *ctx)
{
    if (!ctx || !ctx->current_window)
        return;
    ctx->layout.y += ctx->row_height;
    if (ctx->active_scroll) {
        /* Preserve scroll-constrained width (view_w - scrollbar) and reset x to
         * the scroll-offset-adjusted left boundary.
         */
        ctx->layout.x =
            ctx->scroll_content_start_x - ctx->active_scroll->scroll_x;
    } else {
        ctx->layout.x = ctx->current_window->pos.x + ctx->padding * 2.f;
        ctx->layout.width = ctx->current_window->width - ctx->padding * 4.f;
    }
}

/* Grid Layout */

static bool grid_begin(iui_context *ctx, const iui_layout_opts_t *opts)
{
    int cols = opts->cols;
    float cell_w = opts->cell_w, cell_h = opts->cell_h, pad = opts->pad;
    if (cols <= 0)
        return false;

    /* Report required width for auto-sizing windows */
    float required_width = (float) cols * cell_w + (float) (cols - 1) * pad;
    iui_require_content_width(ctx, required_width);

    /* Skip check for AUTO_SIZE windows: they legitimately start undersized and
     * grow to fit after the first frame via iui_require_content_width.
     */
    if (!(ctx->current_window->options & IUI_WINDOW_AUTO_SIZE) &&
        !(required_width <= ctx->layout.width + 0.5f)) { /* also NaN */
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_GRID_WIDTH);
        return false;
    }

    ctx->in_grid = true;
    ctx->grid = (iui_grid_state) {
        .cols = cols,
        .cell_w = cell_w,
        .cell_h = cell_h,
        .pad = pad,
        .start_x = ctx->layout.x,
        .start_y = ctx->layout.y,
        .current_col = 0,
        .saved_layout = ctx->layout,
        .saved_row_height = ctx->row_height,
        .cell_draws = ctx->draw_count,
        .box_level = ctx->box_depth,
    };
    ctx->layout.width = cell_w;
    ctx->layout.height = cell_h;
    ctx->row_height = cell_h;
    return true;
}

static iui_rect_t grid_next(iui_context *ctx)
{
    ctx->grid.current_col++;
    if (ctx->grid.current_col >= ctx->grid.cols) {
        ctx->grid.current_col = 0;
        ctx->grid.start_y += ctx->grid.cell_h + ctx->grid.pad;
    }
    ctx->grid.cell_draws = ctx->draw_count;
    ctx->layout.x = ctx->grid.start_x +
                    ctx->grid.current_col * (ctx->grid.cell_w + ctx->grid.pad);
    ctx->layout.y = ctx->grid.start_y;
    ctx->layout.width = ctx->grid.cell_w;
    ctx->layout.height = ctx->grid.cell_h;
    return ctx->layout;
}

static void grid_end(iui_context *ctx)
{
    if (!ctx->current_window)
        return;

    ctx->in_grid = false;

    /* Restore saved layout and advance past the grid. A row that the last
     * iui_layout_next() started, after the cell that filled the row before it,
     * takes no space while nothing was drawn in its first cell: the grid is
     * back in column 0 below its first row. (With rows of no height, skipping
     * that row or not ends at the same y.)
     */
    bool empty_row = ctx->grid.current_col == 0 &&
                     ctx->grid.start_y != ctx->grid.saved_layout.y &&
                     ctx->draw_count == ctx->grid.cell_draws;
    ctx->layout = ctx->grid.saved_layout;
    ctx->layout.y = ctx->grid.start_y;
    if (!empty_row)
        ctx->layout.y += ctx->grid.cell_h + ctx->grid.pad;
    ctx->row_height = ctx->grid.saved_row_height;
}


/* Data Table
 *
 * Reference: https://m3.material.io/components/data-tables
 *
 * The caller's iui_table_state enables:
 * - Multiple tables rendered simultaneously
 * - Thread-safe rendering (each thread uses its own state)
 */

static bool table_open(iui_context *ctx, const iui_layout_opts_t *opts)
{
    iui_table_state *state = opts->table;
    int cols = opts->cols;
    const float *widths = opts->widths;
    if (!state || cols <= 0 || !widths)
        return false;
    if (cols > IUI_MAX_TABLE_COLS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_TABLE_COLS);
        return false;
    }

    state->cols = cols;
    state->start_x = ctx->layout.x;
    state->row_y = ctx->layout.y;
    state->current_col = 0;
    state->row_index = -1;
    state->in_header = opts->header;

    /* Compute column widths (similar to flex layout) */
    float total_fixed = 0.f, total_flex = 0.f;
    int zero_count = 0;
    for (int i = 0; i < cols; i++) {
        if (widths[i] > 0)
            total_fixed += widths[i];
        else if (widths[i] < 0)
            total_flex += -widths[i];
        else
            zero_count++;
    }

    float available = ctx->layout.width - total_fixed;
    if (available < 0)
        available = 0;

    float flex_unit = (total_flex > 0) ? available / total_flex : 0.f;
    /* Zero-width columns share remaining space equally if no flex cols */
    float zero_width = 0.f;
    if (zero_count > 0 && total_flex == 0.f && available > 0)
        zero_width = available / zero_count;

    for (int i = 0; i < cols; i++) {
        if (widths[i] > 0)
            state->widths[i] = widths[i];
        else if (widths[i] < 0)
            state->widths[i] = -widths[i] * flex_unit;
        else
            state->widths[i] = zero_width; /* share remaining space */
    }

    state->current_x = state->start_x;
    return true;
}

/* Divider across the table whose bottom edge is the current row_y */
static void table_draw_divider(iui_context *ctx, const iui_table_state *state)
{
    iui_emit_box(
        ctx,
        (iui_rect_t) {state->start_x, state->row_y - IUI_TABLE_DIVIDER_HEIGHT,
                      ctx->layout.width, IUI_TABLE_DIVIDER_HEIGHT},
        0.f, ctx->colors.outline_variant);
}

/* Move below a finished row and start the next one at the first column */
static void table_end_row(iui_context *ctx,
                          iui_table_state *state,
                          float height)
{
    state->row_y += height;
    table_draw_divider(ctx, state);
    state->current_col = 0;
    state->current_x = state->start_x;
}

static iui_rect_t table_cell(iui_context *ctx, const char *text, va_list args)
{
    iui_table_state *state = ctx->table;
    if (!text)
        return (iui_rect_t) {0};

    /* Format text with error handling */
    ctx->string_buffer[0] = '\0'; /* Initialize buffer before formatting */
#ifdef CONFIG_FEATURE_PRINTF
    int written =
        vsnprintf(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, text, args);
    if (written < 0) {
        ctx->string_buffer[0] = '\0'; /* vsnprintf error, use empty string */
        return (iui_rect_t) {0};
    }
#else
    size_t written =
        iui_vformat(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, text, args);
#endif
    if (written >= IUI_STRING_BUFFER_SIZE) {
        ctx->string_buffer[IUI_STRING_BUFFER_SIZE - 1] = '\0';
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_STRING_BUFFER);
    }

    bool header = state->in_header;
    float width = state->widths[state->current_col];
    float height = header ? IUI_TABLE_HEADER_HEIGHT : IUI_TABLE_ROW_HEIGHT;
    if (!header && state->current_col == 0)
        state->row_index++;

    iui_rect_t cell_rect = {state->current_x, state->row_y, width, height};
    if (header) {
        /* Header cell background */
        iui_emit_box(ctx, cell_rect, 0.f, ctx->colors.surface_container);
    } else if (state->row_index % 2 == 1) {
        /* Alternate row background for zebra striping */
        iui_emit_box(ctx, cell_rect, 0.f, ctx->colors.surface_container_low);
    }

    float text_x = state->current_x + IUI_TABLE_CELL_PADDING;
    float text_y = state->row_y + (height - iui_text_line_height(ctx)) * 0.5f;
    iui_internal_draw_text(
        ctx, text_x, text_y, ctx->string_buffer,
        header ? ctx->colors.on_surface_variant : ctx->colors.on_surface);

    state->current_x += width;
    state->current_col++;
    if (state->current_col >= state->cols) {
        table_end_row(ctx, state, height);
        state->in_header = false;
    }
    return cell_rect;
}

static void table_close(iui_context *ctx)
{
    iui_table_state *state = ctx->table;

    /* A row left partly filled still takes its height */
    if (state->current_col > 0)
        table_end_row(
            ctx, state,
            state->in_header ? IUI_TABLE_HEADER_HEIGHT : IUI_TABLE_ROW_HEIGHT);

    /* Update layout position to after table */
    ctx->layout.y = state->row_y + ctx->padding;
}

/* Kind of the innermost open layout: a grid or a table opened at the current
 * box depth is inside every open box, and a box opened after either is inside
 * it. A grid and a table are never open together.
 */
typedef enum { LAYOUT_NONE, LAYOUT_BOX, LAYOUT_GRID, LAYOUT_TABLE } layout_open;

static layout_open layout_innermost(const iui_context *ctx)
{
    if (ctx->in_grid && ctx->grid.box_level == ctx->box_depth)
        return LAYOUT_GRID;
    if (ctx->table && ctx->table_level == ctx->box_depth)
        return LAYOUT_TABLE;
    return ctx->box_depth > 0 ? LAYOUT_BOX : LAYOUT_NONE;
}

/* A grid and a table are never open together, nor two of a kind: a begin of
 * either while one is open is misuse, reported
 */
static bool layout_nested(iui_context *ctx)
{
    if (!ctx->in_grid && !ctx->table)
        return false;
    iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_NESTED_LAYOUT);
    return true;
}

bool iui_layout_begin(iui_context *ctx, const iui_layout_opts_t *opts)
{
    if (!ctx || !ctx->current_window || !opts)
        return false;
    switch (opts->kind) {
    case IUI_LAYOUT_BOX:
        return box_begin(ctx, opts);
    case IUI_LAYOUT_GRID:
        return !layout_nested(ctx) && grid_begin(ctx, opts);
    case IUI_LAYOUT_TABLE:
        if (layout_nested(ctx))
            return false;
        if (!table_open(ctx, opts))
            return false;
        ctx->table = opts->table;
        ctx->table_level = ctx->box_depth;
        return true;
    }
    return false;
}

iui_rect_t iui_layout_next(iui_context *ctx, const char *text, ...)
{
    iui_rect_t rect = {0};
    if (!ctx)
        return rect;
    switch (layout_innermost(ctx)) {
    case LAYOUT_BOX:
        return box_next(ctx);
    case LAYOUT_GRID:
        return grid_next(ctx);
    case LAYOUT_TABLE: {
        va_list args;
        va_start(args, text);
        rect = table_cell(ctx, text, args);
        va_end(args);
        break;
    }
    case LAYOUT_NONE:
        break;
    }
    return rect;
}

void iui_layout_end(iui_context *ctx)
{
    if (!ctx)
        return;
    switch (layout_innermost(ctx)) {
    case LAYOUT_BOX:
        box_end(ctx);
        break;
    case LAYOUT_GRID:
        grid_end(ctx);
        break;
    case LAYOUT_TABLE:
        table_close(ctx);
        ctx->table = NULL;
        break;
    case LAYOUT_NONE:
        break;
    }
}

iui_rect_t iui_get_layout_rect(const iui_context *ctx)
{
    return ctx ? ctx->layout : (iui_rect_t) {0, 0, 0, 0};
}

iui_rect_t iui_get_window_rect(const iui_context *ctx)
{
    if (!ctx || !ctx->current_window)
        return (iui_rect_t) {0, 0, 0, 0};
    return (iui_rect_t) {ctx->current_window->pos.x, ctx->current_window->pos.y,
                         ctx->current_window->width,
                         ctx->current_window->height};
}

float iui_get_remaining_height(const iui_context *ctx)
{
    if (!ctx || !ctx->current_window || ctx->clip.depth == 0)
        return 0.f;
    const iui_rect_t *win_clip = &ctx->clip.stack[ctx->window_clip_depth - 1];
    float clip_bottom = win_clip->y + win_clip->height;
    float remaining = clip_bottom - ctx->layout.y;
    return remaining > 0.f ? remaining : 0.f;
}

void iui_require_content_width(iui_context *ctx, float width)
{
    if (!ctx || !ctx->current_window)
        return;
    if (width > ctx->window_content_min_width)
        ctx->window_content_min_width = width;
}

/* Window and Frame Finalization */

void iui_end_window(iui_context *ctx)
{
    if (!ctx || !ctx->current_window)
        return;

    ctx->current_window->min_height =
        ctx->layout.y - ctx->current_window->pos.y + ctx->row_height * 2.f;

    /* Update min_width for auto-sizing windows */
    if (ctx->current_window->options &
        (IUI_WINDOW_AUTO_WIDTH | IUI_WINDOW_AUTO_HEIGHT)) {
        float content_min_width =
            ctx->window_content_min_width + ctx->padding * 4.f;
        ctx->current_window->min_width =
            fmaxf(ctx->window_title_min_width, content_min_width);
    }
    ctx->window_content_min_width = 0.f;

    /* Preserve any enclosing clip while discarding unbalanced child clips. */
    if (ctx->active_scroll)
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_SCROLL);
    if (ctx->clip.depth != ctx->window_clip_depth)
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
    iui_layer_state_t *in = &ctx->input_layer;
    int layer = ctx->current_window->layer_id;
    if (layer > 0 && (in->layer_depth == 0 ||
                      in->layer_stack[in->layer_depth - 1].id != layer)) {
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_LAYER);
        /* Drop the layers leaked above the window's own */
        for (int i = in->layer_depth - 1; i >= 0; i--) {
            if (in->layer_stack[i].id == layer) {
                in->layer_depth = i + 1;
                break;
            }
        }
    }
    ctx->active_scroll = NULL;
    ctx->clip.depth = ctx->window_clip_depth;
    ctx->window_clip_depth = 0;
    iui_remove_layer(ctx, ctx->current_window->layer_id);
    ctx->current_window = NULL;
    iui_pop_clip(ctx);

    /* Reset layout modes to prevent state leaking between windows */
    if (ctx->in_grid) {
        ctx->row_height = ctx->grid.saved_row_height;
        ctx->in_grid = false;
    }
    ctx->box_depth = 0;
    ctx->table = NULL;
}

void iui_end_frame(iui_context *ctx)
{
    if (!ctx)
        return;

    /* Close any unclosed window to prevent state corruption */
    if (ctx->current_window)
        iui_end_window(ctx);

    if (ctx->animation.t >= 1.f)
        ctx->animation = (iui_animation) {.t = 1.f};

    /* The release ends the drag, unless a press after it holds the button
     * again: that one ended at the frame start, and the drag started since
     * belongs to the new press.
     */
    if ((ctx->mouse_released & IUI_MOUSE_LEFT) &&
        !(ctx->mouse_held & IUI_MOUSE_LEFT))
        end_drag_captures(ctx);

    ctx->id_stack_index = 0;

    /* Process keyboard focus navigation (Tab/Shift+Tab) */
    iui_process_focus_navigation(ctx);

    /* Clear stale field state for widgets not rendered this frame */
    iui_field_tracking_frame_end(ctx);

    /* Release modal owners not drawn this frame (needs this frame's edges) */
    iui_modal_frame_end(ctx);

    /* Reset per-frame input edges (event.c) */
    iui_input_frame_end(ctx);

    /* Reset scroll state for next frame */
    ctx->scroll_wheel_dx = 0;
    ctx->scroll_wheel_dy = 0;
    ctx->active_scroll = NULL;

    /* Each begin_window/end_window pair must balance its clip push/pop. */
    if (ctx->clip.depth != 0) {
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);

        /* Release recovery: reset both logical and renderer clip state so the
         * next frame starts clean rather than with stale clipping applied.
         */
        ctx->clip.depth = 0;
        iui_apply_clip(ctx);
    }

    /* A surface left open would refuse every later one */
    ctx->surface.active = false;

    /* Every surface must remove the input layer it pushed. A leaked layer would
     * make its stale ID current for all later content.
     */
    if (ctx->input_layer.layer_depth != 0) {
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_LAYER);
        ctx->input_layer.layer_depth = 0;
    }

    /* Decay text cache hit counts (amortized) */
    iui_text_cache_frame_end(ctx);

    /* Last, after the final clip call: a buffering renderer reports here what
     * it had to drop this frame
     */
    if (ctx->renderer_overflowed &&
        ctx->renderer_overflowed(ctx->renderer.user))
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_COMMAND_BUFFER);
}
