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

/* Walk over the non-empty labels among the first @count of a
 * semicolon-separated list, starting at @next (NULL after the last label)
 */
typedef struct {
    const char *next;
    int index, count; /* position in the list of the next label */
} dialog_labels;

/* Copy the next non-empty label into @out, cut on a code point boundary if @out
 * cannot hold all of it, so the copy never ends in a partial UTF-8 sequence.
 *
 * Returns the label's position in the list, empty labels counted, or -1 when no
 * label is left.
 */
static int dialog_next_label(iui_context *ctx,
                             dialog_labels *it,
                             char *out,
                             size_t out_size)
{
    while (it->next && it->index < it->count) {
        const char *p = it->next, *end = strchr(p, ';');
        size_t len = end ? (size_t) (end - p) : strlen(p);
        it->next = end ? end + 1 : NULL;
        int index = it->index++;
        if (len > out_size - 1)
            iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_DIALOG_LABEL);
        len = iui_utf8_clamp_pos(p, out_size - 1, len);
        if (len == 0)
            continue;
        memcpy(out, p, len);
        out[len] = '\0';
        return index;
    }
    return -1;
}

/* Button label widths kept from sizing the dialog for drawing its buttons;
 * labels past this many are measured again
 */
#define DIALOG_CACHED_WIDTHS 8

void ov_dialog_open(iui_dialog_state *dialog,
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

    /* A reopened dialog fades in from nothing, also when its begin was not
     * called while closed and so left the old fade-out where it stopped
     */
    if (!dialog->open)
        dialog->scrim = 0.f;
    dialog->open = true;
    dialog->button_count = dialog_count_buttons(buttons);
}

void ov_dialog_close(iui_dialog_state *dialog)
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

static int ov_dialog_begin_surface(iui_context *ctx,
                                   iui_dialog_state *dialog,
                                   float screen_width,
                                   float screen_height);

int ov_dialog_begin(iui_context *ctx,
                    iui_dialog_state *state,
                    float screen_width,
                    float screen_height)
{
    bool was_open = state && state->open;
    int result =
        ov_dialog_begin_surface(ctx, state, screen_width, screen_height);

    /* Once closed, the scrim fades out over the frames that follow; the frame
     * that closed it from a button drew its scrim with the surface already
     */
    if (ctx && state && !was_open)
        iui_modal_scrim_fade_out(ctx, &state->scrim, screen_width,
                                 screen_height);
    return result;
}

static int ov_dialog_begin_surface(iui_context *ctx,
                                   iui_dialog_state *dialog,
                                   float screen_width,
                                   float screen_height)
{
    if (!ctx || !dialog)
        return -1;

    /* Closed via ov_dialog_close(): release the modal it still holds */
    if (!iui_overlay_modal_enter(ctx, dialog, dialog->open))
        return -1;

    /* Escape dismisses the dialog without choosing a button */
    if (iui_overlay_escape_end(ctx, dialog)) {
        ov_dialog_close(dialog);
        iui_modal_scrim_fade_out(ctx, &dialog->scrim, screen_width,
                                 screen_height);
        return -1;
    }

    /* Calculate dialog dimensions based on content */
    float title_width = 0.f, message_width = 0.f, buttons_width = 0.f;

    if (dialog->title)
        title_width = iui_get_text_width(ctx, dialog->title);
    if (dialog->message)
        message_width = iui_get_text_width(ctx, dialog->message);

    /* Total width of the buttons, walking the label list once */
    int btn_count = dialog->buttons ? dialog->button_count : 0;
    const dialog_labels all_labels = {dialog->buttons, 0, btn_count};
    dialog_labels it = all_labels;
    char label_buf[64];
    float label_w[DIALOG_CACHED_WIDTHS] = {0};
    int labeled = 0;
    while (dialog_next_label(ctx, &it, label_buf, sizeof(label_buf)) >= 0) {
        float w = iui_get_text_width(ctx, label_buf);
        if (labeled < DIALOG_CACHED_WIDTHS)
            label_w[labeled] = w;
        buttons_width += w + IUI_DIALOG_PADDING;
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
    float corner = IUI_DIALOG_CORNER_RADIUS;
    iui_rect_t dialog_bounds =
        iui_modal_surface(ctx, dialog_w, dialog_h, corner, screen_width,
                          screen_height, &dialog->scrim);
    float dialog_x = dialog_bounds.x, dialog_y = dialog_bounds.y;

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_DIALOG, dialog_bounds, corner);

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
    int clicked = -1;
    it = all_labels;
    for (int k = 0;; k++) {
        int i = dialog_next_label(ctx, &it, label_buf, sizeof(label_buf));
        if (i < 0)
            break;
        float text_w = k < DIALOG_CACHED_WIDTHS
                           ? label_w[k]
                           : iui_get_text_width(ctx, label_buf);
        float btn_w = text_w + IUI_DIALOG_PADDING;
        iui_rect_t btn_rect = {btn_x, btn_y, btn_w, IUI_DIALOG_BUTTON_HEIGHT};
        iui_state_t state =
            iui_dialog_button(ctx, btn_rect, IUI_SHAPE_FULL, label_buf, text_w,
                              i == btn_count - 1);

        /* A click closes the dialog */
        if (iui_overlay_clicked(ctx, state)) {
            dialog->selected_button = clicked = i;
            dialog->open = false;
            break;
        }

        btn_x += btn_w + IUI_DIALOG_BUTTON_SPACING;
    }

    /* End modal content, keeping the modal for the next frame unless a button
     * closed the dialog
     */
    iui_overlay_modal_end(ctx, dialog, dialog->open);
    return clicked;
}

