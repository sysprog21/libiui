/*
 * Dialog component implementation
 *
 * Dimension constants defined in iui-spec.h
 */

#include "internal.h"

/* Count number of buttons in semicolon-separated string.
 * @buttons: Semicolon-separated button labels string
 *
 * Returns number of buttons (minimum 0)
 */
static int dialog_count_buttons(const char *buttons)
{
    if (!buttons || !buttons[0])
        return 0;

    int count = 1;
    for (const char *p = buttons; *p; p++) {
        if (*p == ';')
            count++;
    }
    return count;
}

/* Copy the label at the start of the semicolon-separated list @p into @out, cut
 * on a code point boundary if @out cannot hold all of it, so the copy never
 * ends in a partial UTF-8 sequence. An empty label leaves @out empty.
 *
 * Returns where the next label starts, or NULL after the last one.
 */
static const char *dialog_next_label(const char *p, char *out, size_t out_size)
{
    const char *end = strchr(p, ';');
    size_t len = end ? (size_t) (end - p) : strlen(p);
    if (len > out_size - 1) {
        len = out_size - 1;
        while (len > 0 && iui_utf8_is_continuation((unsigned char) p[len]))
            len--;
    }
    memcpy(out, p, len);
    out[len] = '\0';
    return end ? end + 1 : NULL;
}

void iui_dialog_show(iui_dialog_state *dialog,
                     const char *title,
                     const char *message,
                     const char *buttons)
{
    if (!dialog)
        return;

    dialog->title = title;
    dialog->message = message;
    dialog->buttons = buttons;
    dialog->selected_button = -1;
    dialog->open = true;
    dialog->button_count = dialog_count_buttons(buttons);
}

void iui_dialog_close(iui_dialog_state *dialog)
{
    if (!dialog)
        return;

    dialog->open = false;
    dialog->title = NULL;
    dialog->message = NULL;
    dialog->buttons = NULL;
    dialog->selected_button = -1;
    dialog->button_count = 0;
}

int iui_dialog(iui_context *ctx,
               iui_dialog_state *dialog,
               float screen_width,
               float screen_height)
{
    if (!ctx || !dialog)
        return -1;

    /* Closed via iui_dialog_close(): release the modal it still holds */
    if (!dialog->open) {
        iui_overlay_modal_release(ctx, dialog);
        return -1;
    }

    /* Clicks act only after the opening frame, so the click that opened
     * the dialog cannot also act on it.
     */
    bool armed = iui_overlay_modal_armed(ctx, dialog);

    /* Calculate dialog dimensions based on content */
    float title_width = 0.f, message_width = 0.f, buttons_width = 0.f;

    if (dialog->title)
        title_width = iui_get_text_width(ctx, dialog->title);
    if (dialog->message)
        message_width = iui_get_text_width(ctx, dialog->message);

    /* Total width of the buttons, walking the label list once */
    int btn_count = dialog->buttons ? dialog->button_count : 0;
    char btn_text[64];
    int labeled = 0;
    const char *label = btn_count > 0 ? dialog->buttons : NULL;
    for (int i = 0; i < btn_count && label; i++) {
        label = dialog_next_label(label, btn_text, sizeof(btn_text));
        if (!btn_text[0])
            continue;
        buttons_width += iui_get_text_width(ctx, btn_text) + IUI_DIALOG_PADDING;
        labeled++;
    }
    if (labeled > 0)
        buttons_width += (labeled - 1) * IUI_DIALOG_BUTTON_SPACING;

    /* Dialog width: max of content widths, clamped to min/max */
    float content_width = fmaxf(title_width, message_width);
    content_width = fmaxf(content_width, buttons_width);
    float dialog_w = content_width + IUI_DIALOG_PADDING * 2.f;
    dialog_w =
        clamp_float(IUI_DIALOG_MIN_WIDTH, IUI_DIALOG_MAX_WIDTH, dialog_w);

    /* Dialog height: title + message + buttons + spacing */
    float dialog_h = IUI_DIALOG_PADDING; /* top padding */
    if (dialog->title)
        dialog_h += ctx->font_height * 1.5f +
                    IUI_DIALOG_CONTENT_SPACING; /* title (larger) */
    if (dialog->message)
        dialog_h += ctx->font_height + IUI_DIALOG_CONTENT_SPACING; /* message */
    dialog_h += IUI_DIALOG_BUTTON_HEIGHT +
                IUI_DIALOG_PADDING; /* buttons + bottom padding */

    /* Center on screen, then draw scrim, shadow and container */
    float dialog_x = (screen_width - dialog_w) * 0.5f;
    float dialog_y = (screen_height - dialog_h) * 0.5f;
    iui_rect_t dialog_bounds = {dialog_x, dialog_y, dialog_w, dialog_h};
    float corner = IUI_DIALOG_CORNER_RADIUS;
    iui_modal_surface(ctx, "dialog_modal", dialog, dialog_bounds, corner,
                      screen_width, screen_height);

    /* Track component for MD3 validation */
    iui_md3_track(IUI_MD3_COMP_DIALOG, dialog_bounds, corner);

    /* Title and message, clipped to the content area: they are not wrapped, and
     * a long one would run past the dialog. A full clip stack draws them
     * unclipped rather than not at all.
     */
    float content_x = dialog_x + IUI_DIALOG_PADDING;
    float content_y = dialog_y + IUI_DIALOG_PADDING;
    bool clipped = iui_push_clip(
        ctx, (iui_rect_t) {content_x, dialog_y,
                           dialog_w - IUI_DIALOG_PADDING * 2.f, dialog_h});
    if (dialog->title) {
        iui_internal_draw_text(ctx, content_x, content_y, dialog->title,
                               ctx->colors.on_surface);
        content_y += ctx->font_height * 1.5f + IUI_DIALOG_CONTENT_SPACING;
    }
    if (dialog->message)
        iui_internal_draw_text(ctx, content_x, content_y, dialog->message,
                               ctx->colors.on_surface_variant);
    if (clipped)
        iui_pop_clip(ctx);

    /* Buttons are right-aligned in label order, so the primary (last) action is
     * rightmost and filled; the others use the text style.
     */
    float btn_y =
        dialog_y + dialog_h - IUI_DIALOG_PADDING - IUI_DIALOG_BUTTON_HEIGHT;
    float btn_x = dialog_x + dialog_w - IUI_DIALOG_PADDING - buttons_width;
    label = btn_count > 0 ? dialog->buttons : NULL;
    for (int i = 0; i < btn_count && label; i++) {
        label = dialog_next_label(label, btn_text, sizeof(btn_text));
        if (!btn_text[0])
            continue;

        float btn_w = iui_get_text_width(ctx, btn_text) + IUI_DIALOG_PADDING;
        iui_rect_t btn_rect = {btn_x, btn_y, btn_w, IUI_DIALOG_BUTTON_HEIGHT};
        iui_state_t state = iui_dialog_button(ctx, btn_rect, IUI_SHAPE_FULL,
                                              btn_text, i == btn_count - 1);

        /* Handle click (only after frame protection), auto-closing */
        if (armed && state == IUI_STATE_PRESSED) {
            iui_consume_left_click(ctx);
            dialog->selected_button = i;
            dialog->open = false;
            iui_overlay_modal_release(ctx, dialog);
            return i;
        }

        btn_x += btn_w + IUI_DIALOG_BUTTON_SPACING;
    }

    /* End modal content (but keep modal active for next frame) */
    iui_overlay_modal_end(ctx, dialog);

    return -1;
}

