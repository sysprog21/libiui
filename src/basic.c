#include "internal.h"

/* Segmented control */

iui_value_result iui_segmented(iui_context *ctx,
                               const char *const *entries,
                               uint32_t num_entries,
                               uint32_t *selected)
{
    iui_value_result result = {0};

    /* Safety: validate all pointers and MD3 segment count (2-5) */
    if (!ctx || !ctx->current_window || !entries || !selected ||
        num_entries < IUI_SEGMENTED_MIN_SEGMENTS)
        return result;
    if (num_entries > IUI_SEGMENTED_MAX_SEGMENTS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_SEGMENTS);
        return result;
    }

    /* MD3 fixes the pill at 40dp; hit areas grow to the 48dp touch target
     * inside the row's surrounding padding.
     */
    float seg_height = IUI_SEGMENTED_HEIGHT, pill_radius = seg_height / 2.f,
          seg_width = ctx->layout.width / (float) num_entries,
          seg_y = ctx->layout.y + ctx->padding, seg_x_start = ctx->layout.x;

    /* Report required width for auto-sizing windows. Segments have uniform
     * width, so find max content width needed. Selected state shows: icon
     * (18px) + gap (8px) + text + padding.
     */
    float max_segment_width = 0.f;
    for (uint32_t i = 0; i < num_entries; ++i) {
        if (entries[i]) {
            float text_w = iui_get_text_width(ctx, entries[i]);
            /* Account for checkmark when selected: icon + gap + text */
            float content_w = IUI_SEGMENTED_ICON_SIZE + 8.f + text_w;
            float segment_w = content_w + ctx->padding * 2.f;
            if (segment_w > max_segment_width)
                max_segment_width = segment_w;
        }
    }
    iui_require_content_width(ctx, max_segment_width * (float) num_entries);

    /* Clamp selected to valid range */
    if (*selected >= num_entries) {
        *selected = 0;
        result.changed = true; /* the caller's value was out of range */
    }

    /* MD3: Draw unified pill background (visible container for all segments) */
    iui_emit_box(
        ctx, (iui_rect_t) {seg_x_start, seg_y, ctx->layout.width, seg_height},
        pill_radius, ctx->colors.surface_container_highest);

    /* Track the touch area for MD3 validation */
    iui_rect_t touch_band = {seg_x_start, seg_y, ctx->layout.width, seg_height};
    iui_expand_touch_target_h(&touch_band, IUI_SEGMENTED_TOUCH_TARGET);
    iui_md3_track(ctx, IUI_MD3_COMP_SEGMENTED, touch_band, pill_radius);

    /* Selected segment highlight with animation (*selected is in range) */
    float sel_x =
        (ctx->animation.widget == selected)
            ? lerp_float(ctx->animation.value_key0, ctx->animation.value_key1,
                         ease_out_back(ctx->animation.t))
            : seg_x_start + seg_width * (*selected);

    /* Corner radius only for first/last segments */
    float corner = 0.f;
    if (*selected == 0 || *selected == num_entries - 1)
        corner = pill_radius;

    iui_emit_box(ctx, (iui_rect_t) {sel_x, seg_y, seg_width, seg_height},
                 corner, ctx->colors.secondary_container);

    /* Draw each segment */
    float seg_x = seg_x_start;
    for (uint32_t i = 0; i < num_entries; ++i) {
        /* Safety: skip null entries but still advance position */
        if (!entries[i]) {
            seg_x += seg_width;
            continue;
        }

        bool is_selected = (i == *selected);
        iui_rect_t button_rect = {
            .x = seg_x,
            .y = seg_y,
            .width = seg_width,
            .height = seg_height,
        };
        iui_rect_t touch_rect = button_rect;
        iui_expand_touch_target_h(&touch_rect, IUI_SEGMENTED_TOUCH_TARGET);
        iui_state_t seg_state = iui_get_component_state(ctx, touch_rect, false);

        /* Handle hover state layer for unselected segments */
        if (!is_selected) {
            float edge = (i == 0 || i == num_entries - 1) ? pill_radius : 0.f;
            iui_draw_hover_layer(ctx, button_rect, edge, ctx->colors.on_surface,
                                 seg_state);
        }

        /* Handle selection change */
        result.activated |= seg_state == IUI_STATE_PRESSED;
        if (seg_state == IUI_STATE_PRESSED && !is_selected) {
            ctx->animation = (iui_animation) {
                .value_key0 = seg_x_start + seg_width * (*selected),
                .value_key1 = seg_x_start + seg_width * i,
                .widget = selected,
            };
            *selected = i;
            is_selected = true;
            result.changed = result.committed = true;
        }

        /* Text colors: selected uses on_secondary_container, unselected uses
         * on_surface
         */
        uint32_t text_color = is_selected ? ctx->colors.on_secondary_container
                                          : ctx->colors.on_surface;

        if (is_selected) {
            /* Calculate total content width: checkmark + gap + text */
            float icon_size = IUI_SEGMENTED_ICON_SIZE,
                  text_w = iui_get_text_width(ctx, entries[i]);
            float gap = 8.f, content_width = icon_size + gap + text_w,
                  content_x = seg_x + (seg_width - content_width) / 2.f,
                  icon_cx = content_x + icon_size / 2.f,
                  icon_cy = seg_y + seg_height / 2.f;

            /* Draw checkmark */
            iui_draw_icon(ctx, icon_cx, icon_cy, icon_size, "check",
                          text_color);

            /* Draw text after checkmark */
            float text_x = content_x + icon_size + gap,
                  text_y =
                      seg_y + (seg_height - iui_text_line_height(ctx)) / 2.f;
            iui_internal_draw_text_w(ctx, text_x, text_y, entries[i], text_w,
                                     text_color);
        } else {
            /* Unselected: center the text in the pill, as the selected one */
            iui_draw_text_centered(ctx, button_rect, entries[i], text_color);
        }

        seg_x += seg_width;
    }

    /* Advance layout */
    ctx->layout.y += seg_height + ctx->padding;
    return result;
}

