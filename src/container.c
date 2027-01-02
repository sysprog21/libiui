#include "internal.h"

/* Card container */

void iui_card_begin(iui_context *ctx,
                    float x,
                    float y,
                    float w,
                    float h,
                    iui_card_style_t style)
{
    if (!ctx || !ctx->current_window)
        return;

    iui_rect_t card_rect = {.x = x, .y = y, .width = w, .height = h};

    uint32_t bg_color, border_color = 0;
    float border_width = 0.f;
    iui_elevation_t elevation = IUI_ELEVATION_0;

    switch (style) {
    case IUI_CARD_ELEVATED:
        /* MD3: Elevated cards use surface_container_low with shadow */
        bg_color = ctx->colors.surface_container_low;
        elevation = IUI_ELEVATION_1; /* Subtle shadow for cards */
        break;
    case IUI_CARD_FILLED:
        /* Filled cards use surface_container_highest background (no shadow) */
        bg_color = ctx->colors.surface_container_highest;
        break;
    case IUI_CARD_OUTLINED:
        /* Outlined cards use surface with outline border */
        bg_color = ctx->colors.surface;
        border_color = ctx->colors.outline;
        border_width = 1.f;
        break;
    default:
        /* Default to elevated style */
        bg_color = ctx->colors.surface_container_low;
        elevation = IUI_ELEVATION_1;
        break;
    }

    /* Draw card with elevation (shadow + box) */
    iui_draw_elevated_box(ctx, card_rect, ctx->corner, elevation, bg_color);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_CARD, card_rect, ctx->corner);

    /* Draw border if specified */
    if (border_width > 0.f)
        iui_draw_round_outline(ctx, card_rect, ctx->corner, border_width,
                               border_color, bg_color);

    /* Lay out the card content inside its padding. Cards are placed absolutely,
     * so the caller's layout is not restored afterwards.
     */
    ctx->layout = (iui_rect_t) {
        .x = card_rect.x + ctx->padding,
        .y = card_rect.y + ctx->padding,
        .width = card_rect.width - 2 * ctx->padding,
        .height = card_rect.height - 2 * ctx->padding,
    };
}

/* Progress indicators */

/* Position in [0, 1) within the current cycle of @period seconds, to 24 bits */
static float progress_phase(const iui_context *ctx, float period)
{
    /* The clock counts 2^-32 s ticks; a period past 2^31 s is not a cycle */
    if (!(period > 0.f) || period > 2147483648.f)
        return 0.f;
    uint64_t ticks = (uint64_t) (period * 4294967296.f);
    if (!ticks)
        return 0.f;

    /* The 24 leading bits of (clock mod ticks) / ticks, by long division: the
     * remainder stays below ticks <= 2^63, so doubling it cannot overflow
     */
    uint64_t rem = ctx->progress_clock % ticks;
    uint32_t bits = 0;
    for (int i = 0; i < 24; i++) {
        rem <<= 1;
        bits <<= 1;
        if (rem >= ticks) {
            rem -= ticks;
            bits |= 1u;
        }
    }
    return (float) bits * (1.f / 16777216.f);
}

void iui_progress_linear(iui_context *ctx,
                         float value,
                         float max,
                         bool indeterminate)
{
    if (!ctx || !ctx->current_window || max <= 0)
        return;

    /* Define progress bar dimensions */
    iui_rect_t bar_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y + ctx->layout.height * 0.5f -
             2, /* Center vertically */
        .width = ctx->layout.width,
        .height = 4, /* Standard height for progress bar */
    };

    /* Draw background track */
    iui_emit_box(ctx, bar_rect,
                 bar_rect.height * 0.5f, /* Pill-shaped corners */
                 ctx->colors.surface_container);

    /* Draw progress indicator */
    float progress_ratio = clamp_float(0.f, 1.f, value / max);
    float filled_width = bar_rect.width * progress_ratio;

    if (indeterminate) {
        /* Indeterminate: a bar 30% of the track wide sweeps from fully left of
         * the track to fully right of it once per period, on its own clock
         */
        float bar_width = bar_rect.width * 0.3f;
        float phase = progress_phase(ctx, IUI_PROGRESS_LINEAR_PERIOD);
        float anim_x =
            bar_rect.x - bar_width + phase * (bar_rect.width + bar_width);

        /* Draw indeterminate progress bar */
        if (anim_x < bar_rect.x + bar_rect.width &&
            anim_x + bar_width > bar_rect.x) {
            float draw_x = fmaxf(anim_x, bar_rect.x);
            float draw_width =
                fminf(anim_x + bar_width, bar_rect.x + bar_rect.width) - draw_x;
            iui_emit_box(
                ctx,
                (iui_rect_t) {draw_x, bar_rect.y, draw_width, bar_rect.height},
                bar_rect.height * 0.5f, ctx->colors.primary);
        }
    } else {
        /* Draw determinate progress */
        if (filled_width > 0) {
            iui_emit_box(ctx,
                         (iui_rect_t) {bar_rect.x, bar_rect.y, filled_width,
                                       bar_rect.height},
                         bar_rect.height * 0.5f, /* Pill-shaped corners */
                         ctx->colors.primary);
        }
    }

    /* Advance layout for next element */
    iui_newline(ctx);
}

