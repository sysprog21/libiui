/* Input event handling */

#include "internal.h"

/* Mouse position update */
static void input_mouse_pos(iui_context *ctx, float x, float y)
{
    if (!ctx || !isfinite(x) || !isfinite(y))
        return;
    ctx->mouse_pos = (iui_vec2) {x, y};
}

/* Multi-button mouse update
 * @pressed: buttons pressed this frame
 * @released: buttons released this frame
 */
static void input_mouse_buttons(iui_context *ctx,
                                uint8_t pressed,
                                uint8_t released)
{
    if (!ctx)
        return;

    /* Strip the release of a consumed click. A new left press means that
     * release was lost (e.g. the button went up outside the window) or, if
     * delivered in the same batch, belongs to the new click; either way the
     * flag is stale and the release must pass through.
     */
    if (ctx->suppress_left_release) {
        if (pressed & IUI_MOUSE_LEFT) {
            ctx->suppress_left_release = false;
        } else if (released & IUI_MOUSE_LEFT) {
            released &= ~IUI_MOUSE_LEFT;
            ctx->suppress_left_release = false;
        }
    }

    /* Both edges in one call are a click: the press came first. Across calls
     * the order is kept: a release followed by a new press leaves the button
     * held, and the release keeps the press position of its own click. A
     * release of that new press in the same frame keeps the mark of the earlier
     * one, so consuming the new click does not hide it.
     */
    if (pressed & IUI_MOUSE_LEFT) {
        ctx->left_release_first = (ctx->mouse_released & IUI_MOUSE_LEFT) != 0;
        ctx->left_press_pos = ctx->mouse_pos;
        ctx->left_press_frame = ctx->input_frame;
    }
    if (released & IUI_MOUSE_LEFT) {
        ctx->left_release_press_pos = ctx->left_press_pos;
        ctx->left_release_pos = ctx->mouse_pos;
        ctx->left_release_frame = ctx->left_press_frame;
    }
    ctx->mouse_pressed |= pressed;
    ctx->mouse_released |= released;
    /* Update held buttons: add newly pressed, remove newly released */
    ctx->mouse_held |= pressed;
    ctx->mouse_held &= ~released;
}

void iui_consume_left_click(iui_context *ctx)
{
    ctx->suppress_left_release = (ctx->mouse_held & IUI_MOUSE_LEFT) != 0;

    /* A release that ended an earlier click this frame is not part of the
     * consumed one: widgets drawn later still see it.
     */
    if (!(ctx->left_release_first && (ctx->mouse_pressed & IUI_MOUSE_LEFT)))
        ctx->mouse_released &= ~IUI_MOUSE_LEFT;
    ctx->mouse_pressed &= ~IUI_MOUSE_LEFT;
    ctx->mouse_held &= ~IUI_MOUSE_LEFT;

    /* Finish any drags whose release will now be hidden from widgets. */
    ctx->resizing_window = NULL;
    ctx->dragging_window = NULL;
    ctx->scroll_dragging = NULL;
}

/* Keyboard key update (navigation keys) */
static void input_key(iui_context *ctx, int key)
{
    if (!ctx)
        return;
    ctx->key_pressed = key;
}

/* Text character input */
static void input_char(iui_context *ctx, int codepoint)
{
    if (!ctx)
        return;
    ctx->char_input = codepoint;
}

/* Modifier keys update (Ctrl/Shift/Alt) */
static void input_modifiers(iui_context *ctx, uint8_t modifiers)
{
    if (!ctx)
        return;
    ctx->modifiers = modifiers;
}

/* Scroll wheel update */
static void input_scroll(iui_context *ctx, float dx, float dy)
{
    if (!ctx)
        return;

    /* Accumulate scroll delta for this frame
     *
     * Will be applied in iui_scroll_begin if mouse is over viewport
     */
    ctx->scroll_wheel_dx += dx;
    ctx->scroll_wheel_dy += dy;
}

void iui_input(iui_context *ctx, const iui_input_t *event)
{
    if (!ctx || !event)
        return;
    switch (event->type) {
    case IUI_INPUT_MOUSE_POS:
        input_mouse_pos(ctx, event->x, event->y);
        break;
    case IUI_INPUT_MOUSE_BUTTONS:
        input_mouse_buttons(ctx, event->pressed, event->released);
        break;
    case IUI_INPUT_KEY:
        input_key(ctx, event->key);
        break;
    case IUI_INPUT_CHAR:
        input_char(ctx, event->codepoint);
        break;
    case IUI_INPUT_MODIFIERS:
        input_modifiers(ctx, event->modifiers);
        break;
    case IUI_INPUT_SCROLL:
        input_scroll(ctx, event->x, event->y);
        break;
    }
}

/* Clear input edges after widgets have consumed the frame. */
void iui_input_frame_end(iui_context *ctx)
{
    if (!ctx)
        return;
    ctx->mouse_pressed = 0;
    ctx->mouse_released = 0;
    ctx->left_release_first = false;
    ctx->key_pressed = IUI_KEY_NONE;
    ctx->char_input = 0;
    ctx->input_frame++;
    /* Note: scroll_wheel_dx/dy cleared after scroll regions process them */
}
