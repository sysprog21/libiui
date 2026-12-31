#include "internal.h"

/* Text Edit Widgets */

/* Textfield color state for consistent rendering */
typedef struct {
    uint32_t bg, border, text, icon;
    float indicator_height;
} textfield_colors_t;

/* Calculate textfield colors based on state (focus, hover, disabled) */
static textfield_colors_t textfield_calc_colors(iui_context *ctx,
                                                bool has_focus,
                                                bool hovered,
                                                bool disabled)
{
    textfield_colors_t c = {
        .bg = ctx->colors.surface_container,
        .border = has_focus ? ctx->colors.primary : ctx->colors.outline,
        .text = ctx->colors.on_surface,
        .icon = ctx->colors.on_surface_variant,
        .indicator_height = has_focus ? 2.f : 1.f,
    };

    if (disabled) {
        c.bg = iui_blend_color(
            ctx->colors.surface_container,
            iui_state_layer(ctx->colors.on_surface, IUI_STATE_DISABLE_ALPHA));
        c.text = iui_state_layer(ctx->colors.on_surface, IUI_PLACEHOLDER_ALPHA);
        c.icon = iui_state_layer(ctx->colors.on_surface_variant,
                                 IUI_PLACEHOLDER_ALPHA);
        c.border = ctx->colors.outline_variant;
    } else if (hovered && !has_focus) {
        uint32_t hover_layer =
            iui_state_layer(ctx->colors.on_surface, IUI_STATE_HOVER_ALPHA);
        c.bg = iui_blend_color(ctx->colors.surface_container, hover_layer);
    }
    return c;
}

/* Draw textfield background based on style (filled or outlined) */
static void textfield_draw_background(iui_context *ctx,
                                      iui_rect_t rect,
                                      iui_textfield_style_t style,
                                      const textfield_colors_t *c)
{
    if (style == IUI_TEXTFIELD_OUTLINED) {
        iui_emit_box(ctx, rect, ctx->corner, c->border);
        iui_emit_box(ctx,
                     (iui_rect_t) {rect.x + 1, rect.y + 1, rect.width - 2,
                                   rect.height - 2},
                     ctx->corner - 1, ctx->colors.surface_container_high);
    } else {
        iui_emit_box(ctx, rect, ctx->corner, c->bg);
        iui_emit_box(
            ctx,
            (iui_rect_t) {rect.x, rect.y + rect.height - c->indicator_height,
                          rect.width, c->indicator_height},
            0.f, c->border);
    }
}

/* Draw textfield icons (leading and trailing) */
static void textfield_draw_icons(iui_context *ctx,
                                 const iui_textfield_options *opts,
                                 iui_rect_t leading_rect,
                                 iui_rect_t trailing_rect,
                                 float icon_size,
                                 uint32_t icon_color)
{
    if (opts->leading_icon != IUI_TEXTFIELD_ICON_NONE) {
        float cx = leading_rect.x + leading_rect.width * 0.5f;
        float cy = leading_rect.y + leading_rect.height * 0.5f;
        iui_draw_textfield_icon(ctx, opts->leading_icon, cx, cy,
                                icon_size * 0.8f, icon_color);
    }

    if (opts->trailing_icon != IUI_TEXTFIELD_ICON_NONE) {
        float cx = trailing_rect.x + trailing_rect.width * 0.5f;
        float cy = trailing_rect.y + trailing_rect.height * 0.5f;

        /* Trailing icon hover effect */
        if (!opts->disabled && in_rect(&trailing_rect, ctx->mouse_pos)) {
            uint32_t hover = iui_state_layer(icon_color, IUI_STATE_HOVER_ALPHA);
            iui_emit_box(ctx, trailing_rect, icon_size * 0.5f, hover);
        }
        iui_draw_textfield_icon(ctx, opts->trailing_icon, cx, cy,
                                icon_size * 0.8f, icon_color);
    }
}

/* Width of a code point as drawn: password mode shows one '*' per code point.
 * Shared by caret placement and click-to-position so both measure the same
 * glyphs.
 */
static float textfield_codepoint_width(iui_context *ctx,
                                       const char *buffer,
                                       size_t pos,
                                       size_t len,
                                       bool masked)
{
    return iui_get_codepoint_width(
        ctx, masked ? '*' : iui_utf8_decode(buffer, pos, len));
}

/* Width of the first @pos bytes of @buffer as drawn, with no length limit */
static float textfield_get_width_to_pos(iui_context *ctx,
                                        const char *buffer,
                                        size_t pos,
                                        bool masked)
{
    size_t len = strlen(buffer);
    if (pos > len)
        pos = len;
    float width = 0.f;
    for (size_t i = 0; i < pos; i = iui_utf8_next(buffer, i, len))
        width += textfield_codepoint_width(ctx, buffer, i, len, masked);
    return width;
}

/* Draw @buffer, or one '*' per code point in password mode. The mask is drawn
 * in fixed-size runs, so text of any length is fully masked.
 */