void iui_progress_circular(iui_context *ctx,
                           float value,
                           float max,
                           float size,
                           bool indeterminate)
{
    if (!ctx || !ctx->current_window || max <= 0 ||
        !iui_has_vector_primitives(ctx))
        return;

    /* Calculate center position */
    float center_x = ctx->layout.x + ctx->layout.width * 0.5f;
    float center_y = ctx->layout.y + size * 0.5f;
    float radius = size * 0.5f - 2; /* Account for stroke width */

    /* Too small to hold the 2dp stroke: keep the space, draw nothing */
    if (!(radius > 0.f)) {
        ctx->layout.y += size > 0.f ? size : 0.f;
        return;
    }

    /* Draw background circle (track) */
    iui_draw_circle(ctx, center_x, center_y, radius, 0, /* No fill */
                    iui_state_layer(ctx->colors.surface_container, 0xFF), 1.f);

    /* Draw progress arc */
    float progress_ratio = clamp_float(0.f, 1.f, value / max);
    float start_angle = 0.f, end_angle;

    if (indeterminate) {
        /* A fixed-length arc rotating once per period, on its own clock */
        start_angle =
            progress_phase(ctx, IUI_PROGRESS_CIRCULAR_PERIOD) * 2.f * IUI_PI;
        end_angle = start_angle + 1.5f;
    } else {
        /* For determinate state, go from 0 to calculated angle */
        end_angle = progress_ratio * 2.f * IUI_PI;
    }

    if (end_angle > start_angle) {
        iui_draw_arc(ctx, center_x, center_y, radius, start_angle, end_angle,
                     2.f, ctx->colors.primary);
    }

    /* Advance layout by the size of the circular indicator */
    ctx->layout.y += size;
}

/* MD3 snackbar: 48dp height, 344-672dp width, uses inverse colors for contrast
 */

/* Snackbar */

void ov_snackbar_open(iui_snackbar_state *snackbar,
                      const char *message,
                      float duration,
                      const char *action_label)
{
    if (!snackbar)
        return;
    snackbar->message = message;
    snackbar->action_label = action_label;
    snackbar->duration = duration;
    snackbar->timer = duration;
    snackbar->open = true;
}

void ov_snackbar_close(iui_snackbar_state *snackbar)
{
    if (!snackbar)
        return;
    snackbar->open = false;
    snackbar->timer = 0.f;
}

bool ov_snackbar_begin(iui_context *ctx,
                       iui_snackbar_state *snackbar,
                       float screen_width,
                       float screen_height)
{
    if (!ctx || !snackbar || !snackbar->open || !snackbar->message)
        return false;

    /* Handle auto-dismiss timer (duration > 0 means timed, 0 = persistent) */
    if (snackbar->duration > 0.f) {
        snackbar->timer -= ctx->delta_time;
        if (snackbar->timer <= 0.f) {
            ov_snackbar_close(snackbar);
            return false;
        }
    }

    bool action_clicked = false;

    /* MD3 snackbar dimensions (scaled for typical font height) */
    const float min_width = 280.f, max_width = 540.f; /* From 344/672dp */
    const float snackbar_height = 48.f;
    const float corner_radius = 4.f;
    const float padding_h = ctx->spacing.md;      /* 16dp horizontal padding */
    const float margin_bottom = ctx->spacing.md;  /* 16dp bottom margin */
    const float action_padding = ctx->spacing.xs; /* 8dp action padding */

    /* Calculate text width to size snackbar appropriately */
    float message_width = iui_get_text_width(ctx, snackbar->message);
    float action_width = 0.f;
    if (snackbar->action_label) {
        action_width = iui_get_text_width(ctx, snackbar->action_label) +
                       action_padding * 2.f;
    }

    /* Calculate snackbar width */
    float content_width = message_width + padding_h * 2.f;
    if (snackbar->action_label)
        content_width += action_width + padding_h;
    float snackbar_width = fminf(max_width, fmaxf(min_width, content_width));

    /* Position at bottom center of screen */
    float snackbar_x = (screen_width - snackbar_width) * 0.5f,
          snackbar_y = screen_height - snackbar_height - margin_bottom;

    /* Draw snackbar background using inverse colors for contrast */
    iui_rect_t bar_rect = {snackbar_x, snackbar_y, snackbar_width,
                           snackbar_height};
    iui_emit_box(ctx, bar_rect, corner_radius, ctx->colors.inverse_surface);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_SNACKBAR, bar_rect, corner_radius);

    /* Draw message text */
    float text_y = snackbar_y + (snackbar_height - ctx->font_height) * 0.5f;
    iui_internal_draw_text_w(ctx, snackbar_x + padding_h, text_y,
                             snackbar->message, message_width,
                             ctx->colors.inverse_on_surface);

    /* Draw action button if present */
    if (snackbar->action_label) {
        float action_x = snackbar_x + snackbar_width - action_width - padding_h;
        iui_rect_t action_rect = {
            .x = action_x,
            .y = snackbar_y +
                 (snackbar_height - ctx->font_height - action_padding * 2.f) *
                     0.5f,
            .width = action_width,
            .height = ctx->font_height + action_padding * 2.f,
        };

        /* Check for hover/press on action button */
        iui_state_t action_state;
        bool released = iui_release_action(ctx, action_rect, &action_state);

        /* Draw hover state layer */
        iui_draw_hover_layer(ctx, action_rect, corner_radius,
                             ctx->colors.inverse_primary, action_state);

        /* Draw action text */
        float action_text_x = action_x + action_padding;
        float action_text_y =
            snackbar_y + (snackbar_height - ctx->font_height) * 0.5f;
        iui_internal_draw_text(ctx, action_text_x, action_text_y,
                               snackbar->action_label,
                               ctx->colors.inverse_primary);

        /* Handle action click */
        if (released) {
            action_clicked = true;
            ov_snackbar_close(snackbar);
        }
    }

    return action_clicked;
}

/* Scrollable container: uses clip stack for masking and layout offset for
 * scrolling
 */

