/* Search Bar component implementation */

#include "internal.h"

/* Draw @text in @area, its top at @text_y, or @placeholder when it is empty,
 * and the caret before byte @cursor in its visible blink phase if @caret. Text
 * wider than the area scrolls left to keep the caret in view, and all of it is
 * clipped to the area.
 */
static void search_draw_text(iui_context *ctx,
                             iui_rect_t area,
                             float text_y,
                             const char *text,
                             const char *placeholder,
                             bool caret,
                             size_t cursor)
{
    /* A stale cursor is snapped back to a code point boundary in the text. A
     * caret at the end measures the whole text, so drawing reuses its width.
     */
    size_t len = strlen(text);
    cursor = iui_utf8_clamp_pos(text, cursor, len);
    float caret_w =
        caret ? iui_edit_width_to(ctx, text, len, cursor, false) : 0.f;
    float text_w = caret && cursor == len ? caret_w : -1.f;
    float scroll =
        fmaxf(0.f, caret_w + IUI_TEXTFIELD_CURSOR_WIDTH - area.width);
    float x = area.x - scroll;

    /* A full clip stack draws unclipped rather than not at all */
    bool clipped = iui_push_clip(ctx, area);
    if (text[0])
        iui_internal_draw_text_w(ctx, x, text_y, text, text_w,
                                 ctx->colors.on_surface);
    else if (placeholder)
        iui_internal_draw_text(ctx, area.x, text_y, placeholder,
                               ctx->colors.on_surface_variant);

    /* Blink phase advanced by iui_begin_frame() */
    if (caret && ctx->cursor_blink < 0.5f)
        iui_emit_box(
            ctx,
            (iui_rect_t) {x + caret_w, text_y, IUI_TEXTFIELD_CURSOR_WIDTH,
                          iui_text_line_height(ctx)},
            0.f, ctx->colors.primary);
    if (clipped)
        iui_pop_clip(ctx);
}

/* MD3 Search Bar
 *
 * Search bar is a text input component with:
 * - Leading icon (default: search)
 * - Trailing icon (default: clear when text present)
 * - Rounded container (full-height corner radius)
 * - Placeholder text support
 *
 * Per MD3:
 * - Height: 56dp
 * - Corner radius: 28dp (fully rounded)
 * - Leading/trailing icon spacing: 16dp from edges
 */