static void textfield_draw_text(iui_context *ctx,
                                float x,
                                float y,
                                const char *buffer,
                                bool masked,
                                uint32_t color)
{
    if (!masked) {
        iui_internal_draw_text(ctx, x, y, buffer, color);
        return;
    }

    size_t len = strlen(buffer), count = 0;
    for (size_t i = 0; i < len; i = iui_utf8_next(buffer, i, len))
        count++;

    char run[64];
    float star_width = iui_get_codepoint_width(ctx, '*');
    while (count > 0) {
        size_t n = count < sizeof(run) - 1 ? count : sizeof(run) - 1;
        memset(run, '*', n);
        run[n] = '\0';
        iui_internal_draw_text(ctx, x, y, run, color);
        x += star_width * (float) n;
        count -= n;
    }
}

/* Text field layout: the 56dp field, its icon hit areas and the text area
 * between them.
 */
typedef struct {
    iui_rect_t field, leading, trailing;
    float text_x, text_y, text_w;
    float icon_size;
} textfield_geom_t;

static textfield_geom_t textfield_geometry(const iui_context *ctx,
                                           const iui_textfield_options *opts)
{
    float icon_size = ctx->font_height, pad = ctx->padding;
    float leading_w =
        opts->leading_icon != IUI_TEXTFIELD_ICON_NONE ? icon_size + pad : 0.f;
    float trailing_w =
        opts->trailing_icon != IUI_TEXTFIELD_ICON_NONE ? icon_size + pad : 0.f;
    iui_rect_t field = {ctx->layout.x, ctx->layout.y, ctx->layout.width,
                        IUI_TEXTFIELD_HEIGHT};
    float icon_y = field.y + (field.height - icon_size) * 0.5f;
    return (textfield_geom_t) {
        .field = field,
        .leading = {field.x + pad * 0.5f, icon_y, icon_size, icon_size},
        .trailing = {field.x + field.width - icon_size - pad * 0.5f, icon_y,
                     icon_size, icon_size},
        .text_x = field.x + pad + leading_w,
        .text_y = field.y + (field.height - ctx->font_height) * 0.5f,
        .text_w = field.width - pad * 2.f - leading_w - trailing_w,
        .icon_size = icon_size,
    };
}

/* Find cursor position from x coordinate (nearest character snapping).
 * @ctx: Current UI context
 * @buffer: Text buffer to measure
 * @text_x_start: Starting x position of text
 * @click_x: X coordinate of mouse click
 *
 * Returns byte position in buffer closest to click_x. Uses incremental width
 * computation for O(n) complexity. Iterates by UTF-8 codepoint to ensure cursor
 * lands on valid boundaries.
 */
static size_t iui_find_cursor_from_x(iui_context *ctx,
                                     const char *buffer,
                                     float text_x_start,
                                     float click_x,
                                     bool masked)
{
    size_t len = strlen(buffer), best_pos = 0;
    if (len == 0)
        return 0;

    float best_dist = fabsf(click_x - text_x_start);
    float cumulative_x = text_x_start;
    size_t pos = 0;

    while (pos < len) {
        size_t next_pos = iui_utf8_next(buffer, pos, len);

        /* Accumulate width for this codepoint as drawn */
        cumulative_x +=
            textfield_codepoint_width(ctx, buffer, pos, len, masked);

        /* Check if this boundary is closer to click position */
        float dist = fabsf(click_x - cumulative_x);
        if (dist < best_dist) {
            best_dist = dist;
            best_pos = next_pos;
        }

        pos = next_pos;
    }
    return best_pos;
}

/* Find word boundaries around a position (UTF-8 aware).
 * Returns byte positions for start and end of word containing pos.
 */
static void iui_find_word_boundaries(const char *buffer,
                                     size_t pos,
                                     size_t *start,
                                     size_t *end)
{
    size_t len = strlen(buffer);
    if (len == 0) {
        *start = *end = 0;
        return;
    }

    /* Clamp pos to valid range and ensure at code point boundary */
    if (pos >= len)
        pos = len - 1;
    while (pos > 0 && iui_utf8_is_continuation((unsigned char) buffer[pos]))
        pos--;

    /* Find start: scan backward to find word boundary (UTF-8 aware) */
    *start = pos;
    while (*start > 0) {
        size_t prev = iui_utf8_prev(buffer, *start);
        uint32_t cp = iui_utf8_decode(buffer, prev, len);
        if (!iui_utf8_is_word_char(cp))
            break;
        *start = prev;
    }

    /* Find end: scan forward to find word boundary (UTF-8 aware) */
    *end = pos;
    while (*end < len) {
        uint32_t cp = iui_utf8_decode(buffer, *end, len);
        if (!iui_utf8_is_word_char(cp))
            break;
        *end = iui_utf8_next(buffer, *end, len);
    }

    /* If landed on non-word char, select the single code point */
    if (*start == *end && len > 0)
        *end = iui_utf8_next(buffer, *start, len);
}