iui_rect_t iui_scroll_begin(iui_context *ctx,
                            iui_scroll_state *state,
                            float view_w,
                            float view_h)
{
    iui_rect_t viewport = {0, 0, 0, 0};
    if (!ctx || !state)
        return viewport;

    /* Resolve auto-sizing: 0 or negative means "layout width/height + offset".
     * 0.0f = fill available, -N.0f = fill minus N pixels (e.g. sibling gap).
     */
    if (view_w <= 0.0f)
        view_w = fmaxf(0.0f, ctx->layout.width + view_w);
    if (view_h <= 0.0f)
        view_h = fmaxf(0.0f, ctx->layout.height + view_h);

    /* Caller errors: report and leave the state as it is */
    if (ctx->active_scroll) {
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_NESTED_SCROLL);
        return viewport;
    }
    if (!(view_w <= ctx->layout.width + 0.5f)) { /* also rejects NaN */
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_SCROLL_WIDTH);
        return viewport;
    }

    viewport.x = ctx->layout.x;
    viewport.y = ctx->layout.y;
    viewport.width = view_w;
    viewport.height = view_h;

    ctx->scroll_viewport = viewport;
    ctx->active_scroll = state;

    /* Save layout origin for restoration in iui_scroll_end */
    ctx->scroll_content_start_x = ctx->layout.x;
    ctx->scroll_content_start_y = ctx->layout.y;
    ctx->scroll_content_start_width = ctx->layout.width;

    /* Unconditionally reserve scrollbar space to avoid a one-frame width pop
     * when content first exceeds view_h.
     */
    ctx->layout.width = fmaxf(0.f, view_w - IUI_SCROLLBAR_W);

    /* Clamp scroll to valid range (content size from previous frame) */
    float max_scroll_x = fmaxf(0.f, state->content_w - view_w);
    float max_scroll_y = fmaxf(0.f, state->content_h - view_h);
    state->scroll_x = clamp_float(0.f, max_scroll_x, state->scroll_x);
    state->scroll_y = clamp_float(0.f, max_scroll_y, state->scroll_y);

    /* Apply scroll wheel input if mouse is within viewport */
    if (iui_wheel_in(ctx, viewport)) {
        state->scroll_x -= ctx->scroll_wheel_dx;
        state->scroll_y -= ctx->scroll_wheel_dy;
        state->scroll_x = clamp_float(0.f, max_scroll_x, state->scroll_x);
        state->scroll_y = clamp_float(0.f, max_scroll_y, state->scroll_y);
        /* Consume delta to prevent overlapping scroll regions from reusing */
        ctx->scroll_wheel_dx = 0;
        ctx->scroll_wheel_dy = 0;
    }

    /* Push clip rect for viewport; rollback on overflow */
    if (!iui_push_clip(ctx, viewport)) {
        ctx->layout.width = ctx->scroll_content_start_width;
        ctx->active_scroll = NULL;
        return (iui_rect_t) {0, 0, 0, 0};
    }

    /* Offset layout by scroll position (content moves opposite to scroll) */
    ctx->layout.x -= state->scroll_x;
    ctx->layout.y -= state->scroll_y;

    return viewport;
}

/* Scroll Container */

bool iui_scroll_end(iui_context *ctx, iui_scroll_state *state)
{
    if (!ctx || !state)
        return false;

    /* Guard against calls when iui_scroll_begin failed (returned empty rect).
     * On failure, active_scroll is NULL; proceeding would pop an unrelated clip
     * and corrupt the stack.
     */
    if (ctx->active_scroll != state)
        return false;

    /* Measure content size (assumes vertical-only content flow) */
    float content_height =
        (ctx->layout.y + state->scroll_y) - ctx->scroll_content_start_y;
    float content_width =
        (ctx->layout.x + state->scroll_x) - ctx->scroll_content_start_x;

    state->content_h = fmaxf(content_height, 0.f);
    state->content_w = fmaxf(content_width, ctx->scroll_viewport.width);

    /* Restore layout to after the viewport */
    ctx->layout.x = ctx->scroll_content_start_x;
    ctx->layout.width = ctx->scroll_content_start_width;
    ctx->layout.y = ctx->scroll_content_start_y + ctx->scroll_viewport.height +
                    ctx->padding;

    ctx->active_scroll = NULL;

    bool scrollable_x = state->content_w > ctx->scroll_viewport.width;
    bool scrollable_y = state->content_h > ctx->scroll_viewport.height;

    /* Release drag if scrollbar disappears (content shrunk), on the release, or
     * when a modal opens over the region
     */
    if (ctx->scroll_dragging == state &&
        (!scrollable_y || (ctx->mouse_released & IUI_MOUSE_LEFT) ||
         !iui_drag_held(ctx)))
        ctx->scroll_dragging = NULL;

    if (scrollable_y) {
        float scrollbar_width = IUI_SCROLLBAR_W;
        float track_height = ctx->scroll_viewport.height;
        /* At least 20px, but never taller than a short track */
        float thumb_height = fminf(
            track_height,
            fmaxf(20.f, track_height *
                            (ctx->scroll_viewport.height / state->content_h)));
        float thumb_y_range = track_height - thumb_height;
        float max_scroll = state->content_h - ctx->scroll_viewport.height;
        float scroll_ratio =
            (max_scroll > 0.f) ? state->scroll_y / max_scroll : 0.f;
        float thumb_y = ctx->scroll_viewport.y + thumb_y_range * scroll_ratio;

        iui_rect_t track_rect = {
            .x = ctx->scroll_viewport.x + ctx->scroll_viewport.width -
                 scrollbar_width,
            .y = ctx->scroll_viewport.y,
            .width = scrollbar_width,
            .height = track_height,
        };

        iui_rect_t thumb_rect = {
            .x = track_rect.x,
            .y = thumb_y,
            .width = scrollbar_width,
            .height = thumb_height,
        };

        bool is_dragging = (ctx->scroll_dragging == state);

        /* Left mouse button starts drag. A thumb filling a short track has no
         * travel: dragging it could only map to the top, so it does not start a
         * drag.
         */
        bool pressed = iui_get_component_state(ctx, thumb_rect, false) ==
                       IUI_STATE_PRESSED;
        if (pressed && thumb_y_range > 0.f) {
            ctx->scroll_dragging = state;
            ctx->scroll_drag_offset = iui_hit_pos(ctx).y - thumb_rect.y;
            is_dragging = true;
        }

        if (is_dragging && thumb_y_range > 0.f) {
            float new_thumb_y = ctx->mouse_pos.y - ctx->scroll_drag_offset;
            new_thumb_y = clamp_float(
                track_rect.y, track_rect.y + thumb_y_range, new_thumb_y);
            float new_ratio = (new_thumb_y - track_rect.y) / thumb_y_range;
            state->scroll_y = new_ratio * max_scroll;
            thumb_y = new_thumb_y;
            thumb_rect.y = thumb_y;
        }

        iui_emit_box(ctx, track_rect, scrollbar_width * 0.5f,
                     ctx->colors.surface_container_high);

        uint32_t thumb_color = ctx->colors.outline;
        if (is_dragging) {
            thumb_color = ctx->colors.primary;
        } else if (iui_pointer_in(ctx, thumb_rect)) {
            thumb_color = ctx->colors.on_surface_variant;
        }
        iui_emit_box(ctx, thumb_rect, scrollbar_width * 0.5f, thumb_color);
    }

    /* Pop after scrollbar draw so the thumb stays bounded by the viewport */
    iui_pop_clip(ctx);

    return scrollable_x || scrollable_y;
}