iui_value_result iui_search_bar(iui_context *ctx,
                                char *buffer,
                                size_t size,
                                size_t *cursor,
                                const iui_search_bar_options *options)
{
    iui_value_result result = {0};

    /* The text is drawn and measured as a C string: without a terminator within
     * @size, that would read past the buffer.
     */
    if (!ctx || !ctx->current_window || !cursor ||
        !iui_edit_buffer_valid(buffer, size))
        return result;

    /* Register this text field for per-frame tracking */
    iui_register_textfield(ctx, buffer);

    const char *placeholder = options ? options->placeholder : NULL;
    const char *leading_icon = options ? options->leading_icon : NULL;
    const char *trailing_icon = options ? options->trailing_icon : NULL;

    /* Default icons */
    const char *lead_icon = leading_icon ? leading_icon : "search";
    bool has_text = (buffer[0] != '\0');

    /* Calculate dimensions */
    float bar_height = IUI_SEARCH_BAR_HEIGHT;
    float corner_radius = IUI_SEARCH_BAR_CORNER_RADIUS;
    float icon_size = IUI_SEARCH_BAR_ICON_SIZE;
    float padding_h = IUI_SEARCH_BAR_PADDING_H;
    float icon_gap = IUI_SEARCH_BAR_ICON_GAP;

    /* Calculate bar rect from current layout */
    iui_rect_t bar_rect = {
        .x = ctx->layout.x,
        .y = ctx->layout.y,
        .width = ctx->layout.width,
        .height = bar_height,
    };

    /* Calculate icon positions */
    float leading_icon_x = bar_rect.x + padding_h + icon_size * 0.5f;
    float icon_cy = bar_rect.y + bar_height * 0.5f;

    /* Trailing icon area (only active when there's text or custom trailing
     * icon)
     */
    const char *trail_icon = NULL;
    if (trailing_icon) {
        trail_icon = trailing_icon;
    } else if (has_text) {
        trail_icon = "close"; /* Default clear icon when text present */
    }

    float trailing_icon_x =
        bar_rect.x + bar_rect.width - padding_h - icon_size * 0.5f;

    /* Text area start position */
    float text_x_start = bar_rect.x + padding_h + icon_size + icon_gap;

    /* The trailing icon's state layer covers the icon itself; its hit rect adds
     * 4dp on each side and the full touch target height.
     */
    iui_rect_t trail_layer_rect = {trailing_icon_x - icon_size * 0.5f,
                                   icon_cy - icon_size * 0.5f, icon_size,
                                   icon_size};
    iui_rect_t trailing_hit_rect = trail_layer_rect;
    trailing_hit_rect.x -= 4.f;
    trailing_hit_rect.width += 8.f;
    iui_expand_touch_target_h(&trailing_hit_rect, IUI_ICON_BUTTON_TOUCH_TARGET);

    /* Hit-test through iui_get_component_state() so an active modal or overlay
     * above the bar blocks clearing and focusing it.
     */
    iui_state_t state = iui_get_component_state(ctx, bar_rect, false);
    iui_state_t trail_state =
        trail_icon ? iui_get_component_state(ctx, trailing_hit_rect, false)
                   : IUI_STATE_DEFAULT;

    /* Check trailing icon click first: the default icon clears the text, a
     * custom one is reported to the caller.
     */
    bool trail_pressed = (trail_state == IUI_STATE_PRESSED);
    if (trail_pressed) {
        result.activated = true;
        if (!trailing_icon) {
            buffer[0] = '\0';
            *cursor = 0;
            result.changed = true;
        }
    }

    /* Focus handling, as for a text field (see iui_edit_has_focus()) */
    bool has_focus = iui_edit_has_focus(ctx, buffer);
    if (state == IUI_STATE_PRESSED && !trail_pressed) {
        ctx->focused_edit = buffer;
        has_focus = true;
        ctx->cursor_blink = 0.f;
    } else if (has_focus && (ctx->mouse_pressed & IUI_MOUSE_LEFT) &&
               state != IUI_STATE_PRESSED) {
        /* Pressed elsewhere, or on a surface above the bar */
        ctx->focused_edit = NULL;
        has_focus = false;
    }

    /* Handle keyboard input when focused */
    if (has_focus) {
        /* An icon click takes the frame: its keys are dropped, not applied */
        if (!trail_pressed) {
            if (ctx->key_pressed == IUI_KEY_ENTER)
                result.committed = result.activated = true;
            result.changed = iui_edit_process_cursor(ctx, buffer, size, cursor);
        }

        /* Clear key/char after processing */
        ctx->key_pressed = IUI_KEY_NONE;
        ctx->char_input = 0;
    }

    /* Draw container background (surface_container_high with full round
     * corners)
     */
    iui_emit_box(ctx, bar_rect, corner_radius,
                 ctx->colors.surface_container_high);

    /* Draw state layer for hover/press */
    iui_draw_hover_layer(ctx, bar_rect, corner_radius, ctx->colors.on_surface,
                         state);

    /* Draw leading icon */
    iui_draw_icon(ctx, leading_icon_x, icon_cy, icon_size, lead_icon,
                  ctx->colors.on_surface_variant);

    /* Text or placeholder, and the caret (kept in the text area) when focused
     */
    float text_y = bar_rect.y + (bar_height - iui_text_line_height(ctx)) * 0.5f;
    float text_end = bar_rect.x + bar_rect.width - padding_h;
    if (trail_icon)
        text_end -= icon_size + icon_gap;
    iui_rect_t text_area = {text_x_start, bar_rect.y,
                            fmaxf(0.f, text_end - text_x_start), bar_height};
    search_draw_text(ctx, text_area, text_y, buffer, placeholder, has_focus,
                     *cursor);

    /* Draw trailing icon (if present) */
    if (trail_icon) {
        iui_draw_hover_layer(ctx, trail_layer_rect, icon_size * 0.5f,
                             ctx->colors.on_surface, trail_state);
        iui_draw_icon(ctx, trailing_icon_x, icon_cy, icon_size, trail_icon,
                      ctx->colors.on_surface_variant);
    }

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_SEARCH_BAR, bar_rect, corner_radius);

    /* Advance layout cursor */
    ctx->layout.y += bar_height + ctx->padding;

    return result;
}