/* Sliders */

/* Resolved slider colors (options override theme, disabled overrides all) */
typedef struct {
    uint32_t active, inactive, handle;
} slider_colors;

static slider_colors slider_resolve_colors(const iui_context *ctx,
                                           const iui_slider_options *options,
                                           bool disabled)
{
    /* Disabled: track at 12% (same as press/focus), handle at 38% (MD3) */
    if (disabled) {
        uint32_t track =
            iui_state_layer(ctx->colors.on_surface, IUI_STATE_FOCUS_ALPHA);
        return (slider_colors) {
            .active = track,
            .inactive = track,
            .handle = iui_dimmed(ctx->colors.on_surface),
        };
    }
    return (slider_colors) {
        .active = (options && options->active_track_color)
                      ? options->active_track_color
                      : ctx->colors.primary,
        .inactive = (options && options->inactive_track_color)
                        ? options->inactive_track_color
                        : ctx->colors.surface_container_highest,
        .handle = (options && options->handle_color) ? options->handle_color
                                                     : ctx->colors.primary,
    };
}

/* Draw the optional start/end labels on their own row above the track */
static void slider_draw_labels(iui_context *ctx,
                               const iui_slider_options *options,
                               bool disabled)
{
    if (!options || (!options->start_text && !options->end_text))
        return;

    uint32_t color = iui_dim_if_disabled(ctx->colors.on_surface, disabled);
    if (options->start_text)
        draw_align_text(ctx, &ctx->layout, options->start_text, color,
                        IUI_ALIGN_LEFT);
    if (options->end_text)
        draw_align_text(ctx, &ctx->layout, options->end_text, color,
                        IUI_ALIGN_RIGHT);
    iui_newline(ctx);
}

/* Track rect for the current row: centered vertically, 5% side margins */
static iui_rect_t slider_track_rect(const iui_context *ctx, float center_y)
{
    float margin = ctx->layout.width * 0.05f;
    return (iui_rect_t) {
        .x = ctx->layout.x + margin,
        .y = center_y - IUI_SLIDER_TRACK_HEIGHT * .5f,
        .width = ctx->layout.width - margin * 2.f,
        .height = IUI_SLIDER_TRACK_HEIGHT,
    };
}

/* True if the slider thumb @id is being dragged (not animating) */
static bool slider_is_dragging(const iui_context *ctx, uint32_t id)
{
    return (ctx->slider.active_id & IUI_SLIDER_ID_MASK) == id &&
           !(ctx->slider.active_id & IUI_SLIDER_ANIM_FLAG);
}

/* MD3 halo around a hovered or dragged thumb */
static void slider_draw_halo(iui_context *ctx,
                             float x,
                             float center_y,
                             float thumb_size,
                             uint32_t color,
                             bool dragging)
{
    float size = thumb_size * 1.5f;
    uint8_t alpha = dragging ? IUI_STATE_DRAG_ALPHA : IUI_STATE_HOVER_ALPHA;
    iui_emit_box(
        ctx, (iui_rect_t) {x - size * 0.5f, center_y - size * 0.5f, size, size},
        size * 0.5f, iui_state_layer(color, alpha));
}

/* X position of @value on @track */
static float slider_x(iui_rect_t track, float min, float max, float value)
{
    return (value - min) / (max - min) * track.width + track.x;
}

/* Value at @x on @track, quantized to steps counted from @min and clamped to
 * [min, max]
 */
static float slider_value_at(iui_rect_t track,
                             float min,
                             float max,
                             float step,
                             float x)
{
    float norm = track.width > 0.f ? (x - track.x) / track.width : 0.f;
    float value = norm * (max - min) + min;
    if (step > 0.f)
        value = min + roundf((value - min) / step) * step;
    return clamp_float(min, max, value);
}

/* The difference under which two values of a slider are the same: a hundredth
 * of a pixel on a track of @track_w, the rounding of mapping a value to a thumb
 * position and back, so an idle slider reports no change. A step under four
 * hundredths of a pixel is still a change: the tolerance stays within a quarter
 * of it.
 */