void iui_scroll_by(iui_scroll_state *state, float dx, float dy)
{
    if (!state)
        return;
    state->scroll_x += dx;
    state->scroll_y += dy;
    /* Clamping is deferred to iui_scroll_begin when viewport size is known */
}

void iui_scroll_to(iui_scroll_state *state, float x, float y)
{
    if (!state)
        return;
    state->scroll_x = x;
    state->scroll_y = y;
    /* Clamping is deferred to iui_scroll_begin when viewport size is known */
}

/* Bottom Sheet
 *
 * Reference: https://m3.material.io/components/bottom-sheets
 */

void ov_bottom_sheet_open(iui_bottom_sheet_state *state)
{
    if (state) {
        state->open = true;
        /* A zero-initialized sheet would otherwise open with no height */
        if (state->height <= 0.f)
            state->height = 300.f;
    }
}

void ov_bottom_sheet_close(iui_bottom_sheet_state *state)
{
    if (state)
        state->open = false;
}

bool ov_bottom_sheet_begin(iui_context *ctx,
                           iui_bottom_sheet_state *state,
                           float screen_width,
                           float screen_height)
{
    if (!ctx || !state)
        return false;

    /* Initialize defaults if not set */
    if (state->min_height <= 0.f)
        state->min_height = IUI_BOTTOM_SHEET_MIN_HEIGHT;
    if (state->max_height <= 0.f)
        state->max_height = screen_height * 0.9f;

    iui_anim_step(&state->anim_progress, state->open, ctx->delta_time);

    /* A modal sheet owns a modal (blocking everything behind its scrim,
     * including during the closing animation); a standard sheet pushes an input
     * layer so only widgets underneath its surface are blocked. A fully closed
     * sheet is not rendered.
     */
    bool shown = state->anim_progress > 0.0f || state->open;
    bool drawing = iui_overlay_modal_enter(ctx, state, shown && state->modal);
    if (!shown || (state->modal && !drawing))
        return false;

    /* Interpolate height during animation */
    float current_height = state->height * state->anim_progress;
    float sheet_y = screen_height - current_height;

    if (state->modal) {
        /* Over the screen, not clipped to a window the sheet is begun in */
        bool screen_clipped = iui_push_screen_clip(ctx);
        iui_draw_scrim(ctx, (iui_rect_t) {0, 0, screen_width, screen_height},
                       state->anim_progress);
        if (screen_clipped)
            iui_pop_clip(ctx);
    } else {
        iui_push_layer(ctx, &state->layer_id);
    }

    /* Draw sheet background with rounded top corners. Like the content, the
     * surface and its drag handle are clipped to the sheet, not to a window it
     * is begun in, so the handle shows and takes the pointer everywhere.
     */
    iui_rect_t sheet_rect = {0, sheet_y, screen_width, current_height + 100.f};
    bool surface_clipped = iui_push_edge_clip(ctx, sheet_rect);
    iui_emit_box(ctx, sheet_rect, IUI_BOTTOM_SHEET_CORNER_RADIUS,
                 ctx->colors.surface_container_low);

    /* Track component for MD3 validation (use logical height, not padded rect)
     */
    iui_md3_track(ctx, IUI_MD3_COMP_BOTTOM_SHEET,
                  ((iui_rect_t) {0, sheet_y, screen_width, current_height}),
                  IUI_BOTTOM_SHEET_CORNER_RADIUS);

    /* Draw drag handle */
    float handle_x = (screen_width - IUI_BOTTOM_SHEET_DRAG_HANDLE_WIDTH) * 0.5f;
    float handle_y = sheet_y + IUI_BOTTOM_SHEET_DRAG_HANDLE_MARGIN;
    iui_rect_t handle_rect = {handle_x, handle_y,
                              IUI_BOTTOM_SHEET_DRAG_HANDLE_WIDTH,
                              IUI_BOTTOM_SHEET_DRAG_HANDLE_HEIGHT};
    iui_emit_box(ctx, handle_rect, IUI_BOTTOM_SHEET_DRAG_HANDLE_HEIGHT * 0.5f,
                 ctx->colors.on_surface_variant);

    /* Handle drag interaction */
    iui_rect_t drag_area = {0, sheet_y, screen_width, 48.f};
    if (!state->dragging &&
        iui_get_component_state(ctx, drag_area, false) == IUI_STATE_PRESSED) {
        state->dragging = true;
        /* Anchored where it was pressed: motion since then counts */
        state->drag_start_y = iui_hit_pos(ctx).y;
        state->drag_start_height = state->height;
    }
    if (surface_clipped)
        iui_pop_clip(ctx);

    if (state->dragging && iui_drag_held(ctx)) {
        float drag_delta = state->drag_start_y - ctx->mouse_pos.y;
        state->height = state->drag_start_height + drag_delta;
        state->height =
            clamp_float(state->min_height, state->max_height, state->height);
    } else if (state->dragging) {
        /* The release snaps the sheet open or closed by its position; a modal
         * opened above the sheet ends the drag where it is.
         */
        state->dragging = false;
        if (!iui_modal_blocks_input(ctx) &&
            state->height < state->min_height + 50.f) {
            /* Dismissed: give back the height from before the drag, so the
             * sheet reopens at that height and not at the minimum. Scale the
             * progress so the closing animation starts where the drag ended.
             */
            float dragged = state->height, before = state->drag_start_height;
            state->open = false;
            if (before > 0.f) {
                state->anim_progress =
                    fminf(1.f, state->anim_progress * dragged / before);
                state->height = before;
            }
        }
    }

    /* Register blocking region */
    iui_rect_t block_rect = {0, sheet_y, screen_width, current_height};
    iui_register_blocking_region(ctx, block_rect);

    float content_y = sheet_y + IUI_BOTTOM_SHEET_DRAG_HANDLE_MARGIN * 2.f +
                      IUI_BOTTOM_SHEET_DRAG_HANDLE_HEIGHT;
    iui_rect_t content_rect = {0, content_y, screen_width,
                               current_height - (content_y - sheet_y)};
    /* Clip content to the sheet, not to a window it is begun in */
    if (!iui_push_edge_clip(ctx, content_rect)) {
        /* Roll back what begin entered; end will not be called */
        iui_remove_layer(ctx, state->layer_id);
        iui_overlay_modal_end(ctx, state, true);
        return false; /* clip overflow: abort sheet content */
    }

    /* A left press on the scrim closes a modal sheet and is consumed so it does
     * not reach the content behind it. The content clip shows the sheet below
     * the drag handle; the handle strip is the second area.
     */
    iui_rect_t handle_strip = {0, sheet_y, screen_width, content_y - sheet_y};
    if (state->modal && state->open &&
        iui_overlay_pressed_outside(ctx, state, content_rect, handle_strip))
        state->open = false;

    return true;
}

