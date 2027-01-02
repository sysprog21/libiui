#include <limits.h>

#include "internal.h"

/* Text Edit Widgets */

/* Textfield color state for consistent rendering */
typedef struct {
    uint32_t bg, border, text, icon;
    float indicator_height;
} textfield_colors_t;

/* Calculate textfield colors based on state (focus, hover, disabled, error) */
static textfield_colors_t textfield_calc_colors(iui_context *ctx,
                                                bool has_focus,
                                                bool hovered,
                                                bool disabled,
                                                bool error)
{
    textfield_colors_t c = {
        .bg = ctx->colors.surface_container,
        .border = error       ? ctx->colors.error
                  : has_focus ? ctx->colors.primary
                              : ctx->colors.outline,
        .text = ctx->colors.on_surface,
        .icon = ctx->colors.on_surface_variant,
        .indicator_height = has_focus ? 2.f : 1.f,
    };

    if (disabled) {
        c.bg = iui_blend_color(ctx->colors.surface_container,
                               iui_dimmed(ctx->colors.on_surface));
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

/* Corner radius of @field: the context's corner moved by the small token */
static float textfield_corner(const iui_context *ctx, iui_rect_t field)
{
    return iui_shape_fit(IUI_SHAPE_CORNER(ctx, ctx->corner, small), field);
}

/* Draw textfield background based on style (filled or outlined) */
static void textfield_draw_background(iui_context *ctx,
                                      iui_rect_t rect,
                                      float corner,
                                      iui_textfield_style_t style,
                                      const textfield_colors_t *c)
{
    if (style == IUI_TEXTFIELD_OUTLINED) {
        iui_emit_box(ctx, rect, corner, c->border);
        iui_emit_box(ctx,
                     (iui_rect_t) {rect.x + 1, rect.y + 1, rect.width - 2,
                                   rect.height - 2},
                     fmaxf(corner - 1, 0.f),
                     ctx->colors.surface_container_high);
    } else {
        iui_emit_box(ctx, rect, corner, c->bg);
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

        /* Trailing icon hover effect, unless a surface above takes the input */
        if (!opts->disabled && iui_pointer_in(ctx, trailing_rect)) {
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

/* Draw @buffer, or one '*' per code point in password mode. The mask is drawn
 * in fixed-size runs, so text of any length is fully masked.
 */
static void textfield_draw_text(iui_context *ctx,
                                float x,
                                float y,
                                const char *buffer,
                                size_t len,
                                bool masked,
                                uint32_t color)
{
    if (!masked) {
        iui_internal_draw_text(ctx, x, y, buffer, color);
        return;
    }

    size_t count = 0;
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
        .text_y = field.y + (field.height - iui_text_line_height(ctx)) * 0.5f,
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

    /* Clamp pos to the last code point */
    pos = iui_utf8_clamp_pos(buffer, pos < len ? pos : len - 1, len);

    /* Extend to the word boundaries on both sides (UTF-8 aware) */
    *start = iui_utf8_word_start(buffer, len, pos);
    *end = iui_utf8_word_end(buffer, len, pos);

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
 * Returns whether the field has focus afterwards; *@hovered tells whether the
 * pointer is over it with nothing above it taking the input.
 */
static bool textfield_pointer(iui_context *ctx,
                              const char *buffer,
                              size_t len,
                              iui_edit_state *state,
                              const iui_textfield_options *opts,
                              const textfield_geom_t *g,
                              iui_value_result *result,
                              bool *hovered_out)
{
    bool pressed =
        (ctx->mouse_pressed & IUI_MOUSE_LEFT) && !iui_modal_blocks_input(ctx);
    bool has_focus = iui_edit_has_focus(ctx, buffer);
    /* A modal or a surface above the field (standard sheet) takes the press */
    bool hovered = iui_pointer_in(ctx, g->field);
    *hovered_out = hovered;

    if (opts->disabled) {
        /* A field disabled while focused gives up its focus */
        if (has_focus)
            ctx->focused_edit = NULL;
        state->is_dragging = false;
        return false;
    }

    if (pressed) {
        state->leading_icon_clicked =
            opts->leading_icon != IUI_TEXTFIELD_ICON_NONE &&
            iui_pointer_in(ctx, g->leading);
        state->trailing_icon_clicked =
            opts->trailing_icon != IUI_TEXTFIELD_ICON_NONE &&
            iui_pointer_in(ctx, g->trailing);
    }

    if (pressed && hovered && !state->leading_icon_clicked &&
        !state->trailing_icon_clicked) {
        result->activated = true;
        ctx->focused_edit = buffer;
        has_focus = true;
        ctx->cursor_blink = 0.f;
        size_t pos = iui_find_cursor_from_x(
            ctx, buffer, g->text_x,
            ctx->left_press_pos.x + state->scroll_offset, opts->password_mode);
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

/* Scroll so the cursor, @x into the text, stays inside the text area */
static void textfield_scroll_to_cursor(iui_edit_state *state,
                                       float x,
                                       float text_w)
{
    if (x < state->scroll_offset)
        state->scroll_offset = x;
    if (x > state->scroll_offset + text_w)
        state->scroll_offset = x - text_w;
}

/* Draw the selection highlight, text (or placeholder) and caret. @at holds the
 * widths of the text before the cursor and the selection start and end.
 */
static void textfield_draw_content(iui_context *ctx,
                                   const char *buffer,
                                   size_t len,
                                   const iui_edit_state *state,
                                   const iui_textfield_options *opts,
                                   const textfield_geom_t *g,
                                   bool has_focus,
                                   uint32_t text_color,
                                   const float at[3])
{
    bool masked = opts->password_mode;
    float x = g->text_x - state->scroll_offset;
    float area_end = g->text_x + g->text_w;

    /* MD3 selection: primary at 40% when focused, 20% otherwise */
    if (state->selection_start != state->selection_end) {
        float start = x + at[1];
        float end = x + at[2];
        float visible_start = fmaxf(start, g->text_x);
        float visible_end = fminf(end, area_end);
        if (visible_end > visible_start) {
            uint8_t alpha =
                has_focus ? IUI_SELECTION_ALPHA : (IUI_SELECTION_ALPHA / 2);
            iui_emit_box(ctx,
                         (iui_rect_t) {visible_start, g->text_y,
                                       visible_end - visible_start,
                                       iui_text_line_height(ctx)},
                         0.f, iui_state_layer(ctx->colors.primary, alpha));
        }
    }

    /* Keep scrolled or long text inside the text area, off the icons and the
     * border. A full clip stack draws it unclipped rather than not at all.
     */
    bool clipped = iui_push_clip(
        ctx, (iui_rect_t) {g->text_x, g->field.y, g->text_w, g->field.height});
    if (buffer[0] == '\0' && opts->placeholder) {
        iui_internal_draw_text(
            ctx, g->text_x, g->text_y, opts->placeholder,
            iui_state_layer(ctx->colors.on_surface, IUI_PLACEHOLDER_ALPHA));
    } else {
        textfield_draw_text(ctx, x, g->text_y, buffer, len, masked, text_color);
    }
    if (clipped)
        iui_pop_clip(ctx);

    if (has_focus && !opts->disabled && ctx->cursor_blink < 0.5f) {
        float caret = x + at[0];
        if (caret >= g->text_x && caret <= area_end) {
            iui_emit_box(
                ctx,
                (iui_rect_t) {caret, g->text_y, IUI_TEXTFIELD_CURSOR_WIDTH,
                              iui_text_line_height(ctx)},
                0.f, ctx->colors.primary);
        }
    }
}

/* Code points of the @len bytes of @buffer, at most INT_MAX */
static int textfield_codepoints(const char *buffer, size_t len)
{
    int n = 0;
    for (size_t pos = 0; pos < len && n < INT_MAX;
         pos = iui_utf8_next(buffer, pos, len))
        n++;
    return n;
}

/* The row below @field: the error text, else the supporting text, at the left
 * and the "n/max" counter at the right. Drawn in the error color in the error
 * state, dimmed when disabled.
 */
static void textfield_draw_supporting(iui_context *ctx,
                                      const iui_textfield_options *opts,
                                      iui_rect_t field,
                                      int count,
                                      bool error)
{
    const char *note =
        opts->error_text ? opts->error_text : opts->supporting_text;
    uint32_t color = error ? ctx->colors.error : ctx->colors.on_surface_variant;
    color = iui_dim_if_disabled(color, opts->disabled);
    float pad = IUI_TEXTFIELD_SUPPORTING_PADDING_H;
    float y = field.y + field.height + IUI_TEXTFIELD_SUPPORTING_GAP;
    float left = field.x + pad, right = field.x + field.width - pad;

    if (opts->counter_max > 0) {
        char text[24];
        iui_format(text, sizeof(text), "%d/%d", count, opts->counter_max);
        float w = iui_get_text_width(ctx, text);
        if (w <= right - left) {
            iui_internal_draw_text(ctx, right - w, y, text, color);
            right -= w + pad;
        }
    }
    if (note && right > left) {
        /* A pixel of margin above and below keeps the stroke ends of glyphs */
        bool clipped =
            iui_push_clip(ctx, (iui_rect_t) {left, y - 1.f, right - left,
                                             iui_text_line_height(ctx) + 2.f});
        if (clipped) {
            iui_internal_draw_text(ctx, left, y, note, color);
            iui_pop_clip(ctx);
        }
    }
}

iui_value_result iui_textfield(iui_context *ctx,
                               char *buffer,
                               size_t size,
                               iui_edit_state *state,
                               const iui_textfield_options *options)
{
    iui_value_result result = {0};

    /* The icon clicks are reported for this frame only, drawn or not */
    if (state)
        state->leading_icon_clicked = state->trailing_icon_clicked = false;

    size_t len = iui_edit_buffer_len(buffer, size);
    if (!ctx || !ctx->current_window || !state || len == SIZE_MAX)
        return result;

    /* Register this text field for per-frame tracking */
    iui_register_textfield(ctx, buffer);

    iui_textfield_options opts =
        options ? *options : (iui_textfield_options) {0};
    bool masked = opts.password_mode;
    if (opts.error_text && !opts.error_text[0])
        opts.error_text = NULL; /* an empty message is no error */
    iui_edit_clamp(buffer, len, state);

    /* Track time since last click for multi-click detection */
    state->last_click_time += ctx->delta_time;
    if (state->last_click_time > IUI_DOUBLE_CLICK_TIME)
        state->last_click_count = 0;

    textfield_geom_t g = textfield_geometry(ctx, &opts);

    /* A press maps to a text position through the scroll offset: clamp it to
     * the current text width first (a zero offset is always in range). On other
     * frames the clamp waits for the measuring walk below.
     */
    if (state->scroll_offset != 0.f && (ctx->mouse_pressed & IUI_MOUSE_LEFT)) {
        float max_scroll = fmaxf(
            0.f, iui_edit_width_to(ctx, buffer, len, len, masked) - g.text_w);
        state->scroll_offset =
            clamp_float(0.f, max_scroll, state->scroll_offset);
    }

    /* A field that can be edited is a stop in the Tab order: the keyboard focus
     * is editing focus, and is named by the placeholder
     */
    uint32_t focus_id = 0;
    if (!opts.disabled) {
        focus_id = iui_widget_register(ctx, opts.placeholder, g.field);
        if (iui_widget_is_focused(ctx, focus_id))
            ctx->focused_edit = buffer;
    }

    bool hovered;
    bool has_focus = textfield_pointer(ctx, buffer, len, state, &opts, &g,
                                       &result, &hovered);
    /* A click into the field makes it the place Tab starts from */
    if (has_focus && hovered && (ctx->mouse_pressed & IUI_MOUSE_LEFT) &&
        !iui_widget_is_focused(ctx, focus_id))
        iui_widget_focus(ctx, focus_id);
    bool editable = has_focus && !opts.read_only;

    if (editable) {
        if (ctx->key_pressed == IUI_KEY_ENTER)
            result.activated = result.committed = true;
        result.changed = iui_edit_process(ctx, buffer, size, &len, state);
        if (ctx->key_pressed != IUI_KEY_NONE || ctx->char_input != 0)
            ctx->cursor_blink = 0.f;
    }

    /* Measure, in one walk, the text before the cursor and the selection edges
     * for scrolling and drawing, and all of it when scrolled, to clamp the
     * scroll to text that may have shrunk
     */
    iui_edit_normalize(state);
    size_t at_pos[4] = {state->cursor, state->selection_start,
                        state->selection_end, len};
    float at[4] = {0.f, 0.f, 0.f, 0.f};
    bool selected = state->selection_start != state->selection_end;
    bool scrolled = state->scroll_offset != 0.f;
    if (has_focus || selected || scrolled)
        iui_edit_widths_to(ctx, buffer, len, masked, at_pos, at,
                           scrolled ? 4 : (selected ? 3 : 1));
    if (scrolled)
        state->scroll_offset = clamp_float(0.f, fmaxf(0.f, at[3] - g.text_w),
                                           state->scroll_offset);
    if (has_focus)
        textfield_scroll_to_cursor(state, at[0], g.text_w);

    /* The counter counts the text as edited this frame; an error text or a text
     * over the counter's maximum is the error state
     */
    int count = opts.counter_max > 0 ? textfield_codepoints(buffer, len) : 0;
    bool error =
        opts.error_text || (opts.counter_max > 0 && count > opts.counter_max);
    textfield_colors_t colors =
        textfield_calc_colors(ctx, has_focus, hovered, opts.disabled, error);
    float corner = textfield_corner(ctx, g.field);
    textfield_draw_background(ctx, g.field, corner, opts.style, &colors);
    if (has_focus)
        iui_draw_focus_inner(ctx, g.field, corner);
    textfield_draw_icons(ctx, &opts, g.leading, g.trailing, g.icon_size,
                         colors.icon);
    textfield_draw_content(ctx, buffer, len, state, &opts, &g, has_focus,
                           colors.text, at);

    /* Advance past the whole 56dp field, not one text row, and the row of
     * supporting text below it if there is one
     */
    float advance = g.field.height + ctx->padding;
    if (opts.supporting_text || opts.error_text || opts.counter_max > 0) {
        textfield_draw_supporting(ctx, &opts, g.field, count, error);
        advance += IUI_TEXTFIELD_SUPPORTING_GAP + iui_text_line_height(ctx);
    }
    ctx->layout.y += advance;

    /* Only clear input if this field consumed it. Escape ends the editing, as a
     * click elsewhere does, so it does not also close what is drawn later.
     */
    if (editable) {
        bool escape = ctx->key_pressed == IUI_KEY_ESCAPE;
        ctx->key_pressed = 0;
        ctx->char_input = 0;
        if (escape)
            iui_clear_focus(ctx);
    }

    /* MD3 runtime validation: track rendered textfield dimensions */
    iui_md3_track(ctx, IUI_MD3_COMP_TEXTFIELD, g.field, corner);

    return result;
}

/* Toggle Widget Helper - shared logic for checkbox and radio */

typedef void (*iui_toggle_draw_fn)(iui_context *ctx,
                                   iui_rect_t widget_rect,
                                   float corner,
                                   bool is_focused,
                                   bool is_active,
                                   void *user_data);

/* Outline of an unchecked box or unchosen circle on the window surface, tinted
 * by the focus layer when focused. With arcs the stroke is centered on the edge
 * of the shape it draws, so the shape is inset by half the width to keep the
 * ink inside @rect, where the window clip ends, and the tint is drawn first
 * because arcs take no fill. Without arcs the outline fills @rect itself.
 */
static void selection_outline(iui_context *ctx,
                              iui_rect_t rect,
                              float corner,
                              bool is_focused)
{
    uint32_t fill = ctx->colors.surface_container_high;
    if (is_focused)
        fill = iui_blend_color(
            fill, iui_state_layer(ctx->colors.primary, IUI_STATE_FOCUS_ALPHA));
    float width = IUI_SELECTION_OUTLINE_WIDTH;
    if (ctx->renderer.draw_arc) {
        if (is_focused)
            iui_emit_box(ctx, rect, corner, fill);
        float inset = width * 0.5f;
        rect.x += inset;
        rect.y += inset;
        rect.width -= width;
        rect.height -= width;
        corner = fmaxf(corner - inset, 0.f);
    }
    iui_draw_round_outline(ctx, rect, corner, width,
                           ctx->colors.on_surface_variant, fill);
}

/* A checkbox or radio row is at least as tall as the touch target */
static float selection_row_height(const iui_context *ctx)
{
    return fmaxf(ctx->row_height, IUI_SELECTION_TOUCH_TARGET);
}

static void checkbox_draw(iui_context *ctx,
                          iui_rect_t widget_rect,
                          float corner,
                          bool is_focused,
                          bool is_active,
                          void *user_data)
{
    /* user_data is the mixed flag: a filled box with a dash */
    bool dash = *(const bool *) user_data;
    if (is_active || dash) {
        uint32_t bg_color = ctx->colors.primary;
        if (is_focused) {
            uint32_t focus_layer =
                iui_state_layer(ctx->colors.on_primary, IUI_STATE_FOCUS_ALPHA);
            bg_color = iui_blend_color(bg_color, focus_layer);
        }
        iui_emit_box(ctx, widget_rect, corner, bg_color);
        float mark_margin = widget_rect.width * 0.25f;
        if (dash) {
            float bar = IUI_SELECTION_OUTLINE_WIDTH;
            iui_emit_box(
                ctx,
                (iui_rect_t) {widget_rect.x + mark_margin,
                              widget_rect.y + (widget_rect.height - bar) * 0.5f,
                              widget_rect.width - mark_margin * 2, bar},
                0.f, ctx->colors.on_primary);
            return;
        }
        iui_emit_box(ctx,
                     (iui_rect_t) {widget_rect.x + mark_margin,
                                   widget_rect.y + mark_margin,
                                   widget_rect.width - mark_margin * 2,
                                   widget_rect.height - mark_margin * 2},
                     corner * 0.5f, ctx->colors.on_primary);
    } else {
        selection_outline(ctx, widget_rect, corner, is_focused);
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
    if (!is_active) {
        selection_outline(ctx, widget_rect, corner, is_focused);
        return;
    }
    uint32_t bg_color = ctx->colors.primary;
    if (is_focused)
        bg_color = iui_blend_color(
            bg_color,
            iui_state_layer(ctx->colors.on_primary, IUI_STATE_FOCUS_ALPHA));
    iui_emit_box(ctx, widget_rect, corner, bg_color);

    float dot_size = widget_rect.width * 0.5f;
    float dot_margin = (widget_rect.width - dot_size) * 0.5f;
    iui_emit_box(ctx,
                 (iui_rect_t) {widget_rect.x + dot_margin,
                               widget_rect.y + dot_margin, dot_size, dot_size},
                 dot_size * 0.5f, ctx->colors.on_primary);
}

static iui_value_result toggle_base(iui_context *ctx,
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
    bool should_toggle =
        state == IUI_STATE_PRESSED || (is_focused && iui_activation_key(ctx));

    iui_value_result result = {.activated = should_toggle};
    bool is_active = false;

    if (should_toggle) {
        if (is_radio) {
            /* Choosing the chosen button is an activation, not a change */
            result.changed = *(int *) value != radio_value;
            *(int *) value = radio_value;
        } else {
            result.changed = true;
            *(bool *) value = !(*(bool *) value);
        }
        result.committed = result.changed; /* a click or key is one step */
    }

    if (is_radio) {
        is_active = (*(int *) value == radio_value);
    } else {
        is_active = *(bool *) value;
    }

    if (is_focused)
        iui_draw_focus_ring(ctx, widget_rect, corner);

    draw_fn(ctx, widget_rect, corner, is_focused, is_active, draw_user_data);
    if (is_focused)
        iui_draw_focus_inner(ctx, widget_rect, corner);

    float text_x = widget_rect.x + widget_rect.width + ctx->padding;
    float text_y =
        hit_rect.y + (hit_rect.height - iui_text_line_height(ctx)) * 0.5f;
    iui_internal_draw_text(ctx, text_x, text_y, label, ctx->colors.on_surface);

    /* The row is as tall as the touch target; iui_newline adds one row height
     */
    ctx->layout.y += hit_rect.height - ctx->row_height;
    iui_newline(ctx);
    return result;
}

/* Switch Widget */

/* @on_icon: optional "check" glyph
 * @off_icon: optional "x" glyph
 */
iui_value_result iui_switch(iui_context *ctx,
                            const char *label,
                            bool *value,
                            const char *on_icon,
                            const char *off_icon)
{
    iui_value_result result = {0};
    if (!ctx || !ctx->current_window || !label || !value)
        return result;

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
    bool should_toggle =
        state == IUI_STATE_PRESSED || (is_focused && iui_activation_key(ctx));

    if (should_toggle) {
        *value = !(*value);
        result.activated = result.changed = result.committed = true;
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
    iui_rect_t track_box = {track_rect.x, track_rect.y, track_rect.width,
                            switch_track_height};
    iui_emit_box(ctx, track_box, corner, track_color);
    if (is_focused)
        iui_draw_focus_inner(ctx, track_box, corner);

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

        /* Center icon within thumb; use smaller thumb_size and the line height
         * for vertical centering
         */
        float icon_h = fminf(thumb_size, iui_text_line_height(ctx));
        float icon_x = thumb_x + (thumb_size - icon_width) * 0.5f;
        float icon_y = thumb_y + (thumb_size - icon_h) * 0.5f;
        uint32_t icon_color =
            *value ? ctx->colors.primary : ctx->colors.on_surface;
        iui_internal_draw_text(ctx, icon_x, icon_y, icon_text, icon_color);
    }

    /* Draw label to the left (centered vertically within row) */
    float text_y =
        ctx->layout.y + (ctx->row_height - iui_text_line_height(ctx)) * 0.5f;
    iui_internal_draw_text(ctx, ctx->layout.x, text_y, label,
                           ctx->colors.on_surface);

    /* MD3 runtime validation: track touch target (not visual bounds) */
    iui_md3_track(ctx, IUI_MD3_COMP_SWITCH, touch_rect, corner);

    iui_newline(ctx);
    return result;
}


/* Checkbox and Radio Widgets */

iui_value_result iui_checkbox(iui_context *ctx,
                              const char *label,
                              iui_checkbox_state_t *state)
{
    if (!ctx || !ctx->current_window || !label || !state)
        return (iui_value_result) {0};

    float row_h = selection_row_height(ctx);
    float box_size = IUI_CHECKBOX_SIZE;
    float corner = IUI_CHECKBOX_CORNER_RADIUS;
    iui_rect_t box_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y + (row_h - box_size) * 0.5f,
        .width = box_size,
        .height = box_size,
    };

    iui_rect_t hit_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = row_h,
    };

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_CHECKBOX, hit_rect, corner);

    /* A mixed box is drawn as a dash and a click checks it: toggle from
     * unchecked, and keep the value true
     */
    bool mixed = *state == IUI_CHECKBOX_MIXED;
    bool value = *state == IUI_CHECKBOX_CHECKED;
    iui_value_result result =
        toggle_base(ctx, label, box_rect, hit_rect, corner, &value, 0, false,
                    checkbox_draw, &mixed);
    if (result.changed)
        *state = value ? IUI_CHECKBOX_CHECKED : IUI_CHECKBOX_UNCHECKED;
    return result;
}

iui_value_result iui_radio(iui_context *ctx,
                           const char *label,
                           int *group_value,
                           int button_value)
{
    if (!ctx || !ctx->current_window || !label || !group_value)
        return (iui_value_result) {0};

    float row_h = selection_row_height(ctx);
    float circle_size = IUI_RADIO_SIZE;
    float corner = circle_size * 0.5f; /* Full circle */
    iui_rect_t circle_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y + (row_h - circle_size) * 0.5f,
        .width = circle_size,
        .height = circle_size,
    };

    iui_rect_t hit_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = row_h,
    };

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_RADIO, hit_rect, corner);

    return toggle_base(ctx, label, circle_rect, hit_rect, corner, group_value,
                       button_value, true, radio_draw, NULL);
}

/* Exposed Dropdown Menu Implementation
 *
 * Reference: https://m3.material.io/components/menus
 *
 * TextField-style component that reveals a menu of options
 */



/* Filled field: container, underline (2dp primary while open), state layer,
 * label, selected value and the open/close arrow
 */
static void dropdown_draw_field(iui_context *ctx,
                                const iui_dropdown_options *options,
                                iui_rect_t field,
                                iui_state_t state,
                                int selected,
                                bool is_open)
{
    const iui_theme_t *c = &ctx->colors;
    bool disabled = options->disabled;
    float corner = IUI_DROPDOWN_CORNER_RADIUS, pad = ctx->spacing.md;
    float bottom = field.y + field.height;

    iui_emit_box(ctx, field, corner,
                 disabled ? iui_dimmed(c->surface_container_high)
                          : c->surface_container_highest);
    float line_h = is_open ? 2.f : 1.f;
    iui_emit_box(
        ctx, (iui_rect_t) {field.x, bottom - line_h, field.width, line_h}, 0.f,
        is_open    ? c->primary
        : disabled ? iui_dimmed(c->on_surface)
                   : c->on_surface_variant);
    if (!disabled)
        iui_draw_hover_layer(ctx, field, corner, c->on_surface, state);

    /* Label on top, value at the bottom of the field */
    if (options->label)
        iui_internal_draw_text(ctx, field.x + pad, field.y + 8.f,
                               options->label,
                               disabled  ? iui_dimmed(c->on_surface_variant)
                               : is_open ? c->primary
                                         : c->on_surface_variant);
    iui_internal_draw_text(ctx, field.x + pad,
                           bottom - pad - iui_text_line_height(ctx),
                           options->options[selected],
                           iui_dim_if_disabled(c->on_surface, disabled));

    float icon_size = IUI_MENU_ICON_SIZE;
    iui_draw_icon(ctx, field.x + field.width - pad - icon_size * 0.5f,
                  field.y + field.height * 0.5f, icon_size,
                  is_open ? "arrow_up" : "arrow_down",
                  iui_dim_if_disabled(c->on_surface_variant, disabled));
}

/* Scrollable option list in @menu below the field.
 *
 * Returns the option clicked (the click is consumed), or -1.
 */
static int dropdown_menu(iui_context *ctx,
                         const iui_dropdown_options *options,
                         iui_rect_t menu,
                         int selected)
{
    float item_h = IUI_DROPDOWN_ITEM_HEIGHT,
          corner = IUI_DROPDOWN_CORNER_RADIUS;
    iui_register_blocking_region(ctx, menu);

    /* The menu is capped at IUI_DROPDOWN_MENU_MAX_HEIGHT; the wheel scrolls the
     * remaining options into view.
     */
    float max_scroll = options->option_count * item_h - menu.height;
    if (iui_wheel_in(ctx, menu)) {
        ctx->dropdown_scroll -= ctx->scroll_wheel_dy;
        ctx->scroll_wheel_dx = 0;
        ctx->scroll_wheel_dy = 0;
    }
    ctx->dropdown_scroll = clamp_float(0.f, max_scroll, ctx->dropdown_scroll);

    iui_draw_shadow(ctx, menu, corner, IUI_ELEVATION_3);
    iui_emit_box(ctx, menu, corner, ctx->colors.surface_container);
    bool clipped = iui_push_clip(ctx, menu);

    /* Draw the menu items that intersect the visible menu area, starting one
     * before the first scrolled into view
     */
    int clicked = -1;
    float menu_bottom = menu.y + menu.height;
    if (!isfinite(ctx->dropdown_scroll))
        ctx->dropdown_scroll = 0.f;
    int first = (int) (ctx->dropdown_scroll / item_h) - 1;
    for (int i = first > 0 ? first : 0; i < options->option_count; i++) {
        float item_y = menu.y + i * item_h - ctx->dropdown_scroll;
        if (item_y >= menu_bottom)
            break;
        if (item_y + item_h <= menu.y)
            continue;

        /* Hit-tested on the visible part only: the menu clip pushed above holds
         * the clip of the window or region the dropdown is drawn in as well
         */
        iui_rect_t item = {menu.x, item_y, menu.width, item_h};
        iui_state_t state = iui_get_component_state(ctx, item, false);

        /* Selected item has a subtle background; others a state layer */
        if (i == selected)
            iui_emit_box(ctx, item, 0.f, ctx->colors.secondary_container);
        else
            iui_draw_hover_layer(ctx, item, 0.f, ctx->colors.on_surface, state);

        iui_internal_draw_text(
            ctx, menu.x + ctx->spacing.md,
            item_y + (item_h - iui_text_line_height(ctx)) * 0.5f,
            options->options[i],
            i == selected ? ctx->colors.on_secondary_container
                          : ctx->colors.on_surface);
        if (state == IUI_STATE_PRESSED) {
            clicked = i;
            iui_consume_left_click(ctx);
        }
    }

    if (clipped)
        iui_pop_clip(ctx);
    return clicked;
}

iui_value_result iui_dropdown(iui_context *ctx,
                              const iui_dropdown_options *options)
{
    iui_value_result result = {0};
    if (!ctx || !ctx->current_window || !options || !options->options ||
        options->option_count <= 0 || !options->selected_index)
        return result;

    /* An index outside the options is drawn on them; an enabled dropdown also
     * writes it back and reports it
     */
    int selected = *options->selected_index;
    if (selected < 0 || selected >= options->option_count) {
        selected = selected < 0 ? 0 : options->option_count - 1;
        if (!options->disabled) {
            *options->selected_index = selected;
            result.changed = true;
        }
    }

    iui_rect_t field_rect = {ctx->layout.x, ctx->layout.y, ctx->layout.width,
                             IUI_DROPDOWN_HEIGHT};

    /* The selection pointer identifies this dropdown, so two dropdowns on
     * screen never draw or close each other's menu.
     */
    const void *owner = options->selected_index;
    float item_h = IUI_DROPDOWN_ITEM_HEIGHT;
    float content_h = options->option_count * item_h;
    float menu_h = fminf(content_h, IUI_DROPDOWN_MENU_MAX_HEIGHT);

    /* Where the menu goes: below the field, unless the visible area ends before
     * the menu does and there is more of it above, or the field is in a grid,
     * whose next row would be drawn over the menu. An upward menu is drawn
     * after the rows above it, so nothing covers it, and it takes no layout
     * height.
     */
    iui_rect_t room = iui_clip_visible(
        ctx, (iui_rect_t) {field_rect.x, -1e6f, field_rect.width, 2e6f});
    float below = room.y + room.height - (field_rect.y + field_rect.height);
    float above = field_rect.y - room.y;
    bool up = ctx->clip.depth > 0 && above >= item_h &&
              field_rect.y < room.y + room.height &&
              ((below < menu_h && above > below) ||
               (ctx->in_grid && above >= menu_h));
    if (up)
        menu_h = fminf(menu_h, above);
    else if (below > item_h && below < menu_h)
        menu_h = below; /* all of it in view, the wheel scrolls the rest */

    bool is_open = iui_overlay_modal_resume(ctx, owner);

    /* A field press closes an open menu or opens a closed one; disabling closes
     * it as well.
     */
    iui_state_t state =
        iui_get_component_state(ctx, field_rect, options->disabled);
    bool draw_menu = is_open;
    result.activated = state == IUI_STATE_PRESSED;
    if (is_open && (options->disabled || state == IUI_STATE_PRESSED)) {
        if (state == IUI_STATE_PRESSED)
            iui_consume_left_click(ctx);
        iui_overlay_modal_release(ctx, owner);
        is_open = draw_menu = false;
    } else if (!is_open && state == IUI_STATE_PRESSED) {
        /* The menu shows on the frame it opens: begin drawing it now. The
         * consumed press cannot pick an option or count as outside it.
         */
        iui_consume_left_click(ctx);
        if (iui_overlay_modal_begin(ctx, owner)) {
            is_open = draw_menu = true;
            /* Scroll so the current selection is in view */
            ctx->dropdown_scroll = clamp_float(
                0.f, content_h - menu_h, (selected + 1) * item_h - menu_h);
        }
    }

    dropdown_draw_field(ctx, options, field_rect, state, selected, is_open);

    /* A menu below the field covers the space where the helper text goes: the
     * text is drawn only while the menu is not, so it cannot show through the
     * first option.
     */
    float total_h = field_rect.height;
    if (options->helper_text && (!draw_menu || up)) {
        iui_internal_draw_text(
            ctx, field_rect.x + ctx->spacing.md,
            field_rect.y + field_rect.height + 4.f, options->helper_text,
            iui_dim_if_disabled(ctx->colors.on_surface_variant,
                                options->disabled));
        total_h += iui_text_line_height(ctx) + 4.f;
    }

    if (draw_menu) {
        iui_rect_t menu_rect = {
            field_rect.x,
            up ? field_rect.y - menu_h : field_rect.y + field_rect.height,
            field_rect.width, menu_h};
        /* Choosing an option closes the menu */
        int clicked = dropdown_menu(ctx, options, menu_rect, selected);
        if (clicked >= 0) {
            *options->selected_index = clicked;
            result.activated = true;
            if (clicked != selected)
                result.changed = result.committed = true;
            is_open = false;
        }

        /* A press outside the visible field and menu closes it. The field is
         * trimmed here: the second area is tested as given.
         */
        if (iui_overlay_pressed_outside(ctx, owner, menu_rect,
                                        iui_clip_visible(ctx, field_rect)))
            is_open = false;

        iui_overlay_modal_end(ctx, owner, is_open);

        /* Widgets are drawn in call order, so a later one would cover a menu
         * below: it takes its height in the layout instead.
         */
        if (!up)
            total_h += menu_h;
    }
    ctx->layout.y += total_h + ctx->padding;

    return result;
}