static float slider_tolerance(float min, float max, float step, float track_w)
{
    float tol = (max - min) / fmaxf(track_w, 1.f) * 0.01f;
    if (step > 0.f && tol > step * 0.25f)
        tol = step * 0.25f;
    return tol;
}

/* The value a key moves a focused slider to from @value, which the key is then
 * consumed for: a step (a hundredth of the range for a continuous slider) on an
 * arrow key, an end on Home or End. @value if the key is another.
 */
static float slider_key_value(iui_context *ctx,
                              float value,
                              float min,
                              float max,
                              float step)
{
    float delta = step > 0.f ? step : (max - min) * .01f;
    switch (ctx->key_pressed) {
    case IUI_KEY_LEFT:
    case IUI_KEY_DOWN:
        value -= delta;
        break;
    case IUI_KEY_RIGHT:
    case IUI_KEY_UP:
        value += delta;
        break;
    case IUI_KEY_HOME:
        value = min;
        break;
    case IUI_KEY_END:
        value = max;
        break;
    default:
        return value;
    }
    ctx->key_pressed = IUI_KEY_NONE;
    return clamp_float(min, max, value);
}

/* Inactive track, then the active part from @from_x to @to_x over it */
static void slider_draw_track(iui_context *ctx,
                              iui_rect_t track,
                              float from_x,
                              float to_x,
                              const slider_colors *colors)
{
    float radius = track.height * .5f;
    iui_emit_box(ctx, track, radius, colors->inactive);
    if (to_x - from_x > 0.f)
        iui_emit_box(
            ctx, (iui_rect_t) {from_x, track.y, to_x - from_x, track.height},
            radius, colors->active);
}

/* A dot at @x on a stepped slider's track, skipped when it lies on the one
 * before at @prev (rounding, or the end of the range, can put two together)
 */
static void slider_draw_tick(iui_context *ctx,
                             iui_rect_t track,
                             float x,
                             float *prev,
                             bool active,
                             bool disabled)
{
    float size = IUI_SLIDER_TICK_SIZE;
    if (x - *prev < size)
        return;
    *prev = x;
    iui_rect_t dot = {x - size * 0.5f, track.y + (track.height - size) * .5f,
                      size, size};
    uint32_t color =
        active ? ctx->colors.on_primary : ctx->colors.on_surface_variant;
    iui_emit_box(ctx, dot, size * 0.5f, iui_dim_if_disabled(color, disabled));
    iui_md3_track(ctx, IUI_MD3_COMP_SLIDER_TICK, dot, size * 0.5f);
}

/* A dot at each step of a stepped slider, on the active part of the track up to
 * @to_x in the color of the text on it and beyond that in the inactive one, and
 * one at @max when the last step stops short of it, so the end of the track is
 * always marked; steps closer than the minimum gap are not marked. A disabled
 * slider keeps its dots, dimmed.
 */
static void slider_draw_ticks(iui_context *ctx,
                              iui_rect_t track,
                              float min,
                              float max,
                              float step,
                              float from_x,
                              float to_x,
                              bool disabled)
{
    float n = (max - min) / step;
    if (!(step > 0.f) || !(n >= 1.f) || n > IUI_SLIDER_TICK_MAX ||
        track.width / n < IUI_SLIDER_TICK_MIN_GAP)
        return;
    float prev = -INFINITY, x = 0.f, end = track.x + track.width;
    int last = (int) (n + 0.001f);
    for (int i = 0; i <= last; i++) {
        x = slider_x(track, min, max, fminf(min + (float) i * step, max));
        /* A step that lies on the end gives way to the end's own dot */
        if (x < end - 0.5f && end - x < IUI_SLIDER_TICK_SIZE)
            continue;
        slider_draw_tick(ctx, track, x, &prev, x >= from_x && x <= to_x,
                         disabled);
    }
    if (x < end - 0.5f)
        slider_draw_tick(ctx, track, end, &prev, end >= from_x && end <= to_x,
                         disabled);
}

/* Square of half-size @half centered at (@x, @center_y): a thumb's box */
static iui_rect_t slider_thumb_box(float x, float center_y, float half)
{
    return (iui_rect_t) {x - half, center_y - half, half * 2.f, half * 2.f};
}

/* Hit area of a thumb of half-size @half, expanded to the 48dp touch target */
static iui_rect_t slider_thumb_touch(float x, float center_y, float half)
{
    iui_rect_t rect = slider_thumb_box(x, center_y, half);
    iui_expand_touch_target(&rect, IUI_SLIDER_TOUCH_TARGET);
    return rect;
}

/* Round thumb of radius @half centered at (@x, @center_y) */
static void slider_draw_thumb(iui_context *ctx,
                              float x,
                              float center_y,
                              float half,
                              uint32_t color)
{
    iui_emit_box(ctx, slider_thumb_box(x, center_y, half), half, color);
}