void ov_bottom_sheet_end(iui_context *ctx, iui_bottom_sheet_state *state)
{
    if (!ctx || !state)
        return;

    iui_pop_clip(ctx);

    /* Remove this sheet's own layer (no-op for a modal sheet) */
    iui_remove_layer(ctx, state->layer_id);
    iui_overlay_modal_end(ctx, state, true);
}

/* Tooltip
 *
 * Reference: https://m3.material.io/components/tooltips
 *
 * MD3 plain tooltip: inverse_surface bg, inverse_on_surface text
 */

/* Tooltips anchor to the row of the preceding widget (typically a button in the
 * same grid cell or row) and only show while it is hovered, with no modal or
 * surface (a standard sheet or drawer) above it taking the pointer.
 */
static bool tooltip_anchor_hovered(const iui_context *ctx)
{
    iui_rect_t anchor_rect = {ctx->layout.x, ctx->layout.y, ctx->layout.width,
                              ctx->row_height};
    return iui_pointer_in(ctx, anchor_rect);
}

/* Place a @width x @height tooltip centered below the anchor row, clamped
 * horizontally to the window and flipped above the anchor when it would
 * overflow the bottom and there is more room above.
 */
static iui_rect_t tooltip_place(iui_context *ctx, float width, float height)
{
    float x = ctx->layout.x + (ctx->layout.width - width) * 0.5f;
    float y = ctx->layout.y + ctx->row_height + IUI_TOOLTIP_OFFSET;

    iui_rect_t win = iui_get_window_rect(ctx);
    if (x < win.x)
        x = win.x;
    if (x + width > win.x + win.width)
        x = win.x + win.width - width;

    if (y + height > win.y + win.height) {
        float space_below =
            (win.y + win.height) - (ctx->layout.y + ctx->row_height);
        float space_above = ctx->layout.y - win.y;
        if (space_above > space_below && space_above >= height)
            y = ctx->layout.y - height - IUI_TOOLTIP_OFFSET;
        else
            y = win.y + win.height - height; /* clamp to bottom edge */
    }
    return (iui_rect_t) {x, y, width, height};
}

void iui_tooltip(iui_context *ctx, const char *text)
{
    if (!ctx || !text || !ctx->current_window)
        return;

    if (!tooltip_anchor_hovered(ctx))
        return;

    float text_width = iui_get_text_width(ctx, text);
    float width = clamp_float(IUI_TOOLTIP_MIN_WIDTH, IUI_TOOLTIP_MAX_WIDTH,
                              text_width + IUI_TOOLTIP_PADDING * 2);
    float height = fmaxf(IUI_TOOLTIP_MIN_HEIGHT,
                         ctx->font_height + IUI_TOOLTIP_PADDING * 2);
    iui_rect_t tooltip_rect = tooltip_place(ctx, width, height);

    /* Draw tooltip background using inverse colors for contrast */
    iui_emit_box(ctx, tooltip_rect, IUI_TOOLTIP_CORNER_RADIUS,
                 ctx->colors.inverse_surface);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_TOOLTIP, tooltip_rect,
                  IUI_TOOLTIP_CORNER_RADIUS);

    iui_draw_text_centered(ctx, tooltip_rect, text,
                           ctx->colors.inverse_on_surface);
}