static void textfield_select_click(const char *buffer,
                                   size_t len,
                                   iui_edit_state *state,
                                   size_t click_pos)
{
    /* Double/triple click detection based on click count and position */
    size_t previous = state->last_click_pos;
    size_t distance =
        click_pos > previous ? click_pos - previous : previous - click_pos;
    state->is_dragging = false;
    if (state->last_click_count >= 2 && distance < 3) {
        /* Triple click: select all */
        state->selection_start = 0;
        state->selection_end = len;
        state->cursor = len;
        state->last_click_count = 0;
    } else if (state->last_click_count == 1 && distance < 3) {
        /* Double click: select word */
        iui_find_word_boundaries(buffer, click_pos, &state->selection_start,
                                 &state->selection_end);
        state->cursor = state->selection_end;
        state->last_click_count = 2;
    } else {
        /* Single click: position cursor */
        state->cursor = click_pos;
        state->selection_start = click_pos;
        state->selection_end = click_pos;
        state->last_click_count = 1;
        state->last_click_pos = click_pos;
        state->is_dragging = true;
    }
    /* Reset timing for next click detection */
    state->last_click_time = 0.f;
}

static void textfield_update_drag(iui_context *ctx,
                                  const char *buffer,
                                  iui_edit_state *state,
                                  float text_x,
                                  bool focused,
                                  bool masked)
{
    if (!focused || !(ctx->mouse_held & IUI_MOUSE_LEFT)) {
        state->is_dragging = false;
        return;
    }
    if (!state->is_dragging)
        return;

    size_t anchor = state->last_click_pos;
    size_t pos = iui_find_cursor_from_x(
        ctx, buffer, text_x, ctx->mouse_pos.x + state->scroll_offset, masked);
    state->cursor = pos;
    state->selection_start = pos < anchor ? pos : anchor;
    state->selection_end = pos < anchor ? anchor : pos;
}

/* Pointer input: icon clicks, focus changes and click/drag selection.
 * Returns whether the field has focus afterwards.
 */
static bool textfield_pointer(iui_context *ctx,
                              const char *buffer,
                              size_t len,
                              iui_edit_state *state,
                              const iui_textfield_options *opts,
                              const textfield_geom_t *g,
                              iui_textfield_result *result)
{
    bool input_allowed = !iui_modal_blocks_input(ctx);
    bool pressed = input_allowed && (ctx->mouse_pressed & IUI_MOUSE_LEFT);
    bool has_focus = input_allowed && ctx->focused_edit == buffer;
    bool hovered = input_allowed && in_rect(&g->field, ctx->mouse_pos);

    if (opts->disabled) {
        /* A field disabled while focused gives up its focus */
        if (has_focus)
            ctx->focused_edit = NULL;
        state->is_dragging = false;
        return false;
    }

    if (pressed) {
        result->leading_icon_clicked =
            opts->leading_icon != IUI_TEXTFIELD_ICON_NONE &&
            in_rect(&g->leading, ctx->mouse_pos);
        result->trailing_icon_clicked =
            opts->trailing_icon != IUI_TEXTFIELD_ICON_NONE &&
            in_rect(&g->trailing, ctx->mouse_pos);
    }

    if (pressed && hovered && !result->leading_icon_clicked &&
        !result->trailing_icon_clicked) {
        ctx->focused_edit = buffer;
        has_focus = true;
        ctx->cursor_blink = 0.f;
        size_t pos = iui_find_cursor_from_x(
            ctx, buffer, g->text_x, ctx->mouse_pos.x + state->scroll_offset,
            opts->password_mode);
        textfield_select_click(buffer, len, state, pos);
    } else if (pressed && !hovered && has_focus) {
        ctx->focused_edit = NULL;
        has_focus = false;
        state->is_dragging = false;
    }

    textfield_update_drag(ctx, buffer, state, g->text_x, has_focus,
                          opts->password_mode);
    return has_focus;
}

/* Scroll so the cursor stays inside the text area */
static void textfield_scroll_to_cursor(iui_context *ctx,
                                       const char *buffer,
                                       iui_edit_state *state,
                                       float text_w,
                                       bool masked)
{
    float x = textfield_get_width_to_pos(ctx, buffer, state->cursor, masked);
    if (x < state->scroll_offset)
        state->scroll_offset = x;
    if (x > state->scroll_offset + text_w)
        state->scroll_offset = x - text_w;
}