/* Value bubble centered above @x with its bottom 8dp above @thumb_top */
static void slider_draw_indicator(iui_context *ctx,
                                  const char *fmt,
                                  float value,
                                  float x,
                                  float thumb_top,
                                  uint32_t color)
{
#ifdef CONFIG_FEATURE_PRINTF
    /* A failed snprintf (negative) wraps to a capacity overrun, so the buffer
     * is terminated below
     */
    size_t written = (size_t) snprintf(ctx->string_buffer,
                                       IUI_STRING_BUFFER_SIZE, fmt, value);
#else
    size_t written = iui_format_float(ctx->string_buffer,
                                      IUI_STRING_BUFFER_SIZE, fmt, value);
#endif
    if (written >= IUI_STRING_BUFFER_SIZE) {
        ctx->string_buffer[IUI_STRING_BUFFER_SIZE - 1] = '\0';
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_STRING_BUFFER);
    }

    float text_w = iui_get_text_width(ctx, ctx->string_buffer);
    float h = IUI_SLIDER_VALUE_INDICATOR;
    float w = fmaxf(IUI_SLIDER_VALUE_INDICATOR, text_w + ctx->padding);
    iui_rect_t bubble = {x - w * 0.5f, thumb_top - h - 8.f, w, h};

    /* Temporarily extend the clip upward so the indicator isn't cut off near
     * the window top
     */
    bool expanded_clip = false;
    if (ctx->clip.depth > 0) {
        iui_rect_t clip = ctx->clip.stack[ctx->clip.depth - 1];
        float top = fmaxf(0.f, bubble.y);
        if (top < clip.y) {
            clip.height += clip.y - top;
            clip.y = top;
            expanded_clip = iui_push_clip_unbounded(ctx, clip);
        }
    }

    /* Pill in the active track color with the value centered in it */
    iui_emit_box(ctx, bubble, h * 0.5f, color);
    iui_rect_t text_rect = {bubble.x,
                            bubble.y + (h - iui_text_line_height(ctx)) * 0.5f,
                            w, iui_text_line_height(ctx)};
    draw_align_text(ctx, &text_rect, ctx->string_buffer, ctx->colors.on_primary,
                    IUI_ALIGN_CENTER);

    if (expanded_clip)
        iui_pop_clip(ctx);
}

static inline bool slider_is_named(const iui_slider_options *options)
{
    return options && options->id;
}

/* Identity of a slider of kind @kind, in the window and the iui_push_id() scope
 * drawing now, so sliders at the same place in stacked windows do not share a
 * drag or an animation. It is named by @options->id when there is one, and
 * otherwise by the layout position.
 */
static uint32_t slider_base_id(const iui_context *ctx,
                               uint32_t kind,
                               const iui_slider_options *options)
{
    uint32_t window = ctx->current_window ? ctx->current_window->id : 0;
    uint32_t scope = iui_hash_u32(iui_hash_u32(iui_id_seed(ctx), kind), window);
    if (slider_is_named(options))
        return iui_hash_extend(scope, options->id, strlen(options->id));
    return iui_hash_u32(scope, iui_hash_pos(ctx->layout.x, ctx->layout.y));
}

/* What names a slider to the keyboard focus: its id when it has one, else its
 * start text. A focused slider follows the name when the layout moves.
 */
static uint32_t slider_focus_key(const iui_context *ctx,
                                 const iui_slider_options *options)
{
    const char *name = NULL;
    if (options)
        name = options->id ? options->id : options->start_text;
    return iui_label_id(ctx, name);
}

/* Slider with customizable appearance and behavior.
 *
 * Animation State Encoding:
 *   ctx->slider.active_id uses a bitmask to distinguish drag vs animation:
 *   - Bits 0-30: slider_id (masked to 31 bits for consistent comparison)
 *   - Bit 31 (IUI_SLIDER_ANIM_FLAG): animation flag
 *     - Set (1): animating to clicked position on track
 *     - Clear (0): user is actively dragging the thumb
 *
 * Both drag and animation store masked IDs to prevent hash collisions when
 * slider_id naturally has bit 31 set (~50% of hashes).
 */