bool iui_tooltip_rich(iui_context *ctx,
                      const char *title,
                      const char *text,
                      const char *action)
{
    if (!ctx || !text || !ctx->current_window)
        return false;

    /* Stay open while the pointer is on the anchor row or, for the tooltip
     * shown last frame, anywhere between the anchor and the tooltip, so its
     * action can be reached and clicked. With neither, and no tooltip kept
     * open, there is no need to identify this one.
     */
    bool hovered = tooltip_anchor_hovered(ctx);
    if (!hovered && !ctx->rich_tooltip.id)
        return false;
    iui_rect_t anchor = {ctx->layout.x, ctx->layout.y, ctx->layout.width,
                         ctx->row_height};
    uint32_t id = iui_widget_id(ctx, text, anchor);
    bool held = ctx->rich_tooltip.id == id &&
                iui_pointer_in(ctx, ctx->rich_tooltip.hold);
    if (!hovered && !held) {
        if (ctx->rich_tooltip.id == id)
            ctx->rich_tooltip.id = 0;
        return false;
    }

    bool action_clicked = false;

    /* Calculate dimensions */
    float title_width = title ? iui_get_text_width(ctx, title) : 0.f;
    float text_width = iui_get_text_width(ctx, text);
    float action_width = action ? iui_get_text_width(ctx, action) : 0.f;
    float max_text_width = fmaxf(fmaxf(title_width, text_width), action_width);
    float width = clamp_float(IUI_TOOLTIP_MIN_WIDTH, IUI_TOOLTIP_MAX_WIDTH,
                              max_text_width + IUI_TOOLTIP_PADDING * 2);

    /* Calculate height based on content */
    float content_height = ctx->font_height; /* body text */
    if (title)
        content_height += ctx->font_height + 4.f; /* title + gap */
    if (action)
        content_height += ctx->font_height + 8.f; /* action + gap */
    float height = content_height + IUI_TOOLTIP_PADDING * 2;

    iui_rect_t tooltip_rect = tooltip_place(ctx, width, height);
    float x = tooltip_rect.x, y = tooltip_rect.y;

    float hold_x = fminf(anchor.x, x), hold_y = fminf(anchor.y, y);
    ctx->rich_tooltip.id = id;
    ctx->rich_tooltip.hold = (iui_rect_t) {
        hold_x,
        hold_y,
        fmaxf(anchor.x + anchor.width, x + width) - hold_x,
        fmaxf(anchor.y + anchor.height, y + height) - hold_y,
    };

    /* Draw background */
    iui_emit_box(ctx, tooltip_rect, IUI_TOOLTIP_CORNER_RADIUS,
                 ctx->colors.inverse_surface);

    /* Draw content */
    float text_y = y + IUI_TOOLTIP_PADDING;

    if (title) {
        iui_internal_draw_text(ctx, x + IUI_TOOLTIP_PADDING, text_y, title,
                               ctx->colors.inverse_on_surface);
        text_y += ctx->font_height + 4.f;
    }

    iui_internal_draw_text(ctx, x + IUI_TOOLTIP_PADDING, text_y, text,
                           ctx->colors.inverse_on_surface);
    text_y += ctx->font_height + 8.f;

    if (action) {
        iui_rect_t action_rect = {x + IUI_TOOLTIP_PADDING, text_y,
                                  action_width + 8.f, ctx->font_height + 4.f};

        /* Check for action click */
        iui_state_t action_state;
        action_clicked = iui_release_action(ctx, action_rect, &action_state);

        /* Draw action with hover state */
        if (action_state != IUI_STATE_DEFAULT) {
            uint32_t hover_color = iui_state_layer(ctx->colors.inverse_primary,
                                                   IUI_STATE_HOVER_ALPHA);
            iui_emit_box(ctx, action_rect, 4.f, hover_color);
        }

        iui_internal_draw_text(ctx, x + IUI_TOOLTIP_PADDING + 4.f, text_y,
                               action, ctx->colors.inverse_primary);
    }

    return action_clicked;
}

/* Badge
 *
 * Reference: https://m3.material.io/components/badges
 *
 * MD3 badge: error color background, on_error text
 */

void iui_badge_dot(iui_context *ctx, float anchor_x, float anchor_y)
{
    if (!ctx || !ctx->current_window)
        return;

    /* Draw a small notification dot at the anchor position */
    float radius = IUI_BADGE_DOT_SIZE * 0.5f;
    float x = anchor_x - IUI_BADGE_OFFSET_X;
    float y = anchor_y + IUI_BADGE_OFFSET_Y;

    iui_emit_box(ctx,
                 (iui_rect_t) {x - radius, y - radius, IUI_BADGE_DOT_SIZE,
                               IUI_BADGE_DOT_SIZE},
                 radius, ctx->colors.error);
}

void iui_badge_number(iui_context *ctx,
                      float anchor_x,
                      float anchor_y,
                      int count,
                      int max_count)
{
    if (!ctx || !ctx->current_window || count <= 0)
        return;

    /* Clamp max_count to 999 so the label is at most "999+". Example outputs:
     * "1", "99", "999", "999+"
     */
    int effective_max = (max_count > 0 && max_count < 1000) ? max_count : 999;

    char badge_text[16]; /* sized for any int so it never truncates */
    if (count > effective_max)
        iui_format(badge_text, sizeof(badge_text), "%d+", effective_max);
    else
        iui_format(badge_text, sizeof(badge_text), "%d", count);

    /* Calculate badge dimensions */
    float text_width = iui_get_text_width(ctx, badge_text);
    float width =
        fmaxf(IUI_BADGE_LABEL_SIZE, text_width + IUI_BADGE_LABEL_PADDING * 2);
    float height = IUI_BADGE_LABEL_SIZE;
    float radius = height * 0.5f; /* pill shape */

    /* Position badge at anchor with offset */
    float x = anchor_x - IUI_BADGE_OFFSET_X - width * 0.5f;
    float y = anchor_y + IUI_BADGE_OFFSET_Y - height * 0.5f;

    /* Draw badge background */
    iui_emit_box(ctx, (iui_rect_t) {x, y, width, height}, radius,
                 ctx->colors.error);

    /* Draw badge text centered */
    iui_draw_text_centered(ctx, (iui_rect_t) {x, y, width, height}, badge_text,
                           ctx->colors.on_error);
}

/* Banner
 *
 * Reference: https://m3.material.io/components/banners
 *
 * MD3 banner: surface_container bg, on_surface text, primary actions
 */