/* Draw the selection highlight, text (or placeholder) and caret */
static void textfield_draw_content(iui_context *ctx,
                                   const char *buffer,
                                   const iui_edit_state *state,
                                   const iui_textfield_options *opts,
                                   const textfield_geom_t *g,
                                   bool has_focus,
                                   uint32_t text_color)
{
    bool masked = opts->password_mode;
    float x = g->text_x - state->scroll_offset;
    float area_end = g->text_x + g->text_w;

    /* MD3 selection: primary at 40% when focused, 20% otherwise */
    if (state->selection_start != state->selection_end) {
        float start = x + textfield_get_width_to_pos(
                              ctx, buffer, state->selection_start, masked);
        float end = x + textfield_get_width_to_pos(
                            ctx, buffer, state->selection_end, masked);
        float visible_start = fmaxf(start, g->text_x);
        float visible_end = fminf(end, area_end);
        if (visible_end > visible_start) {
            uint8_t alpha =
                has_focus ? IUI_SELECTION_ALPHA : (IUI_SELECTION_ALPHA / 2);
            iui_emit_box(
                ctx,
                (iui_rect_t) {visible_start, g->text_y,
                              visible_end - visible_start, ctx->font_height},
                0.f, iui_state_layer(ctx->colors.primary, alpha));
        }
    }

    if (buffer[0] == '\0' && opts->placeholder) {
        iui_internal_draw_text(
            ctx, g->text_x, g->text_y, opts->placeholder,
            iui_state_layer(ctx->colors.on_surface, IUI_PLACEHOLDER_ALPHA));
    } else {
        textfield_draw_text(ctx, x, g->text_y, buffer, masked, text_color);
    }

    if (has_focus && !opts->disabled && ctx->cursor_blink < 0.5f) {
        float caret =
            x + textfield_get_width_to_pos(ctx, buffer, state->cursor, masked);
        if (caret >= g->text_x && caret <= area_end) {
            iui_emit_box(
                ctx,
                (iui_rect_t) {caret, g->text_y, IUI_TEXTFIELD_CURSOR_WIDTH,
                              ctx->font_height},
                0.f, ctx->colors.primary);
        }
    }
}

iui_textfield_result iui_textfield(iui_context *ctx,
                                   char *buffer,
                                   size_t size,
                                   iui_edit_state *state,
                                   const iui_textfield_options *options)
{
    iui_textfield_result result = {0};

    if (!ctx || !ctx->current_window || !state ||
        !iui_edit_buffer_valid(buffer, size))
        return result;

    /* Register this text field for per-frame tracking */
    iui_register_textfield(ctx, buffer);

    iui_textfield_options opts =
        options ? *options : (iui_textfield_options) {0};
    bool masked = opts.password_mode;
    size_t len = strlen(buffer);
    iui_edit_clamp(buffer, len, state);

    /* Track time since last click for multi-click detection */
    state->last_click_time += ctx->delta_time;
    if (state->last_click_time > IUI_DOUBLE_CLICK_TIME)
        state->last_click_count = 0;

    textfield_geom_t g = textfield_geometry(ctx, &opts);

    /* Clamp the scroll offset to the current text width */
    float max_scroll = fmaxf(
        0.f, textfield_get_width_to_pos(ctx, buffer, len, masked) - g.text_w);
    state->scroll_offset = clamp_float(0.f, max_scroll, state->scroll_offset);

    bool has_focus =
        textfield_pointer(ctx, buffer, len, state, &opts, &g, &result);
    bool editable = has_focus && !opts.read_only;

    if (editable) {
        result.submitted = ctx->key_pressed == IUI_KEY_ENTER;
        result.value_changed = iui_edit_process(ctx, buffer, size, state);
        if (ctx->key_pressed != IUI_KEY_NONE || ctx->char_input != 0)
            ctx->cursor_blink = 0.f;
    }
    if (has_focus)
        textfield_scroll_to_cursor(ctx, buffer, state, g.text_w, masked);

    bool hovered =
        !iui_modal_blocks_input(ctx) && in_rect(&g.field, ctx->mouse_pos);
    textfield_colors_t colors =
        textfield_calc_colors(ctx, has_focus, hovered, opts.disabled);
    textfield_draw_background(ctx, g.field, opts.style, &colors);
    textfield_draw_icons(ctx, &opts, g.leading, g.trailing, g.icon_size,
                         colors.icon);
    iui_edit_normalize(state);
    textfield_draw_content(ctx, buffer, state, &opts, &g, has_focus,
                           colors.text);

    iui_newline(ctx);

    /* Only clear input if this field consumed it */
    if (editable) {
        ctx->key_pressed = 0;
        ctx->char_input = 0;
    }

    /* MD3 runtime validation: track rendered textfield dimensions */
    iui_md3_track(IUI_MD3_COMP_TEXTFIELD, g.field, ctx->corner);

    return result;
}

/* Toggle Widget Helper - shared logic for checkbox and radio */

typedef void (*iui_toggle_draw_fn)(iui_context *ctx,
                                   iui_rect_t widget_rect,
                                   float corner,
                                   bool is_focused,
                                   bool is_active,
                                   void *user_data);