/* Full-Screen Dialog Implementation
 *
 * Reference: https://m3.material.io/components/dialogs
 */

void iui_fullscreen_dialog_open(iui_fullscreen_dialog_state *dialog,
                                const char *title)
{
    if (!dialog)
        return;

    dialog->title = title;
    dialog->open = true;
    dialog->action_count = 0;
    dialog->action_x = 0.f;
}

void iui_fullscreen_dialog_close(iui_fullscreen_dialog_state *dialog)
{
    if (!dialog)
        return;

    dialog->open = false;
    dialog->title = NULL;
    dialog->action_count = 0;
}

/* Full-screen surface content
 *
 * Widgets lay out inside the current window, so content drawn on a full-screen
 * surface (begun outside any window, or over one) gets a window of its own
 * covering @content, clipped to @bounds (the whole surface, so header actions
 * drawn after begin stay visible). The caller's window and layout are saved
 * and restored by surface_content_end(). One surface can be active at a time.
 */
static bool surface_content_begin(iui_context *ctx,
                                  iui_rect_t content,
                                  iui_rect_t bounds)
{
    if (ctx->surface.active || !iui_push_clip(ctx, bounds))
        return false;

    ctx->surface.saved_window = ctx->current_window;
    ctx->surface.saved_layout = ctx->layout;
    ctx->surface.saved_clip_depth = ctx->window_clip_depth;
    ctx->surface.saved_scroll = ctx->active_scroll;
    ctx->surface.saved_scroll_viewport = ctx->scroll_viewport;
    ctx->surface.saved_scroll_start[0] = ctx->scroll_content_start_x;
    ctx->surface.saved_scroll_start[1] = ctx->scroll_content_start_y;
    ctx->surface.saved_scroll_start[2] = ctx->scroll_content_start_width;
    ctx->active_scroll = NULL;
    ctx->surface.active = true;

    /* iui_newline() indents rows by two paddings from the window edge */
    float inset = ctx->padding * 2.f;
    ctx->surface.window = (iui_window) {
        .id = iui_hash_str("fullscreen_surface"),
        .pos = {content.x - inset, content.y},
        .width = content.width + inset * 2.f,
        .height = content.height,
    };
    ctx->current_window = &ctx->surface.window;
    ctx->window_clip_depth = ctx->clip.depth;
    ctx->layout =
        (iui_rect_t) {content.x, content.y, content.width, ctx->row_height};
    return true;
}