/* Helper: Draw a banner action button, returns true if clicked */
static bool draw_banner_action(iui_context *ctx,
                               float *x,
                               float banner_y,
                               float banner_height,
                               const char *label)
{
    float label_w = iui_get_text_width(ctx, label), btn_width = label_w + 16.f;
    *x -= btn_width;

    iui_rect_t btn_rect = {
        *x, banner_y + (banner_height - ctx->font_height - 8.f) * 0.5f,
        btn_width, ctx->font_height + 8.f};

    iui_state_t state;
    bool clicked = iui_release_action(ctx, btn_rect, &state);
    if (state != IUI_STATE_DEFAULT) {
        uint32_t hover =
            iui_state_layer(ctx->colors.primary, IUI_STATE_HOVER_ALPHA);
        iui_emit_box(ctx, btn_rect, 4.f, hover);
    }

    iui_draw_text_centered_w(
        ctx, (iui_rect_t) {*x, btn_rect.y + 4.f, btn_width, ctx->font_height},
        label, label_w, ctx->colors.primary);
    return clicked;
}

int iui_banner(iui_context *ctx, const iui_banner_options *options)
{
    if (!ctx || !options || !options->message || !ctx->current_window)
        return 0;

    int result = 0;

    /* Calculate banner height based on content */
    float height = fmaxf(IUI_BANNER_MIN_HEIGHT,
                         ctx->font_height * 2 + IUI_BANNER_PADDING * 2);

    /* Banner rect at current layout position */
    iui_rect_t banner_rect = {ctx->layout.x, ctx->layout.y, ctx->layout.width,
                              height};

    /* Draw banner background */
    iui_emit_box(ctx, banner_rect, 0.f, ctx->colors.surface_container);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_BANNER, banner_rect, 0.f);

    /* Draw divider at bottom */
    iui_emit_box(ctx,
                 (iui_rect_t) {banner_rect.x, banner_rect.y + height - 1.f,
                               banner_rect.width, 1.f},
                 0.f, ctx->colors.outline_variant);

    float content_x = banner_rect.x + IUI_BANNER_PADDING;

    /* Draw leading icon if provided */
    if (options->icon) {
        float icon_cy = banner_rect.y + height * 0.5f;
        iui_draw_icon(ctx, content_x + IUI_BANNER_ICON_SIZE * 0.5f, icon_cy,
                      IUI_BANNER_ICON_SIZE, options->icon,
                      ctx->colors.on_surface);
        content_x += IUI_BANNER_ICON_SIZE + IUI_BANNER_PADDING;
    }

    /* Calculate total width needed for action buttons to avoid text overlap.
     * Pre-compute action positions before drawing message text.
     */
    float action_x = banner_rect.x + banner_rect.width - IUI_BANNER_PADDING;
    float actions_width = 0.f;
    if (options->action2) {
        float btn_width = iui_get_text_width(ctx, options->action2) + 16.f;
        actions_width += btn_width + IUI_BANNER_ACTION_GAP;
    }
    if (options->action1) {
        float btn_width = iui_get_text_width(ctx, options->action1) + 16.f;
        actions_width += btn_width;
    }

    /* Draw message text with clipping to prevent overlap with actions. Reserve
     * space for actions plus padding between message and buttons. Always show
     * message (clipped if necessary) rather than dropping it.
     */
    float text_y = banner_rect.y + (height - ctx->font_height) * 0.5f;
    float msg_max_width = banner_rect.width - (content_x - banner_rect.x) -
                          actions_width - IUI_BANNER_PADDING;

    /* Ensure minimum width to show at least partial message */
    if (msg_max_width < ctx->font_height)
        msg_max_width = ctx->font_height;
    iui_rect_t msg_clip = {content_x, banner_rect.y, msg_max_width, height};
    bool clipped = iui_push_clip(ctx, msg_clip);
    iui_internal_draw_text(ctx, content_x, text_y, options->message,
                           ctx->colors.on_surface);
    if (clipped)
        iui_pop_clip(ctx);

    if (options->action2) {
        if (draw_banner_action(ctx, &action_x, banner_rect.y, height,
                               options->action2))
            result = 2;
        action_x -= IUI_BANNER_ACTION_GAP;
    }

    if (options->action1) {
        if (draw_banner_action(ctx, &action_x, banner_rect.y, height,
                               options->action1))
            result = 1;
    }

    /* Advance layout past banner */
    ctx->layout.y += height + ctx->padding;

    return result;
}

/* Data Table
 *
 * Reference: https://m3.material.io/components/data-tables
 *
 * User-provided iui_table_state enables:
 * - Multiple tables rendered simultaneously
 * - Nested tables
 * - Thread-safe rendering (each thread uses its own state)
 */

void iui_table_begin(iui_context *ctx,
                     iui_table_state *state,
                     int cols,
                     const float *widths)
{
    if (!state)
        return;

    /* Invalid arguments leave an empty table so later header/cell calls become
     * no-ops instead of reusing stale column widths.
     */
    state->cols = 0;
    if (!ctx || !ctx->current_window || cols <= 0 || !widths)
        return;
    if (cols > IUI_MAX_TABLE_COLS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_TABLE_COLS);
        return;
    }

    state->cols = cols;
    state->start_x = ctx->layout.x;
    state->row_y = ctx->layout.y;
    state->current_col = 0;
    state->row_index = -1;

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
}

void iui_table_header(iui_context *ctx,
                      iui_table_state *state,
                      const char *text)
{
    if (!ctx || !ctx->current_window || !state || !text ||
        state->current_col >= state->cols)
        return;

    float width = state->widths[state->current_col];
    float height = IUI_TABLE_HEADER_HEIGHT;

    /* Draw header cell background */
    iui_rect_t cell_rect = {state->current_x, state->row_y, width, height};
    iui_emit_box(ctx, cell_rect, 0.f, ctx->colors.surface_container);

    /* Draw header text with label_large style (bold) */
    float text_x = state->current_x + IUI_TABLE_CELL_PADDING;
    float text_y = state->row_y + (height - ctx->font_height) * 0.5f;
    iui_internal_draw_text(ctx, text_x, text_y, text,
                           ctx->colors.on_surface_variant);

    state->current_x += width;
    state->current_col++;

    /* If all headers done, draw header divider and move to data rows */
    if (state->current_col >= state->cols) {
        state->row_y += height;
        /* Draw divider below header */
        iui_emit_box(ctx,
                     (iui_rect_t) {state->start_x,
                                   state->row_y - IUI_TABLE_DIVIDER_HEIGHT,
                                   ctx->layout.width, IUI_TABLE_DIVIDER_HEIGHT},
                     0.f, ctx->colors.outline_variant);
    }
}