static void checkbox_draw(iui_context *ctx,
                          iui_rect_t widget_rect,
                          float corner,
                          bool is_focused,
                          bool is_active,
                          void *user_data)
{
    (void) user_data;
    if (is_active) {
        uint32_t bg_color = ctx->colors.primary;
        if (is_focused) {
            uint32_t focus_layer =
                iui_state_layer(ctx->colors.on_primary, IUI_STATE_FOCUS_ALPHA);
            bg_color = iui_blend_color(bg_color, focus_layer);
        }
        iui_emit_box(ctx, widget_rect, corner, bg_color);
        float mark_margin = widget_rect.width * 0.25f;
        iui_emit_box(ctx,
                     (iui_rect_t) {widget_rect.x + mark_margin,
                                   widget_rect.y + mark_margin,
                                   widget_rect.width - mark_margin * 2,
                                   widget_rect.height - mark_margin * 2},
                     corner * 0.5f, ctx->colors.on_primary);
    } else {
        uint32_t bg_color = ctx->colors.surface_container;
        if (is_focused) {
            uint32_t focus_layer =
                iui_state_layer(ctx->colors.primary, IUI_STATE_FOCUS_ALPHA);
            bg_color = iui_blend_color(bg_color, focus_layer);
        }
        iui_emit_box(ctx, widget_rect, corner, bg_color);
    }
}

static void radio_draw(iui_context *ctx,
                       iui_rect_t widget_rect,
                       float corner,
                       bool is_focused,
                       bool is_active,
                       void *user_data)
{
    (void) user_data;
    uint32_t bg_color =
        is_active ? ctx->colors.primary : ctx->colors.surface_container;
    if (is_focused) {
        uint32_t focus_layer = iui_state_layer(
            is_active ? ctx->colors.on_primary : ctx->colors.primary,
            IUI_STATE_FOCUS_ALPHA);
        bg_color = iui_blend_color(bg_color, focus_layer);
    }
    iui_emit_box(ctx, widget_rect, corner, bg_color);

    if (is_active) {
        float dot_size = widget_rect.width * 0.5f;
        float dot_margin = (widget_rect.width - dot_size) * 0.5f;
        iui_emit_box(
            ctx,
            (iui_rect_t) {widget_rect.x + dot_margin,
                          widget_rect.y + dot_margin, dot_size, dot_size},
            dot_size * 0.5f, ctx->colors.on_primary);
    }
}

static bool toggle_base(iui_context *ctx,
                        const char *label,
                        iui_rect_t widget_rect,
                        iui_rect_t hit_rect,
                        float corner,
                        void *value,
                        int radio_value,
                        bool is_radio,
                        iui_toggle_draw_fn draw_fn,
                        void *draw_user_data)
{
    uint32_t widget_id = iui_widget_register(ctx, label, widget_rect);
    bool is_focused = iui_widget_is_focused(ctx, widget_id);

    iui_state_t state = iui_get_component_state(ctx, hit_rect, false);
    bool should_toggle = (state == IUI_STATE_PRESSED);
    if (is_focused && (ctx->key_pressed == IUI_KEY_ENTER)) {
        should_toggle = true;
        ctx->key_pressed = IUI_KEY_NONE;
    }

    bool toggled = false;
    bool is_active = false;

    if (should_toggle) {
        toggled = true;
        if (is_radio) {
            *(int *) value = radio_value;
        } else {
            *(bool *) value = !(*(bool *) value);
        }
    }

    if (is_radio) {
        is_active = (*(int *) value == radio_value);
    } else {
        is_active = *(bool *) value;
    }

    if (is_focused)
        iui_draw_focus_ring(ctx, widget_rect, corner);

    draw_fn(ctx, widget_rect, corner, is_focused, is_active, draw_user_data);

    float text_x = widget_rect.x + widget_rect.width + ctx->padding;
    float text_y = ctx->layout.y + (ctx->row_height - ctx->font_height) * 0.5f;
    iui_internal_draw_text(ctx, text_x, text_y, label, ctx->colors.on_surface);

    iui_newline(ctx);
    return toggled;
}

/* Switch Widget */

/* @on_icon: optional "check" glyph
 * @off_icon: optional "x" glyph
 */