/* Search View Implementation
 *
 * Reference: https://m3.material.io/components/search
 *
 * Full-screen modal search experience with suggestions
 */

void ov_search_open(iui_search_view_state *search)
{
    if (!search)
        return;

    search->query[0] = '\0';
    search->cursor = 0;
    search->open = true;
    search->suggestion_y = 0.f;
}

void ov_search_close(iui_search_view_state *search)
{
    if (!search)
        return;

    search->open = false;
}

bool ov_search_begin(iui_context *ctx,
                     iui_search_view_state *search,
                     float screen_width,
                     float screen_height,
                     const char *placeholder)
{
    if (!ctx || !search)
        return false;
    search->query[sizeof(search->query) - 1] = '\0';

    /* If search view was closed externally (e.g., via suggestion click), clean
     * up the orphaned modal state to prevent blocking other modals; otherwise
     * begin modal blocking.
     */
    if (!iui_overlay_modal_enter(ctx, search, search->open))
        return false;

    /* Escape closes the view */
    if (iui_overlay_escape_end(ctx, search)) {
        ov_search_close(search);
        return false;
    }

    /* The view covers the screen, not just a window it is begun in: clip to the
     * screen so it shows, and takes input, everywhere.
     */
    if (!iui_push_clip_unbounded(
            ctx, (iui_rect_t) {0, 0, screen_width, screen_height})) {
        iui_overlay_modal_release(ctx, search);
        return false;
    }

    /* Header dimensions */
    float header_h = IUI_SEARCH_VIEW_HEADER_HEIGHT;
    float padding = IUI_SEARCH_VIEW_PADDING;
    float icon_size = IUI_SEARCH_VIEW_ICON_SIZE;
    float touch_target = IUI_ICON_BUTTON_TOUCH_TARGET;

    /* Surface with the back arrow button on the left */
    if (iui_fullscreen_surface(ctx, screen_width, screen_height, header_h,
                               padding, "arrow_back", icon_size)) {
        iui_pop_clip(ctx);
        ov_search_close(search);
        iui_overlay_modal_end(ctx, search, false);
        return false;
    }

    /* Search field area */
    float field_x = padding + touch_target + padding * 0.5f;
    float field_w = screen_width - field_x - padding;
    float field_h = IUI_SEARCH_BAR_HEIGHT;
    float field_y = (header_h - field_h) * 0.5f;

    iui_rect_t field_rect = {field_x, field_y, field_w, field_h};

    /* Draw search field background */
    float corner = IUI_SEARCH_BAR_CORNER_RADIUS;
    iui_emit_box(ctx, field_rect, corner, ctx->colors.surface_container_high);

    /* Auto-focus the search field and take the keys, unless an overlay above
     * the view (a nested picker or a later modal) owns the input.
     */
    if (!iui_modal_blocks_input(ctx)) {
        ctx->focused_edit = search->query;
        iui_edit_process_cursor(ctx, search->query, sizeof(search->query),
                                &search->cursor);
        ctx->key_pressed = IUI_KEY_NONE;
        ctx->char_input = 0;
    }
    iui_register_textfield(ctx, search->query);

    /* Calculate text area */
    float text_x = field_x + padding;
    float text_y = field_y + (field_h - iui_text_line_height(ctx)) * 0.5f;

    /* Text or placeholder, and the caret */
    bool has_text = (search->query[0] != '\0');
    float text_end = field_x + field_w - padding;
    if (has_text)
        text_end -= icon_size + padding * 0.5f;
    iui_rect_t text_area = {text_x, field_y, fmaxf(0.f, text_end - text_x),
                            field_h};
    search_draw_text(ctx, text_area, text_y, search->query, placeholder, true,
                     search->cursor);

    /* Draw clear button if text present */
    if (has_text) {
        float clear_x = field_x + field_w - padding - icon_size * 0.5f;
        float clear_cy = field_y + field_h * 0.5f;

        iui_rect_t clear_rect = {clear_x - touch_target * 0.5f,
                                 clear_cy - touch_target * 0.5f, touch_target,
                                 touch_target};
        iui_state_t clear_state = iui_icon_action(
            ctx, clear_rect, "close", icon_size, ctx->colors.on_surface_variant,
            ctx->colors.on_surface_variant);

        /* Handle clear click */
        if (iui_overlay_pressed(ctx, clear_state)) {
            search->query[0] = '\0';
            search->cursor = 0;
        }
    }

    /* Suggestions span the view below the header */
    search->suggestion_y = header_h;
    search->width = screen_width;
    search->clip_depth = ctx->clip.depth;

    return true;
}