void iui_table_row_begin(iui_context *ctx, iui_table_state *state)
{
    if (!ctx || !ctx->current_window || !state)
        return;

    state->current_col = 0;
    state->current_x = state->start_x;
    state->row_index++;
}

void iui_table_cell(iui_context *ctx,
                    iui_table_state *state,
                    const char *text,
                    ...)
{
    if (!ctx || !ctx->current_window || !state || !text ||
        state->current_col >= state->cols)
        return;

    /* Format text with error handling */
    ctx->string_buffer[0] = '\0'; /* Initialize buffer before formatting */
    va_list args;
    va_start(args, text);
#ifdef CONFIG_FEATURE_PRINTF
    int written =
        vsnprintf(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, text, args);
    if (written < 0) {
        va_end(args);
        ctx->string_buffer[0] = '\0'; /* vsnprintf error, use empty string */
        return;
    }
#else
    size_t written =
        iui_vformat(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, text, args);
#endif
    va_end(args);
    if (written >= IUI_STRING_BUFFER_SIZE) {
        ctx->string_buffer[IUI_STRING_BUFFER_SIZE - 1] = '\0';
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_STRING_BUFFER);
    }

    float width = state->widths[state->current_col];
    float height = IUI_TABLE_ROW_HEIGHT;

    /* Alternate row background for zebra striping */
    if (state->row_index % 2 == 1) {
        iui_rect_t cell_rect = {state->current_x, state->row_y, width, height};
        iui_emit_box(ctx, cell_rect, 0.f, ctx->colors.surface_container_low);
    }

    /* Draw cell text */
    float text_x = state->current_x + IUI_TABLE_CELL_PADDING;
    float text_y = state->row_y + (height - ctx->font_height) * 0.5f;
    iui_internal_draw_text(ctx, text_x, text_y, ctx->string_buffer,
                           ctx->colors.on_surface);

    state->current_x += width;
    state->current_col++;
}

void iui_table_row_end(iui_context *ctx, iui_table_state *state)
{
    if (!ctx || !ctx->current_window || !state)
        return;

    state->row_y += IUI_TABLE_ROW_HEIGHT;

    /* Draw row divider */
    iui_emit_box(
        ctx,
        (iui_rect_t) {state->start_x, state->row_y - IUI_TABLE_DIVIDER_HEIGHT,
                      ctx->layout.width, IUI_TABLE_DIVIDER_HEIGHT},
        0.f, ctx->colors.outline_variant);
}

void iui_table_end(iui_context *ctx, const iui_table_state *state)
{
    /* An empty table (invalid begin) has no rows to move the layout past */
    if (!ctx || !ctx->current_window || !state || state->cols == 0)
        return;

    /* Update layout position to after table */
    ctx->layout.y = state->row_y + ctx->padding;
}

/* MD3 Carousel */

void iui_carousel_begin(iui_context *ctx,
                        iui_carousel_state *state,
                        float width,
                        float height)
{
    if (!ctx || !state || !ctx->current_window)
        return;

    state->item_count = 0;
    state->item_width = IUI_CAROUSEL_ITEM_WIDTH;

    /* Resolve scroll viewport first (handles auto-sizing: 0.f or negative). On
     * failure the viewport is empty and items are skipped.
     */
    iui_rect_t viewport = iui_scroll_begin(ctx, &state->scroll, width, height);

    /* Derive item height from resolved viewport height */
    state->item_height = viewport.height;
}

bool iui_carousel_item(iui_context *ctx,
                       iui_carousel_state *state,
                       const char *image_label,
                       const char *title)
{
    /* Items only make sense inside the carousel's own scroll region */
    if (!ctx || !state || ctx->active_scroll != &state->scroll)
        return false;

    float item_x = ctx->layout.x;
    float item_y = ctx->layout.y;

    /* Add gap before items (except the first one) */
    if (state->item_count > 0) {
        item_x += IUI_CAROUSEL_ITEM_GAP;
        ctx->layout.x += IUI_CAROUSEL_ITEM_GAP;
    }

    iui_rect_t item_rect = {item_x, item_y, state->item_width,
                            state->item_height};
    iui_state_t comp_state = iui_get_component_state(ctx, item_rect, false);

    /* Determine colors */
    uint32_t bg_color = ctx->colors.surface_container;

    /* Draw background */
    iui_emit_box(ctx, item_rect, IUI_CAROUSEL_CORNER_RADIUS, bg_color);

    /* State layer */
    iui_draw_hover_layer(ctx, item_rect, IUI_CAROUSEL_CORNER_RADIUS,
                         ctx->colors.on_surface, comp_state);

    /* Image placeholder and title lines, centered horizontally */
    iui_rect_t line = {item_x, item_y + state->item_height * 0.4f,
                       state->item_width, ctx->font_height};
    if (image_label)
        iui_draw_text_centered(ctx, line, image_label,
                               ctx->colors.on_surface_variant);
    line.y = item_y + state->item_height * 0.8f;
    if (title)
        iui_draw_text_centered(ctx, line, title, ctx->colors.on_surface);

    state->item_count++;

    /* Update layout position for next item */
    ctx->layout.x += state->item_width;

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_CAROUSEL, item_rect,
                  IUI_CAROUSEL_CORNER_RADIUS);

    return comp_state == IUI_STATE_PRESSED;
}

void iui_carousel_end(iui_context *ctx, iui_carousel_state *state)
{
    if (!ctx || !state)
        return;

    iui_scroll_end(ctx, &state->scroll);
}