/* Full-Screen Dialog Implementation
 *
 * Reference: https://m3.material.io/components/dialogs
 */

void ov_fullscreen_open(iui_fullscreen_dialog_state *dialog, const char *title)
{
    if (!dialog)
        return;

    dialog->title = title;
    dialog->open = true;
    dialog->action_count = 0;
    dialog->action_x = 0.f;
}

void ov_fullscreen_close(iui_fullscreen_dialog_state *dialog)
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
 * drawn after begin stay visible) regardless of the caller's clip. The caller's
 * window and layout are saved and restored by surface_content_end(). One
 * surface can be active at a time.
 */
static bool surface_content_begin(iui_context *ctx,
                                  iui_rect_t content,
                                  iui_rect_t bounds)
{
    /* The surface covers the screen, not just the window it is begun in */
    if (ctx->surface.active || !iui_push_clip_unbounded(ctx, bounds))
        return false;

    ctx->surface.saved_window = ctx->current_window;
    ctx->surface.saved_layout = ctx->layout;
    ctx->surface.saved_table = ctx->table;
    ctx->table = NULL;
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
        .id = IUI_HASH_FULLSCREEN_SURFACE,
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

    ctx->table = ctx->surface.saved_table; /* drops one the content left open */
    ctx->current_window = ctx->surface.saved_window;
    ctx->layout = ctx->surface.saved_layout;
    ctx->active_scroll = ctx->surface.saved_scroll;
    ctx->scroll_viewport = ctx->surface.saved_scroll_viewport;
    ctx->scroll_content_start_x = ctx->surface.saved_scroll_start[0];
    ctx->scroll_content_start_y = ctx->surface.saved_scroll_start[1];
    ctx->scroll_content_start_width = ctx->surface.saved_scroll_start[2];
    /* Drop clips the content left open, then this surface's own */
    if (ctx->clip.depth != ctx->window_clip_depth)
        iui_status_report(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
    ctx->clip.depth = ctx->window_clip_depth;
    ctx->window_clip_depth = ctx->surface.saved_clip_depth;
    iui_pop_clip(ctx);
    ctx->surface.active = false;
}

bool ov_fullscreen_begin(iui_context *ctx,
                         iui_fullscreen_dialog_state *dialog,
                         float screen_width,
                         float screen_height)
{
    if (!ctx || !dialog)
        return false;

    /* If dialog was closed externally, clean up the orphaned modal state to
     * prevent blocking other modals; otherwise begin modal blocking.
     */
    if (!iui_overlay_modal_enter(ctx, dialog, dialog->open))
        return false;

    /* Escape closes the dialog, like its close button */
    if (iui_overlay_escape_end(ctx, dialog)) {
        ov_fullscreen_close(dialog);
        return false;
    }

    /* Reset action count for this frame */
    dialog->action_count = 0;

    /* Header bar dimensions */
    float header_h = IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT;
    float padding = IUI_FULLSCREEN_DIALOG_PADDING;

    /* Enter the surface first, so the surface and header are clipped to the
     * screen rather than to a window the dialog is begun in. Content lays out
     * below the header, like a window.
     */
    iui_rect_t screen_bounds = {0, 0, screen_width, screen_height};
    iui_rect_t content = {padding, header_h + padding,
                          screen_width - padding * 2.f,
                          screen_height - header_h - padding * 2.f};
    if (!surface_content_begin(ctx, content, screen_bounds)) {
        /* Another full-screen surface is rendering (this dialog was begun
         * inside it) or the clip stack is full: this one cannot show, so it
         * must neither paint nor hold a modal slot that blocks the content it
         * was begun from.
         */
        iui_overlay_modal_release(ctx, dialog);
        return false;
    }

    /* Surface with the close (X) icon button on the left */
    if (iui_fullscreen_surface(ctx, screen_width, screen_height, header_h,
                               padding, "close", IUI_ICON_BUTTON_ICON_SIZE)) {
        ov_fullscreen_close(dialog);
        surface_content_end(ctx);
        iui_overlay_modal_end(ctx, dialog, false);
        return false;
    }

    /* Draw title after close icon */
    if (dialog->title) {
        float title_x = padding + IUI_ICON_BUTTON_TOUCH_TARGET + padding * 0.5f;
        float title_y = (header_h - ctx->font_height) * 0.5f;
        iui_internal_draw_text(ctx, title_x, title_y, dialog->title,
                               ctx->colors.on_surface);
    }

    /* Store action x position for ov_fullscreen_item */
    dialog->action_x = screen_width - padding;
    return true;
}

bool ov_fullscreen_item(iui_context *ctx,
                        iui_fullscreen_dialog_state *dialog,
                        const char *label)
{
    if (!ctx || !dialog || !dialog->open || !label ||
        !iui_overlay_modal_owns(ctx, dialog))
        return false;

    /* Max 2 actions */
    if (dialog->action_count >= IUI_FULLSCREEN_DIALOG_MAX_ACTIONS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_DIALOG_ACTIONS);
        return false;
    }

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
                                          text_w, dialog->action_count == 0);
    dialog->action_count++;
    return iui_overlay_clicked(ctx, state);
}

void ov_fullscreen_end(iui_context *ctx, iui_fullscreen_dialog_state *dialog)
{
    if (!ctx || !dialog)
        return;

    surface_content_end(ctx);

    /* End modal content, releasing it if an action handler closed the dialog
     * during this frame
     */
    iui_overlay_modal_end(ctx, dialog, dialog->open);
}