bool ov_search_item(iui_context *ctx,
                    iui_search_view_state *search,
                    const char *icon,
                    const char *text)
{
    if (!ctx || !search || !search->open || !text ||
        !iui_overlay_modal_owns(ctx, search))
        return false;

    float padding = IUI_SEARCH_VIEW_PADDING;
    float item_h = IUI_SEARCH_VIEW_SUGGESTION_HEIGHT;
    float icon_size = IUI_SEARCH_VIEW_ICON_SIZE;

    iui_rect_t item_rect = {0, search->suggestion_y, search->width, item_h};
    float item_y = item_rect.y;

    /* Get interaction state */
    iui_state_t state = iui_get_component_state(ctx, item_rect, false);

    /* Draw state layer for hover/press */
    iui_draw_hover_layer(ctx, item_rect, 0.f, ctx->colors.on_surface, state);

    /* Draw icon if provided */
    float content_x = padding;

    if (icon) {
        float icon_cx = padding + icon_size * 0.5f;
        float icon_cy = item_y + item_h * 0.5f;
        iui_draw_icon(ctx, icon_cx, icon_cy, icon_size, icon,
                      ctx->colors.on_surface_variant);
        content_x += icon_size + padding;
    }

    /* Draw suggestion text */
    float text_y = item_y + (item_h - iui_text_line_height(ctx)) * 0.5f;
    iui_internal_draw_text(ctx, content_x, text_y, text,
                           ctx->colors.on_surface);

    /* Advance suggestion y for next item */
    search->suggestion_y += item_h;

    return iui_overlay_clicked(ctx, state);
}

void ov_search_end(iui_context *ctx, iui_search_view_state *search)
{
    if (!ctx || !search)
        return;

    /* Clips the body left open go first: popping once would drop one of them
     * and keep the view's own, which would then clip the rest of the frame. A
     * body that popped more than it pushed has already taken the view's clip. A
     * view that never began has no depth of its own to restore.
     */
    int depth = search->clip_depth;
    search->clip_depth = 0;
    if (depth > 0 && ctx->clip.depth != depth)
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
    if (depth > 0 && ctx->clip.depth > depth)
        ctx->clip.depth = depth;

    /* Drop the screen clip, then end modal content, releasing it if a
     * suggestion handler closed the view during this frame
     */
    if (depth > 0 && ctx->clip.depth == depth)
        iui_pop_clip(ctx);
    iui_overlay_modal_end(ctx, search, search->open);
}