iui_value_result iui_slider(iui_context *ctx,
                            float *value_ptr,
                            float min,
                            float max,
                            float step,
                            const iui_slider_options *options)
{
    iui_value_result result = {0};
    if (!ctx || !ctx->current_window || !value_ptr || !(max > min) ||
        !isfinite(max - min))
        return result;
    const float orig = *value_ptr;
    float value = orig;

    /* ID from the layout position, masked to 31 bits for the drag/animation
     * encoding above (iui_slider_masked_id also avoids a zero ID).
     */
    uint32_t slider_id =
        iui_slider_masked_id(slider_base_id(ctx, IUI_HASH_SLIDER, options));
    iui_register_slider(ctx, slider_id);

    value = clamp_float(min, max, value);
    const bool out_of_range = !(value == orig);

    bool disabled = options && options->disabled;
    /* A slider disabled in the middle of a drag or animation lets go of it */
    if (disabled && (ctx->slider.active_id & IUI_SLIDER_ID_MASK) == slider_id)
        ctx->slider.active_id = 0;
    slider_colors colors = slider_resolve_colors(ctx, options, disabled);
    slider_draw_labels(ctx, options, disabled);

    float center_y = ctx->layout.y + .5f * ctx->layout.height;
    iui_rect_t track_rect = slider_track_rect(ctx, center_y);
    const float tol = slider_tolerance(min, max, step, track_rect.width);
    float track_end = track_rect.x + track_rect.width;
    float thumb_x = slider_x(track_rect, min, max, value);

    /* MD3 thumb sizes: idle=20dp, pressed=28dp */
    bool is_dragging = slider_is_dragging(ctx, slider_id);
    float half_size =
        (is_dragging ? IUI_SLIDER_THUMB_PRESSED : IUI_SLIDER_THUMB_IDLE) * .5f;

    iui_rect_t touch_rect = slider_thumb_touch(thumb_x, center_y, half_size);

    iui_state_t track_state =
        iui_get_component_state(ctx, track_rect, disabled);
    iui_state_t thumb_state =
        iui_get_component_state(ctx, touch_rect, disabled);

    /* An enabled slider is a stop in the Tab order, named by its start text */
    bool focused = false;
    if (!disabled) {
        uint32_t focus_id =
            iui_widget_register_key(ctx, slider_focus_key(ctx, options),
                                    track_rect, slider_is_named(options));
        focused = iui_widget_is_focused(ctx, focus_id);
    }

    if (!disabled) {
        if (thumb_state == IUI_STATE_PRESSED && !is_dragging) {
            /* Start dragging: store ID without animation flag */
            ctx->slider.active_id = slider_id;
            ctx->slider.drag_offset = iui_hit_pos(ctx).x - thumb_x;
            is_dragging = true;
            result.activated = true;
        } else if (track_state == IUI_STATE_PRESSED && !is_dragging) {
            /* Click on track: animate thumb to click position */
            ctx->slider.anim_start_x = thumb_x;
            ctx->slider.anim_target_x =
                clamp_float(track_rect.x, track_end, iui_hit_pos(ctx).x);
            ctx->slider.anim_t = 0.f;
            ctx->slider.active_id = slider_id | IUI_SLIDER_ANIM_FLAG;
            result.activated = true;
        }

        /* Advance this slider's track-click animation */
        if (ctx->slider.active_id == (slider_id | IUI_SLIDER_ANIM_FLAG)) {
            ctx->slider.anim_t += ctx->delta_time / IUI_DURATION_SHORT_4;
            if (ctx->slider.anim_t >= 1.f) {
                ctx->slider.anim_t = 1.f;
                ctx->slider.active_id = 0;
                result.committed = true; /* the thumb has arrived */
            }
            thumb_x =
                lerp_float(ctx->slider.anim_start_x, ctx->slider.anim_target_x,
                           ease_out_back(ctx->slider.anim_t));
        }

        /* Follow the pointer while held; release the drag otherwise */
        if (is_dragging && iui_drag_held(ctx)) {
            thumb_x = ctx->mouse_pos.x - ctx->slider.drag_offset;
        } else if (is_dragging) {
            ctx->slider.active_id = 0;
            is_dragging = false;
            result.committed = true; /* released, wherever the pointer is */
        }
    }

    /* Value from the thumb position, then the thumb snapped to that value */
    thumb_x = clamp_float(track_rect.x, track_end, thumb_x);
    value = slider_value_at(track_rect, min, max, step, thumb_x);

    /* The arrow keys, Home and End move a focused slider; one key press is one
     * committed change
     */
    if (focused && !is_dragging && ctx->slider.active_id == 0 &&
        ctx->key_pressed != IUI_KEY_NONE) {
        float moved = slider_key_value(ctx, value, min, max, step);
        /* As the next frame will read it from the thumb, so that it holds */
        moved = slider_value_at(track_rect, min, max, step,
                                slider_x(track_rect, min, max, moved));
        if (fabsf(moved - value) > tol) {
            value = moved;
            result.activated = result.committed = true;
        }
    }
    thumb_x = slider_x(track_rect, min, max, value);

    /* MD3 validation uses the final thumb's touch target */
    touch_rect = slider_thumb_touch(thumb_x, center_y, half_size);
    iui_md3_track(ctx, IUI_MD3_COMP_SLIDER, touch_rect,
                  touch_rect.height * .5f);

    slider_draw_track(ctx, track_rect, track_rect.x, thumb_x, &colors);
    if (options && options->show_ticks)
        slider_draw_ticks(ctx, track_rect, min, max, step, track_rect.x,
                          thumb_x, disabled);
    if (!disabled) {
        if (thumb_state == IUI_STATE_HOVERED || is_dragging)
            slider_draw_halo(ctx, thumb_x, center_y, half_size * 2.f,
                             colors.handle, is_dragging);
        if (options && options->show_value_indicator && is_dragging)
            slider_draw_indicator(
                ctx, options->value_format ? options->value_format : "%.0f",
                value, thumb_x, center_y - half_size, colors.active);
    }

    iui_rect_t thumb = slider_thumb_box(thumb_x, center_y, half_size);
    if (focused)
        iui_draw_focus_ring(ctx, thumb, half_size);
    slider_draw_thumb(ctx, thumb_x, center_y, half_size, colors.handle);
    if (focused)
        iui_draw_focus_inner(ctx, thumb, half_size);
    iui_newline(ctx);

    /* A value outside the range is written back clamped, however close */
    if (!disabled && (fabsf(value - orig) > tol || out_of_range)) {
        *value_ptr = value;
        result.changed = true;
    }
    return result;
}