static void surface_content_end(iui_context *ctx)
{
    if (!ctx->surface.active)
        return;

    ctx->current_window = ctx->surface.saved_window;
    ctx->layout = ctx->surface.saved_layout;
    ctx->active_scroll = ctx->surface.saved_scroll;
    ctx->scroll_viewport = ctx->surface.saved_scroll_viewport;
    ctx->scroll_content_start_x = ctx->surface.saved_scroll_start[0];
    ctx->scroll_content_start_y = ctx->surface.saved_scroll_start[1];
    ctx->scroll_content_start_width = ctx->surface.saved_scroll_start[2];
    /* Drop clips the content left open, then this surface's own */
    ctx->clip.depth = ctx->window_clip_depth;
    ctx->window_clip_depth = ctx->surface.saved_clip_depth;
    iui_pop_clip(ctx);
    ctx->surface.active = false;
}

bool iui_fullscreen_dialog_begin(iui_context *ctx,
                                 iui_fullscreen_dialog_state *dialog,
                                 float screen_width,
                                 float screen_height)
{
    if (!ctx || !dialog)
        return false;

    /* If dialog was closed externally, clean up the orphaned modal state to
     * prevent blocking other modals.
     */
    if (!dialog->open) {
        iui_overlay_modal_release(ctx, dialog);
        return false;
    }


    /* Reset action count for this frame */
    dialog->action_count = 0;

    /* Begin modal blocking */
    iui_overlay_modal_begin(ctx, "fullscreen_dialog_modal", dialog);

    /* Full screen bounds */
    iui_rect_t screen_bounds = {0, 0, screen_width, screen_height};
    iui_register_blocking_region(ctx, screen_bounds);

    /* Draw full-screen surface background */
    iui_emit_box(ctx, screen_bounds, 0.f, ctx->colors.surface);

    /* Header bar dimensions */
    float header_h = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT;
    float padding = IUI_FULLSCREEN_DIALOG_PADDING;
    float touch_target = 48.f;

    /* Close (X) icon button on the left */
    iui_rect_t close_rect = {padding, (header_h - touch_target) * 0.5f,
                             touch_target, touch_target};
    iui_state_t close_state = iui_icon_action(ctx, close_rect, "close", 24.f,
                                              ctx->colors.on_surface_variant,
                                              ctx->colors.on_surface_variant);

    /* Handle close click */
    if (iui_overlay_modal_armed(ctx, dialog) &&
        close_state == IUI_STATE_PRESSED) {
        iui_consume_left_click(ctx);
        iui_fullscreen_dialog_close(dialog);
        iui_overlay_modal_release(ctx, dialog);
        return false;
    }

    /* Draw title after close icon */
    if (dialog->title) {
        float title_x = padding + touch_target + padding * 0.5f;
        float title_y = (header_h - ctx->font_height) * 0.5f;
        iui_internal_draw_text(ctx, title_x, title_y, dialog->title,
                               ctx->colors.on_surface);
    }

    /* Store action x position for iui_fullscreen_dialog_action */
    dialog->action_x = screen_width - padding;

    /* Content area below the header, laid out like a window */
    iui_rect_t content = {padding, header_h + padding,
                          screen_width - padding * 2.f,
                          screen_height - header_h - padding * 2.f};
    if (!surface_content_begin(ctx, content, screen_bounds)) {
        iui_overlay_modal_end(ctx, dialog);
        return false;
    }
    return true;
}

bool iui_fullscreen_dialog_action(iui_context *ctx,
                                  iui_fullscreen_dialog_state *dialog,
                                  const char *label)
{
    if (!ctx || !dialog || !dialog->open || !label ||
        !iui_overlay_modal_owns(ctx, dialog))
        return false;

    /* Max 2 actions */
    if (dialog->action_count >= IUI_FULLSCREEN_DIALOG_MAX_ACTIONS)
        return false;

    float header_h = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT;
    float btn_padding = 16.f;
    float btn_height = 36.f;

    /* Calculate button width */
    float text_w = iui_get_text_width(ctx, label);
    float btn_w = text_w + btn_padding * 2.f;

    /* Position button from right */
    dialog->action_x -= btn_w;
    float btn_x = dialog->action_x;
    float btn_y = (header_h - btn_height) * 0.5f;
    dialog->action_x -= 8.f; /* spacing between actions */

    iui_rect_t btn_rect = {btn_x, btn_y, btn_w, btn_height};

    /* First action is the primary (filled) one, the rest use text style */
    iui_state_t state = iui_dialog_button(ctx, btn_rect, IUI_SHAPE_FULL, label,
                                          dialog->action_count == 0);
    dialog->action_count++;

    bool clicked =
        iui_overlay_modal_armed(ctx, dialog) && state == IUI_STATE_PRESSED;
    if (clicked)
        iui_consume_left_click(ctx);
    return clicked;
}

void iui_fullscreen_dialog_end(iui_context *ctx,
                               iui_fullscreen_dialog_state *dialog)
{
    if (!ctx || !dialog)
        return;

    surface_content_end(ctx);

    /* An action handler closed the dialog during this frame */
    if (!dialog->open) {
        iui_overlay_modal_release(ctx, dialog);
        return;
    }

    /* End modal content */
    iui_overlay_modal_end(ctx, dialog);
}
