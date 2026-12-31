#include "internal.h"

/* Segmented control */

void iui_segmented(iui_context *ctx,
                   const char *const *entries,
                   uint32_t num_entries,
                   uint32_t *selected)
{
    /* Safety: validate all pointers and MD3 segment count (2-5) */
    if (!ctx || !ctx->current_window || !entries || !selected ||
        num_entries < IUI_SEGMENTED_MIN_SEGMENTS ||
        num_entries > IUI_SEGMENTED_MAX_SEGMENTS)
        return;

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
    if (*selected >= num_entries)
        *selected = 0;

    /* MD3: Draw unified pill background (visible container for all segments) */
    iui_emit_box(
        ctx, (iui_rect_t) {seg_x_start, seg_y, ctx->layout.width, seg_height},
        pill_radius, ctx->colors.surface_container_highest);

    /* Track the touch area for MD3 validation */
    iui_rect_t touch_band = {seg_x_start, seg_y, ctx->layout.width, seg_height};
    iui_expand_touch_target_h(&touch_band, IUI_SEGMENTED_TOUCH_TARGET);
    IUI_MD3_TRACK_SEGMENTED(touch_band, pill_radius);

    /* Selected segment highlight with animation */
    if (*selected < num_entries) {
        float sel_x = (ctx->animation.widget == selected)
                          ? lerp_float(ctx->animation.value_key0,
                                       ctx->animation.value_key1,
                                       ease_out_back(ctx->animation.t))
                          : seg_x_start + seg_width * (*selected);

        /* Corner radius only for first/last segments */
        float corner = 0.f;
        if (*selected == 0 || *selected == num_entries - 1)
            corner = pill_radius;

        iui_emit_box(ctx, (iui_rect_t) {sel_x, seg_y, seg_width, seg_height},
                     corner, ctx->colors.secondary_container);
    }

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
            float corner = (i == 0 || i == num_entries - 1) ? pill_radius : 0.f;
            iui_draw_hover_layer(ctx, button_rect, corner,
                                 ctx->colors.on_surface, seg_state);
        }

        /* Handle selection change */
        if (seg_state == IUI_STATE_PRESSED && !is_selected) {
            ctx->animation = (iui_animation) {
                .value_key0 = seg_x_start + seg_width * (*selected),
                .value_key1 = seg_x_start + seg_width * i,
                .widget = selected,
            };
            *selected = i;
            is_selected = true;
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
            iui_draw_icon_check(ctx, icon_cx, icon_cy, icon_size, text_color);

            /* Draw text after checkmark */
            float text_x = content_x + icon_size + gap,
                  text_y = seg_y + (seg_height - ctx->font_height) / 2.f;
            iui_internal_draw_text(ctx, text_x, text_y, entries[i], text_color);
        } else {
            /* Unselected: just center the text */
            draw_align_text(ctx, &button_rect, entries[i], text_color,
                            IUI_ALIGN_CENTER);
        }

        seg_x += seg_width;
    }

    /* Advance layout */
    ctx->layout.y += seg_height + ctx->padding;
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
            .handle = iui_state_layer(ctx->colors.on_surface,
                                      IUI_STATE_DISABLE_ALPHA),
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

    uint32_t color = disabled ? iui_state_layer(ctx->colors.on_surface,
                                                IUI_STATE_DISABLE_ALPHA)
                              : ctx->colors.on_surface;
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
    int written =
        snprintf(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, fmt, value);
    if (written >= IUI_STRING_BUFFER_SIZE)
        ctx->string_buffer[IUI_STRING_BUFFER_SIZE - 1] = '\0';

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
    iui_rect_t text_rect = {bubble.x, bubble.y + (h - ctx->font_height) * 0.5f,
                            w, ctx->font_height};
    draw_align_text(ctx, &text_rect, ctx->string_buffer, ctx->colors.on_primary,
                    IUI_ALIGN_CENTER);

    if (expanded_clip)
        iui_pop_clip(ctx);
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
float iui_slider(iui_context *ctx,
                 float value,
                 float min,
                 float max,
                 float step,
                 const iui_slider_options *options)
{
    if (!ctx || !ctx->current_window || max <= min)
        return value;

    /* ID from the layout position, masked to 31 bits for the drag/animation
     * encoding above (iui_slider_masked_id also avoids a zero ID).
     */
    uint32_t slider_id = iui_slider_masked_id(
        iui_hash("slider", 6) ^ iui_hash_pos(ctx->layout.x, ctx->layout.y));
    iui_register_slider(ctx, slider_id);

    value = clamp_float(min, max, value);

    bool disabled = options && options->disabled;
    slider_colors colors = slider_resolve_colors(ctx, options, disabled);
    slider_draw_labels(ctx, options, disabled);

    float center_y = ctx->layout.y + .5f * ctx->layout.height;
    iui_rect_t track_rect = slider_track_rect(ctx, center_y);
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

    if (!disabled) {
        if (thumb_state == IUI_STATE_PRESSED && !is_dragging) {
            /* Start dragging: store ID without animation flag */
            ctx->slider.active_id = slider_id;
            ctx->slider.drag_offset = ctx->mouse_pos.x - thumb_x;
            is_dragging = true;
        } else if (track_state == IUI_STATE_PRESSED && !is_dragging) {
            /* Click on track: animate thumb to click position */
            ctx->slider.anim_start_x = thumb_x;
            ctx->slider.anim_target_x =
                clamp_float(track_rect.x, track_end, ctx->mouse_pos.x);
            ctx->slider.anim_t = 0.f;
            ctx->slider.active_id = slider_id | IUI_SLIDER_ANIM_FLAG;
        }

        /* Advance this slider's track-click animation */
        if (ctx->slider.active_id == (slider_id | IUI_SLIDER_ANIM_FLAG)) {
            ctx->slider.anim_t += ctx->delta_time / IUI_DURATION_SHORT_4;
            if (ctx->slider.anim_t >= 1.f) {
                ctx->slider.anim_t = 1.f;
                ctx->slider.active_id = 0;
            }
            thumb_x =
                lerp_float(ctx->slider.anim_start_x, ctx->slider.anim_target_x,
                           ease_out_back(ctx->slider.anim_t));
        }

        /* Follow the pointer while held; release the drag otherwise */
        if (is_dragging && (ctx->mouse_held & IUI_MOUSE_LEFT)) {
            thumb_x = ctx->mouse_pos.x - ctx->slider.drag_offset;
        } else if (is_dragging) {
            ctx->slider.active_id = 0;
            is_dragging = false;
        }
    }

    /* Value from the thumb position, then the thumb snapped to that value */
    thumb_x = clamp_float(track_rect.x, track_end, thumb_x);
    value = slider_value_at(track_rect, min, max, step, thumb_x);
    thumb_x = slider_x(track_rect, min, max, value);

    /* MD3 validation uses the final thumb's touch target */
    touch_rect = slider_thumb_touch(thumb_x, center_y, half_size);
    IUI_MD3_TRACK_SLIDER(touch_rect, touch_rect.height * .5f);

    slider_draw_track(ctx, track_rect, track_rect.x, thumb_x, &colors);
    if (!disabled) {
        if (thumb_state == IUI_STATE_HOVERED || is_dragging)
            slider_draw_halo(ctx, thumb_x, center_y, half_size * 2.f,
                             colors.handle, is_dragging);
        if (options && options->show_value_indicator && is_dragging)
            slider_draw_indicator(
                ctx, options->value_format ? options->value_format : "%.0f",
                value, thumb_x, center_y - half_size, colors.active);
    }

    slider_draw_thumb(ctx, thumb_x, center_y, half_size, colors.handle);
    iui_newline(ctx);
    return value;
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

bool iui_range_slider(iui_context *ctx,
                      iui_range_slider_state *state,
                      float min,
                      float max,
                      float step,
                      const iui_slider_options *options)
{
    if (!ctx || !ctx->current_window || !state || max <= min)
        return false;

    /* Clamp inputs and enforce low <= high */
    float low = clamp_float(min, max, state->value_low);
    float high = clamp_float(min, max, state->value_high);
    if (low > high) {
        float tmp = low;
        low = high;
        high = tmp;
    }
    float orig_low = low, orig_high = high;

    bool disabled = options && options->disabled;
    slider_colors colors = slider_resolve_colors(ctx, options, disabled);
    slider_draw_labels(ctx, options, disabled);

    float center_y = ctx->layout.y + 0.5f * ctx->layout.height;
    iui_rect_t track_rect = slider_track_rect(ctx, center_y);
    float low_x = slider_x(track_rect, min, max, low);
    float high_x = slider_x(track_rect, min, max, high);

    /* IDs of the two thumbs */
    uint32_t base_id = iui_hash("range_slider", 12) ^
                       iui_hash_pos(ctx->layout.x, ctx->layout.y);
    uint32_t id_low = iui_slider_masked_id(base_id);
    uint32_t id_high = iui_slider_masked_id(base_id ^ 0x12345678u);
    iui_register_slider(ctx, id_low);
    iui_register_slider(ctx, id_high);

    bool dragging_low = slider_is_dragging(ctx, id_low);
    bool dragging_high = slider_is_dragging(ctx, id_high);

    /* Touch targets around the idle-size thumbs */
    float half = IUI_SLIDER_THUMB_IDLE * 0.5f;
    iui_rect_t touch_low = slider_thumb_touch(low_x, center_y, half);
    iui_rect_t touch_high = slider_thumb_touch(high_x, center_y, half);

    iui_state_t state_low = iui_get_component_state(ctx, touch_low, disabled);
    iui_state_t state_high = iui_get_component_state(ctx, touch_high, disabled);

    if (!disabled) {
        /* A press starts a drag unless one is already in progress */
        bool idle = !dragging_low && !dragging_high;
        bool low_pressed = idle && state_low == IUI_STATE_PRESSED;
        bool high_pressed = idle && state_high == IUI_STATE_PRESSED;
        if (low_pressed && high_pressed) {
            if (range_slider_pick_high(ctx->mouse_pos.x, low_x, high_x,
                                       track_rect))
                low_pressed = false;
            else
                high_pressed = false;
        }

        if (low_pressed) {
            ctx->slider.active_id = id_low;
            ctx->slider.drag_offset = ctx->mouse_pos.x - low_x;
            dragging_low = true;
        } else if (high_pressed) {
            ctx->slider.active_id = id_high;
            ctx->slider.drag_offset = ctx->mouse_pos.x - high_x;
            dragging_high = true;
        }

        /* Follow the pointer while held, never past the other thumb */
        bool held = ctx->mouse_held & IUI_MOUSE_LEFT;
        if (dragging_low && held)
            low_x = clamp_float(track_rect.x, high_x,
                                ctx->mouse_pos.x - ctx->slider.drag_offset);
        if (dragging_high && held)
            high_x = clamp_float(low_x, track_rect.x + track_rect.width,
                                 ctx->mouse_pos.x - ctx->slider.drag_offset);
        if ((dragging_low || dragging_high) && !held) {
            ctx->slider.active_id = 0;
            dragging_low = dragging_high = false;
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

    /* Snap the thumbs to the quantized values */
    low_x = slider_x(track_rect, min, max, low);
    high_x = slider_x(track_rect, min, max, high);

    slider_draw_track(ctx, track_rect, low_x, high_x, &colors);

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
    slider_draw_thumb(ctx, low_x, center_y, dragging_low ? pressed_half : half,
                      colors.handle);
    slider_draw_thumb(ctx, high_x, center_y,
                      dragging_high ? pressed_half : half, colors.handle);

    IUI_MD3_TRACK_SLIDER(touch_low, touch_low.height * 0.5f);
    iui_newline(ctx);

    state->value_low = low;
    state->value_high = high;
    return (low != orig_low) || (high != orig_high);
}

/* Buttons */

bool iui_button(iui_context *ctx,
                const char *label,
                iui_text_alignment_t alignment)
{
    /* Simple wrapper - tonal style is the default MD3 button */
    return iui_button_styled(ctx, label, alignment, IUI_BUTTON_TONAL);
}

/* MD3 styled button with configurable appearance.
 *
 * Button Layout:
 *   1. Compute button rect based on mode (grid vs flow layout)
 *   2. Apply MD3 dimensions: 40dp height, pill-shaped corners
 *   3. Register for focus navigation with unique widget ID
 *   4. Expand touch target to 48dp minimum for accessibility
 *   5. Apply style-specific colors (filled/tonal/outlined/text)
 *   6. Draw state layer overlay for hover/focus/press feedback
 *   7. Render centered label text
 *
 * Returns true if button was clicked this frame.
 */
bool iui_button_styled(iui_context *ctx,
                       const char *label,
                       iui_text_alignment_t alignment,
                       iui_button_style_t style)
{
    if (!ctx || !ctx->current_window || !label)
        return false;

    /* Modal blocking is handled centrally by iui_get_component_state() which
     * returns IUI_STATE_DEFAULT when modal is active and rendering=false.
     */

    bool clicked = false;
    float text_width = iui_get_text_width(ctx, label);

    iui_rect_t button_rect;
    float corner;

    /* In grid mode, use full cell dimensions */
    if (ctx->in_grid) {
        button_rect = (iui_rect_t) {
            .x = ctx->layout.x,
            .y = ctx->layout.y,
            .width = ctx->layout.width,
            .height = ctx->layout.height,
        };
        corner =
            ctx->layout.height * 0.5f; /* Use layout height for grid mode */
    } else {
        /* MD3 spec: button height = 40dp, scale down for smaller rows */
        float btn_height = fminf(IUI_BUTTON_HEIGHT, ctx->row_height);
        /* MD3: Use pill-shaped corners (height/2) for buttons */
        corner = btn_height * 0.5f;
        button_rect = (iui_rect_t) {
            .y = ctx->layout.y + (ctx->row_height - btn_height) * 0.5f,
            .height = btn_height,
            .width = text_width + 2.f * ctx->padding,
        };

        switch (alignment) {
        case IUI_ALIGN_LEFT:
            button_rect.x = ctx->layout.x;
            break;
        case IUI_ALIGN_CENTER:
            button_rect.x = ctx->layout.x + ctx->layout.width * .5f -
                            button_rect.width * .5f;
            break;
        default:
            button_rect.x =
                ctx->layout.x + ctx->layout.width - button_rect.width;
            break;
        }
    }

    /* Register as focusable widget for keyboard navigation.
     * Combine label hash with layout position to avoid ID collision
     * when multiple buttons share the same label.
     */
    uint32_t widget_id = iui_widget_id(ctx, label, button_rect);
    iui_register_focusable(ctx, widget_id);
    bool is_focused = iui_widget_is_focused(ctx, widget_id);

    /* Press-animation and hover identity. Use the widget ID rather than the
     * label pointer: identical string literals are usually merged, so two
     * "OK" buttons would otherwise animate together and clear each other's
     * hover state. Bit 0 is forced so the key is never NULL ("no widget").
     */
    void *anim_key = (void *) (uintptr_t) (widget_id | 1u);

    /* Center text in button */
    iui_vec2 text_pos = {
        button_rect.x + (button_rect.width - text_width) * .5f,
        button_rect.y + (button_rect.height - ctx->font_height) * .5f,
    };

    /* Expand touch target for accessibility (48dp minimum per MD3) */
    iui_rect_t touch_rect = button_rect;
    iui_expand_touch_target_h(&touch_rect, IUI_BUTTON_MIN_TOUCH_TARGET);

    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* Handle Enter key when focused to activate button */
    if (is_focused && (ctx->key_pressed == IUI_KEY_ENTER)) {
        clicked = true;
        ctx->key_pressed = IUI_KEY_NONE; /* Consume key */
        ctx->animation = (iui_animation) {.widget = anim_key};
    }

    /* Determine colors based on button style */
    uint32_t bg_color = 0;
    uint32_t text_color = 0;
    uint32_t border_color = 0;
    float border_width = 0.f;
    uint32_t hover_layer = 0;

    switch (style) {
    case IUI_BUTTON_FILLED:
        bg_color = ctx->colors.primary;
        text_color = ctx->colors.on_primary;
        hover_layer =
            iui_state_layer(ctx->colors.on_primary, IUI_STATE_HOVER_ALPHA);
        break;
    case IUI_BUTTON_OUTLINED:
        bg_color = 0; /* transparent background */
        text_color = ctx->colors.primary;
        border_color = ctx->colors.outline;
        border_width = 1.f;
        hover_layer =
            iui_state_layer(ctx->colors.primary, IUI_STATE_HOVER_ALPHA / 2);
        break;
    case IUI_BUTTON_TEXT:
        bg_color = 0; /* transparent background */
        text_color = ctx->colors.primary;
        hover_layer =
            iui_state_layer(ctx->colors.primary, IUI_STATE_HOVER_ALPHA / 2);
        break;
    case IUI_BUTTON_ELEVATED:
        bg_color = ctx->colors.surface_container_high;
        text_color = ctx->colors.primary;
        hover_layer =
            iui_state_layer(ctx->colors.primary, IUI_STATE_HOVER_ALPHA / 3);
        break;
    case IUI_BUTTON_TONAL:
    default:
        bg_color = ctx->colors.surface_container;
        text_color = ctx->colors.on_surface;
        hover_layer =
            iui_state_layer(ctx->colors.on_surface, IUI_STATE_HOVER_ALPHA);
        break;
    }

    if (ctx->animation.widget == anim_key) {
        /* Press animation: flash appropriate color then fade */
        bg_color = lerp_color(
            (style == IUI_BUTTON_FILLED)
                ? ctx->colors.primary
                : ((style == IUI_BUTTON_OUTLINED || style == IUI_BUTTON_TEXT)
                       ? 0
                       : (style == IUI_BUTTON_ELEVATED
                              ? ctx->colors.surface_container_high
                              : ctx->colors.surface_container)),
            bg_color, ease_in_expo(ctx->animation.t));
        expand_rect(&button_rect, -ease_impulse(ctx->animation.t) * 2.f);
    } else if (state == IUI_STATE_PRESSED) {
        clicked = true;
        ctx->animation = (iui_animation) {.widget = anim_key};
    } else if (state == IUI_STATE_HOVERED) {
        /* Apply hover state layer for the button style */
        if (ctx->hover.widget == anim_key) {
            /* Blend hover state layer */
            if (bg_color != 0)
                bg_color = iui_blend_color(bg_color, hover_layer);
        } else {
            ctx->hover = (iui_hover) {.widget = anim_key};
        }
    } else if (ctx->hover.widget == anim_key) {
        ctx->hover.widget = NULL;
    }

    /* Apply focus state layer (12% opacity per MD3) */
    uint32_t focus_layer = 0;
    if (is_focused && ctx->animation.widget != anim_key) {
        focus_layer =
            iui_state_layer(ctx->colors.primary, IUI_STATE_FOCUS_ALPHA);
        if (bg_color != 0)
            bg_color = iui_blend_color(bg_color, focus_layer);
    }

    /* Draw focus ring when focused (before button background) */
    if (is_focused)
        iui_draw_focus_ring(ctx, button_rect, corner);

    if (bg_color != 0) {
        iui_emit_box(ctx, button_rect, corner, bg_color);
    } else if (is_focused && focus_layer != 0) {
        /* MD3: Show focus state layer for text/outlined buttons (no bg) */
        iui_emit_box(ctx, button_rect, corner, focus_layer);
    } else if (state == IUI_STATE_HOVERED && hover_layer != 0) {
        /* MD3: Text buttons show state layer on hover (no bg, but visible
         * hover) */
        iui_emit_box(ctx, button_rect, corner, hover_layer);
    }

    /* Draw border if specified (for outlined buttons) */
    if (border_width > 0.f)
        iui_draw_round_outline(ctx, button_rect, corner, border_width,
                               border_color, 0);

    iui_internal_draw_text(ctx, text_pos.x, text_pos.y, label, text_color);

    /* MD3 runtime validation: track touch target (not visual bounds) */
    IUI_MD3_TRACK_BUTTON(touch_rect, corner);

    return clicked;
}