bool iui_switch(iui_context *ctx,
                const char *label,
                bool *value,
                const char *on_icon,
                const char *off_icon)
{
    if (!ctx || !ctx->current_window || !label || !value)
        return false;

    bool toggled = false;

    /* Calculate switch dimensions using MD3 proportions scaled to row
     *
     * MD3 spec: 52x32dp (ratio 1.625:1), thumb 24dp (ratio 0.75)
     *
     * Scale to fit within row_height for responsive layouts
     */
    float switch_track_height = fminf(IUI_SWITCH_TRACK_HEIGHT, ctx->row_height);
    float switch_width = switch_track_height *
                         (IUI_SWITCH_TRACK_WIDTH / IUI_SWITCH_TRACK_HEIGHT);
    float switch_height = switch_track_height;

    /* Position the switch track (centered vertically within row) */
    iui_rect_t track_rect = {
        .x = ctx->layout.x + ctx->layout.width - switch_width - ctx->padding,
        .y = ctx->layout.y + (ctx->row_height - switch_height) * 0.5f,
        .width = switch_width,
        .height = switch_height,
    };

    /* Register as focusable widget for keyboard navigation */
    float corner = switch_track_height * 0.5f; /* Full round corners */
    uint32_t widget_id = iui_widget_register(ctx, label, track_rect);
    bool is_focused = iui_widget_is_focused(ctx, widget_id);

    /* Expand touch target for accessibility (48dp minimum per MD3) */
    iui_rect_t touch_rect = track_rect;
    iui_expand_touch_target_h(&touch_rect, IUI_SWITCH_TOUCH_TARGET);
    if (touch_rect.height > ctx->row_height) {
        touch_rect.y = ctx->layout.y;
        touch_rect.height = ctx->row_height;
    }

    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* Calculate thumb position based on state (off = left, on = right)
     *
     * MD3: thumb is 24dp within 32dp height track (ratio 0.75)
     */
    float thumb_size =
        switch_track_height * (IUI_SWITCH_THUMB_SIZE / IUI_SWITCH_TRACK_HEIGHT);
    float thumb_margin = (switch_height - thumb_size) * 0.5f;
    float thumb_x_off = track_rect.x + thumb_margin;
    float thumb_x_on =
        track_rect.x + track_rect.width - thumb_size - thumb_margin;

    /* Toggle on click or keyboard activation */
    bool should_toggle = (state == IUI_STATE_PRESSED);
    if (is_focused && (ctx->key_pressed == IUI_KEY_ENTER)) {
        should_toggle = true;
        ctx->key_pressed = IUI_KEY_NONE; /* Consume key */
    }

    if (should_toggle) {
        *value = !(*value);
        toggled = true;
        /* Animation setup for smooth transition */
        ctx->animation = (iui_animation) {
            .value_key0 = *value ? thumb_x_on : thumb_x_off,
            .value_key1 = *value ? thumb_x_off : thumb_x_on,
            .widget = value,
        };
    }

    /* Calculate current thumb position with animation */
    float thumb_x = *value ? thumb_x_on : thumb_x_off;
    uint32_t track_color =
        *value ? ctx->colors.primary : ctx->colors.surface_container;

    if (ctx->animation.widget == value) {
        float t = ctx->animation.t;
        if (t < 1.f) {
            /* Animate thumb position from off to on or on to off */
            thumb_x =
                lerp_float(thumb_x_off, thumb_x_on, *value ? t : (1.f - t));
            /* Animate track color */
            uint32_t start_color =
                !(*value) ? ctx->colors.primary : ctx->colors.surface_container;
            uint32_t end_color =
                *value ? ctx->colors.primary : ctx->colors.surface_container;
            track_color =
                lerp_color(start_color, end_color, *value ? t : (1.f - t));
        } else {
            /* Animation complete, reset */
            ctx->animation.widget = NULL;
        }
    }

    /* Apply focus state layer and draw focus ring when focused */
    if (is_focused) {
        uint32_t focus_layer =
            iui_state_layer(ctx->colors.primary, IUI_STATE_FOCUS_ALPHA);
        track_color = iui_blend_color(track_color, focus_layer);
        iui_draw_focus_ring(ctx, track_rect, corner);
    }

    /* Draw track (MD3: filled track when on, surface_variant when off) */
    iui_emit_box(ctx,
                 (iui_rect_t) {track_rect.x, track_rect.y, track_rect.width,
                               switch_track_height},
                 corner, track_color);

    /* Draw thumb (filled circle) */
    float thumb_y = track_rect.y + thumb_margin;
    uint32_t thumb_color =
        *value ? ctx->colors.on_primary : ctx->colors.outline;
    iui_emit_box(ctx, (iui_rect_t) {thumb_x, thumb_y, thumb_size, thumb_size},
                 thumb_size * 0.5f, thumb_color);

    /* Optionally draw icons inside thumb (scale to fit within thumb) */
    if ((*value && on_icon) || (!(*value) && off_icon)) {
        const char *icon_text = *value ? on_icon : off_icon;
        float icon_width = iui_get_text_width(ctx, icon_text);

        /* Center icon within thumb; use smaller thumb_size and font_height for
         * vertical centering
         */
        float icon_h = fminf(thumb_size, ctx->font_height);
        float icon_x = thumb_x + (thumb_size - icon_width) * 0.5f;
        float icon_y = thumb_y + (thumb_size - icon_h) * 0.5f;
        uint32_t icon_color =
            *value ? ctx->colors.primary : ctx->colors.on_surface;
        iui_internal_draw_text(ctx, icon_x, icon_y, icon_text, icon_color);
    }

    /* Draw label to the left (centered vertically within row) */
    float text_y = ctx->layout.y + (ctx->row_height - ctx->font_height) * 0.5f;
    iui_internal_draw_text(ctx, ctx->layout.x, text_y, label,
                           ctx->colors.on_surface);

    /* MD3 runtime validation: track touch target (not visual bounds) */
    iui_md3_track(IUI_MD3_COMP_SWITCH, touch_rect, corner);

    iui_newline(ctx);
    return toggled;
}


/* Checkbox and Radio Widgets */