/* Range Slider - two-thumb variant for selecting a value range */

/* Pick which of two overlapping pressed thumbs takes the press: the closer one,
 * or on a tie (stacked thumbs) one that can move. At the track's end only the
 * low thumb can move (left), at its start only the high one (right); elsewhere
 * the pointer's side decides, so a press right of the thumbs takes the high
 * thumb, which can move right.
 */
static bool range_slider_pick_high(float mouse_x,
                                   float low_x,
                                   float high_x,
                                   iui_rect_t track)
{
    float dist_low = fabsf(mouse_x - low_x);
    float dist_high = fabsf(mouse_x - high_x);
    if (dist_high != dist_low)
        return dist_high < dist_low;
    if (high_x >= track.x + track.width)
        return false;
    if (low_x <= track.x)
        return true;
    return mouse_x >= high_x;
}

iui_value_result iui_range_slider(iui_context *ctx,
                                  iui_range_slider_state *state,
                                  float min,
                                  float max,
                                  float step,
                                  const iui_slider_options *options)
{
    iui_value_result result = {0};
    if (!ctx || !ctx->current_window || !state || !(max > min) ||
        !isfinite(max - min))
        return result;
    const float in_low = state->value_low, in_high = state->value_high;

    /* Clamp inputs and enforce low <= high */
    float low = clamp_float(min, max, state->value_low);
    float high = clamp_float(min, max, state->value_high);
    if (low > high) {
        float tmp = low;
        low = high;
        high = tmp;
    }
    const bool fixed = low != in_low || high != in_high;

    bool disabled = options && options->disabled;
    slider_colors colors = slider_resolve_colors(ctx, options, disabled);
    slider_draw_labels(ctx, options, disabled);

    float center_y = ctx->layout.y + 0.5f * ctx->layout.height;
    iui_rect_t track_rect = slider_track_rect(ctx, center_y);
    const float tol = slider_tolerance(min, max, step, track_rect.width);
    float low_x = slider_x(track_rect, min, max, low);
    float high_x = slider_x(track_rect, min, max, high);

    /* IDs of the two thumbs */
    uint32_t base_id = slider_base_id(ctx, IUI_HASH_RANGE_SLIDER, options);
    uint32_t id_low = iui_slider_masked_id(base_id);
    uint32_t id_high = iui_slider_masked_id(base_id ^ 0x12345678u);
    iui_register_slider(ctx, id_low);
    iui_register_slider(ctx, id_high);

    /* A range slider disabled in the middle of a drag lets go of it */
    if (disabled &&
        (ctx->slider.active_id == id_low || ctx->slider.active_id == id_high))
        ctx->slider.active_id = 0;

    bool dragging_low = slider_is_dragging(ctx, id_low);
    bool dragging_high = slider_is_dragging(ctx, id_high);

    /* Touch targets around the idle-size thumbs */
    float half = IUI_SLIDER_THUMB_IDLE * 0.5f;
    iui_rect_t touch_low = slider_thumb_touch(low_x, center_y, half);
    iui_rect_t touch_high = slider_thumb_touch(high_x, center_y, half);

    iui_state_t state_low = iui_get_component_state(ctx, touch_low, disabled);
    iui_state_t state_high = iui_get_component_state(ctx, touch_high, disabled);

    /* Each thumb of an enabled range slider is a stop in the Tab order, low
     * then high, both named by the start text and placed on the track so a
     * moving thumb keeps its identity
     */
    bool focus_low = false, focus_high = false;
    if (!disabled) {
        /* Both thumbs have the one name; the low one registers first, so an id
         * keeps them apart when the layout moves
         */
        uint32_t key = slider_focus_key(ctx, options);
        bool by_name = slider_is_named(options);
        focus_low = iui_widget_is_focused(
            ctx, iui_widget_register_key(ctx, key, track_rect, by_name));
        focus_high = iui_widget_is_focused(
            ctx, iui_widget_register_key(ctx, key, track_rect, by_name));
    }

    if (!disabled) {
        /* A press starts a drag unless one is already in progress */
        bool idle = !dragging_low && !dragging_high;
        bool low_pressed = idle && state_low == IUI_STATE_PRESSED;
        bool high_pressed = idle && state_high == IUI_STATE_PRESSED;
        if (low_pressed && high_pressed) {
            if (range_slider_pick_high(iui_hit_pos(ctx).x, low_x, high_x,
                                       track_rect))
                low_pressed = false;
            else
                high_pressed = false;
        }

        result.activated = low_pressed || high_pressed;
        if (low_pressed) {
            ctx->slider.active_id = id_low;
            ctx->slider.drag_offset = iui_hit_pos(ctx).x - low_x;
            dragging_low = true;
        } else if (high_pressed) {
            ctx->slider.active_id = id_high;
            ctx->slider.drag_offset = iui_hit_pos(ctx).x - high_x;
            dragging_high = true;
        }

        /* Follow the pointer while held, never past the other thumb */
        bool held = iui_drag_held(ctx);
        if (dragging_low && held)
            low_x = clamp_float(track_rect.x, high_x,
                                ctx->mouse_pos.x - ctx->slider.drag_offset);
        if (dragging_high && held)
            high_x = clamp_float(low_x, track_rect.x + track_rect.width,
                                 ctx->mouse_pos.x - ctx->slider.drag_offset);
        if ((dragging_low || dragging_high) && !held) {
            ctx->slider.active_id = 0;
            dragging_low = dragging_high = false;
            result.committed = true; /* released, wherever the pointer is */
        }
    }

    low = slider_value_at(track_rect, min, max, step, low_x);
    high = slider_value_at(track_rect, min, max, step, high_x);

    /* Resolve crossing after quantization: clamp the non-dragged thumb */
    if (low > high) {
        if (dragging_high)
            high = low;
        else
            low = high;
    }

    /* The arrow keys, Home and End move the focused thumb, never past the other
     * one; one key press is one committed change
     */
    if ((focus_low || focus_high) && !dragging_low && !dragging_high &&
        ctx->slider.active_id == 0 && ctx->key_pressed != IUI_KEY_NONE) {
        float moved =
            slider_key_value(ctx, focus_low ? low : high, min, max, step);
        moved = focus_low ? fminf(moved, high) : fmaxf(moved, low);
        float *thumb = focus_low ? &low : &high;
        moved = slider_value_at(track_rect, min, max, step,
                                slider_x(track_rect, min, max, moved));
        if (fabsf(moved - *thumb) > tol) {
            *thumb = moved;
            result.activated = result.committed = true;
        }
    }

    /* Snap the thumbs to the quantized values */
    low_x = slider_x(track_rect, min, max, low);
    high_x = slider_x(track_rect, min, max, high);

    slider_draw_track(ctx, track_rect, low_x, high_x, &colors);
    if (options && options->show_ticks)
        slider_draw_ticks(ctx, track_rect, min, max, step, low_x, high_x,
                          disabled);

    /* State layers on hover/drag */
    if (!disabled) {
        if (state_low == IUI_STATE_HOVERED || dragging_low)
            slider_draw_halo(ctx, low_x, center_y, IUI_SLIDER_THUMB_IDLE,
                             colors.handle, dragging_low);
        if (state_high == IUI_STATE_HOVERED || dragging_high)
            slider_draw_halo(ctx, high_x, center_y, IUI_SLIDER_THUMB_IDLE,
                             colors.handle, dragging_high);
    }

    float pressed_half = IUI_SLIDER_THUMB_PRESSED * 0.5f;
    float half_low = dragging_low ? pressed_half : half;
    float half_high = dragging_high ? pressed_half : half;
    iui_rect_t box_low = slider_thumb_box(low_x, center_y, half_low);
    iui_rect_t box_high = slider_thumb_box(high_x, center_y, half_high);
    if (focus_low)
        iui_draw_focus_ring(ctx, box_low, half_low);
    if (focus_high)
        iui_draw_focus_ring(ctx, box_high, half_high);
    slider_draw_thumb(ctx, low_x, center_y, half_low, colors.handle);
    slider_draw_thumb(ctx, high_x, center_y, half_high, colors.handle);
    if (focus_low)
        iui_draw_focus_inner(ctx, box_low, half_low);
    if (focus_high)
        iui_draw_focus_inner(ctx, box_high, half_high);

    /* MD3 validation uses the final low thumb's touch target */
    touch_low =
        slider_thumb_touch(low_x, center_y, dragging_low ? pressed_half : half);
    iui_md3_track(ctx, IUI_MD3_COMP_SLIDER, touch_low, touch_low.height * 0.5f);
    iui_newline(ctx);

    /* Like iui_slider(), write back only a value that moved */
    result.changed = !disabled && (fabsf(low - in_low) > tol ||
                                   fabsf(high - in_high) > tol || fixed);
    if (result.changed) {
        state->value_low = low;
        state->value_high = high;
    }
    return result;
}