bool iui_checkbox(iui_context *ctx, const char *label, bool *checked)
{
    if (!ctx || !ctx->current_window || !label || !checked)
        return false;

    float box_size = ctx->font_height;
    float corner = box_size * 0.15f;
    iui_rect_t box_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y + (ctx->row_height - box_size) * 0.5f,
        .width = box_size,
        .height = box_size,
    };

    iui_rect_t hit_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = ctx->row_height,
    };

    /* Track component for MD3 validation */
    iui_md3_track(IUI_MD3_COMP_CHECKBOX, hit_rect, corner);

    return toggle_base(ctx, label, box_rect, hit_rect, corner, checked, 0,
                       false, checkbox_draw, NULL);
}

bool iui_radio(iui_context *ctx,
               const char *label,
               int *group_value,
               int button_value)
{
    if (!ctx || !ctx->current_window || !label || !group_value)
        return false;

    float circle_size = ctx->font_height;
    float corner = circle_size * 0.5f; /* Full circle */
    iui_rect_t circle_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y + (ctx->row_height - circle_size) * 0.5f,
        .width = circle_size,
        .height = circle_size,
    };

    iui_rect_t hit_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = ctx->row_height,
    };

    /* Track component for MD3 validation */
    iui_md3_track(IUI_MD3_COMP_RADIO, hit_rect, corner);

    return toggle_base(ctx, label, circle_rect, hit_rect, corner, group_value,
                       button_value, true, radio_draw, NULL);
}

/* Exposed Dropdown Menu Implementation
 *
 * Reference: https://m3.material.io/components/menus
 *
 * TextField-style component that reveals a menu of options
 */