/* Buttons */

/* Button colors per style; a zero background means none (outlined, text) */
typedef struct {
    uint32_t bg, text, hover;
} button_colors;

static button_colors button_resolve_colors(const iui_context *ctx,
                                           iui_button_style_t style)
{
    const iui_theme_t *c = &ctx->colors;
    switch (style) {
    case IUI_BUTTON_FILLED:
        return (button_colors) {
            c->primary, c->on_primary,
            iui_state_layer(c->on_primary, IUI_STATE_HOVER_ALPHA)};
    case IUI_BUTTON_OUTLINED:
    case IUI_BUTTON_TEXT:
        return (button_colors) {
            0, c->primary,
            iui_state_layer(c->primary, IUI_STATE_HOVER_ALPHA / 2)};
    case IUI_BUTTON_ELEVATED:
        return (button_colors) {
            c->surface_container_high, c->primary,
            iui_state_layer(c->primary, IUI_STATE_HOVER_ALPHA / 3)};
    case IUI_BUTTON_TONAL:
    default:
        return (button_colors) {
            c->surface_container, c->on_surface,
            iui_state_layer(c->on_surface, IUI_STATE_HOVER_ALPHA)};
    }
}

/* Button rect: the whole cell in a grid, otherwise a 40dp pill (shorter in
 * short rows) as wide as the label plus padding, aligned in the row. *@corner
 * receives the pill radius.
 */
static iui_rect_t button_place(const iui_context *ctx,
                               float text_width,
                               iui_text_alignment_t alignment,
                               float *corner)
{
    if (ctx->in_grid) {
        *corner = iui_shape_pill(ctx, ctx->layout.height);
        return ctx->layout;
    }

    float h = fminf(IUI_BUTTON_HEIGHT, ctx->row_height);
    float w = text_width + 2.f * ctx->padding;
    float x = ctx->layout.x;
    if (alignment == IUI_ALIGN_CENTER)
        x = ctx->layout.x + ctx->layout.width * .5f - w * .5f;
    else if (alignment != IUI_ALIGN_LEFT)
        x = ctx->layout.x + ctx->layout.width - w;
    *corner = iui_shape_pill(ctx, h);
    return (iui_rect_t) {x, ctx->layout.y + (ctx->row_height - h) * 0.5f, w, h};
}

/* MD3 styled button: a focusable pill with a 48dp touch target, colored by
 * @style, with hover/focus state layers and a press animation.
 *
 * Returns true if button was clicked this frame.
 */
bool btn_text(iui_context *ctx,
              const char *label,
              iui_text_alignment_t alignment,
              iui_button_style_t style)
{
    if (!ctx || !ctx->current_window || !label)
        return false;

    float text_width = iui_get_text_width(ctx, label);
    float corner;
    iui_rect_t button_rect = button_place(ctx, text_width, alignment, &corner);

    /* Register as focusable widget for keyboard navigation */
    uint32_t widget_id = iui_widget_register(ctx, label, button_rect);
    bool is_focused = iui_widget_is_focused(ctx, widget_id);

    /* Label centered in the button before any press animation shrinks it */
    iui_vec2 text_pos = {
        button_rect.x + (button_rect.width - text_width) * .5f,
        button_rect.y + (button_rect.height - iui_text_line_height(ctx)) * .5f,
    };

    iui_rect_t touch_rect = button_rect;
    iui_expand_touch_target_h(&touch_rect, IUI_BUTTON_MIN_TOUCH_TARGET);
    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* A click, Enter or Space on the focused button; a new press can restart an
     * animation already in progress.
     */
    bool clicked =
        state == IUI_STATE_PRESSED || (is_focused && iui_activation_key(ctx));
    if (clicked)
        ctx->animation = (iui_animation) {.button_id = widget_id};

    button_colors colors = button_resolve_colors(ctx, style);
    uint32_t bg_color = colors.bg;
    bool animating = ctx->animation.button_id == widget_id;

    if (animating) {
        /* Press animation: the button briefly shrinks */
        expand_rect(&button_rect, -ease_impulse(ctx->animation.t) * 2.f);
    } else if (state == IUI_STATE_HOVERED) {
        /* Blend the hover layer from the second hovered frame on */
        if (ctx->hovered_button_id == widget_id) {
            if (bg_color != 0)
                bg_color = iui_blend_color(bg_color, colors.hover);
        } else {
            ctx->hovered_button_id = widget_id;
        }
    } else if (ctx->hovered_button_id == widget_id) {
        ctx->hovered_button_id = 0;
    }

    /* Focus state layer (12% opacity per MD3) */
    uint32_t focus_layer = 0;
    if (is_focused && !animating) {
        focus_layer =
            iui_state_layer(ctx->colors.primary, IUI_STATE_FOCUS_ALPHA);
        if (bg_color != 0)
            bg_color = iui_blend_color(bg_color, focus_layer);
    }

    /* An elevated button stands out from its surface by its shadow, drawn under
     * the focus ring and the container
     */
    if (style == IUI_BUTTON_ELEVATED)
        iui_draw_shadow(ctx, button_rect, corner, IUI_ELEVATION_1);

    if (is_focused)
        iui_draw_focus_ring(ctx, button_rect, corner);

    /* Buttons without a background still show the focus or hover layer */
    if (bg_color != 0)
        iui_emit_box(ctx, button_rect, corner, bg_color);
    else if (focus_layer != 0)
        iui_emit_box(ctx, button_rect, corner, focus_layer);
    else if (state == IUI_STATE_HOVERED && colors.hover != 0)
        iui_emit_box(ctx, button_rect, corner, colors.hover);

    if (style == IUI_BUTTON_OUTLINED)
        iui_draw_round_outline(ctx, button_rect, corner, 1.f,
                               ctx->colors.outline, 0);
    if (is_focused)
        iui_draw_focus_inner(ctx, button_rect, corner);

    iui_internal_draw_text_w(ctx, text_pos.x, text_pos.y, label, text_width,
                             colors.text);

    /* MD3 runtime validation: track touch target (not visual bounds) */
    iui_md3_track(ctx, IUI_MD3_COMP_BUTTON, touch_rect, corner);
    return clicked;
}