bool iui_dropdown(iui_context *ctx, const iui_dropdown_options *options)
{
    if (!ctx || !ctx->current_window || !options || !options->options ||
        options->option_count <= 0 || !options->selected_index)
        return false;

    bool selection_changed = false;
    int selected = *options->selected_index;

    /* Clamp selected index to valid range */
    if (selected < 0) {
        selected = 0;
        *options->selected_index = selected;
    }
    if (selected >= options->option_count) {
        selected = options->option_count - 1;
        *options->selected_index = selected;
    }

    /* Calculate dropdown field rect */
    float field_h = IUI_DROPDOWN_HEIGHT;
    float corner = IUI_DROPDOWN_CORNER_RADIUS;
    float padding = ctx->spacing.md;      /* 16dp standard padding */
    float icon_size = IUI_MENU_ICON_SIZE; /* 24dp standard icon size */

    iui_rect_t field_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = field_h,
    };

    /* The selection pointer identifies this dropdown, so two dropdowns on
     * screen never draw or close each other's menu.
     */
    const void *owner = options->selected_index;

    bool is_open = iui_overlay_modal_owns(ctx, owner);
    if (is_open)
        iui_overlay_modal_begin(ctx, "dropdown_menu_modal", owner);

    iui_state_t state =
        iui_get_component_state(ctx, field_rect, options->disabled);
    bool draw_menu = is_open;
    if (is_open && (options->disabled || state == IUI_STATE_PRESSED)) {
        if (state == IUI_STATE_PRESSED)
            iui_consume_left_click(ctx);
        iui_overlay_modal_release(ctx, owner);
        is_open = false;
        draw_menu = false;
    } else if (!is_open && state == IUI_STATE_PRESSED) {
        iui_consume_left_click(ctx);
        if (iui_overlay_modal_begin(ctx, "dropdown_menu_modal", owner)) {
            iui_overlay_modal_end(ctx, owner);
            is_open = true;
        }
    }

    /* Draw field background */
    uint32_t bg_color =
        options->disabled ? iui_state_layer(ctx->colors.surface_container_high,
                                            IUI_STATE_DISABLE_ALPHA)
                          : ctx->colors.surface_container_highest;
    iui_emit_box(ctx, field_rect, corner, bg_color);

    /* Draw underline indicator for filled style */
    if (!is_open) {
        uint32_t line_color = options->disabled
                                  ? iui_state_layer(ctx->colors.on_surface,
                                                    IUI_STATE_DISABLE_ALPHA)
                                  : ctx->colors.on_surface_variant;
        iui_rect_t underline = {field_rect.x, field_rect.y + field_h - 1.f,
                                field_rect.width, 1.f};
        iui_emit_box(ctx, underline, 0.f, line_color);
    } else {
        /* Draw active indicator (2px primary underline) */
        iui_rect_t underline = {field_rect.x, field_rect.y + field_h - 2.f,
                                field_rect.width, 2.f};
        iui_emit_box(ctx, underline, 0.f, ctx->colors.primary);
    }

    /* Draw state layer */
    if (!options->disabled && iui_state_is_interactive(state)) {
        uint32_t layer_color =
            iui_state_layer(ctx->colors.on_surface, iui_state_get_alpha(state));
        iui_emit_box(ctx, field_rect, corner, layer_color);
    }

    /* Draw floating label */
    if (options->label) {
        uint32_t label_color =
            options->disabled ? iui_state_layer(ctx->colors.on_surface_variant,
                                                IUI_STATE_DISABLE_ALPHA)
                              : (is_open ? ctx->colors.primary
                                         : ctx->colors.on_surface_variant);
        /* Label floats above when there's a selection */
        float label_y = field_rect.y + 8.f;
        iui_internal_draw_text(ctx, field_rect.x + padding, label_y,
                               options->label, label_color);
    }

    /* Draw selected value text */
    uint32_t text_color =
        options->disabled
            ? iui_state_layer(ctx->colors.on_surface, IUI_STATE_DISABLE_ALPHA)
            : ctx->colors.on_surface;
    float text_y = field_rect.y + field_h - padding - ctx->font_height;
    if (selected >= 0 && selected < options->option_count) {
        iui_internal_draw_text(ctx, field_rect.x + padding, text_y,
                               options->options[selected], text_color);
    }

    /* Draw dropdown arrow icon */
    float arrow_x =
        field_rect.x + field_rect.width - padding - icon_size * 0.5f;
    float arrow_cy = field_rect.y + field_h * 0.5f;
    const char *arrow_icon = is_open ? "arrow_up" : "arrow_down";
    uint32_t icon_color = options->disabled
                              ? iui_state_layer(ctx->colors.on_surface_variant,
                                                IUI_STATE_DISABLE_ALPHA)
                              : ctx->colors.on_surface_variant;
    iui_draw_icon(ctx, arrow_x, arrow_cy, icon_size, arrow_icon, icon_color);

    if (draw_menu) {
        /* Calculate menu height (capped at max) */
        float item_h = IUI_DROPDOWN_ITEM_HEIGHT;
        float menu_h = options->option_count * item_h;
        if (menu_h > IUI_DROPDOWN_MENU_MAX_HEIGHT)
            menu_h = IUI_DROPDOWN_MENU_MAX_HEIGHT;

        iui_rect_t menu_rect = {field_rect.x, field_rect.y + field_h,
                                field_rect.width, menu_h};
        iui_register_blocking_region(ctx, menu_rect);

        /* Draw menu shadow and background */
        iui_draw_shadow(ctx, menu_rect, corner, IUI_ELEVATION_3);
        iui_emit_box(ctx, menu_rect, corner, ctx->colors.surface_container);

        /* Draw menu items */
        for (int i = 0; i < options->option_count; i++) {
            float item_y = menu_rect.y + i * item_h;
            iui_rect_t item_rect = {menu_rect.x, item_y, menu_rect.width,
                                    item_h};

            iui_state_t item_state =
                iui_get_component_state(ctx, item_rect, false);

            /* Draw selection/hover background */
            if (i == selected) {
                /* Selected item has subtle background */
                iui_emit_box(ctx, item_rect, 0.f,
                             ctx->colors.secondary_container);
            } else if (iui_state_is_interactive(item_state)) {
                uint32_t layer_color = iui_state_layer(
                    ctx->colors.on_surface, iui_state_get_alpha(item_state));
                iui_emit_box(ctx, item_rect, 0.f, layer_color);
            }

            /* Draw item text */
            float item_text_y = item_y + (item_h - ctx->font_height) * 0.5f;
            uint32_t item_text_color = (i == selected)
                                           ? ctx->colors.on_secondary_container
                                           : ctx->colors.on_surface;
            iui_internal_draw_text(ctx, menu_rect.x + padding, item_text_y,
                                   options->options[i], item_text_color);

            /* Handle item click */
            if (item_state == IUI_STATE_PRESSED &&
                in_rect(&menu_rect, ctx->mouse_pos)) {
                *options->selected_index = i;
                selection_changed = (i != selected);
                iui_consume_left_click(ctx);
                iui_overlay_modal_release(ctx, owner);
            }
        }

        /* Only the top owner handles clicks outside its menu */
        if ((ctx->mouse_pressed & IUI_MOUSE_LEFT) &&
            iui_overlay_modal_is_top(ctx, owner) &&
            !in_rect(&menu_rect, ctx->mouse_pos) &&
            !in_rect(&field_rect, ctx->mouse_pos)) {
            iui_consume_left_click(ctx);
            iui_overlay_modal_release(ctx, owner);
        }

        iui_overlay_modal_end(ctx, owner);
    }

    /* Draw helper text if provided */
    if (options->helper_text) {
        uint32_t helper_color =
            options->disabled ? iui_state_layer(ctx->colors.on_surface_variant,
                                                IUI_STATE_DISABLE_ALPHA)
                              : ctx->colors.on_surface_variant;
        float helper_y = field_rect.y + field_h + 4.f;
        iui_internal_draw_text(ctx, field_rect.x + padding, helper_y,
                               options->helper_text, helper_color);
    }

    /* Advance layout */
    float total_h = field_h;
    if (options->helper_text)
        total_h += ctx->font_height + 4.f;
    ctx->layout.y += total_h + ctx->padding;

    return selection_changed;
}
