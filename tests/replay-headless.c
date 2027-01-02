/*
 * Replay adapter for the headless port
 *
 * The headless port takes a frame's input whole (iui_headless_inject_input()),
 * so this adapter queues the events of a frame with the helpers of port.h that
 * every port uses, and injects the frame when the replay asks for it.
 */

#include <string.h>

#include "../ports/headless.h"
#include "replay.h"

static struct {
    iui_pixel_format_t format;
    iui_port_input queued;
    iui_port_key_queue keys;
} H;

static iui_port_ctx *open_port(iui_pixel_format_t format, const char **reason)
{
    memset(&H, 0, sizeof(H));
    H.format = format;
    iui_port_ctx *port =
        iui_headless_init_format(REPLAY_WIDTH, REPLAY_HEIGHT, 0, format);
    if (!port)
        *reason = "iui_headless_init_format failed";
    return port;
}

static iui_port_ctx *open_argb(const char **reason)
{
    return open_port(IUI_PIXEL_ARGB8888, reason);
}

static iui_port_ctx *open_rgb565(const char **reason)
{
    return open_port(IUI_PIXEL_RGB565, reason);
}

static void close_port(iui_port_ctx *port)
{
    g_iui_port.shutdown(port);
}

static bool send(iui_port_ctx *port, const replay_event *ev)
{
    (void) port;
    switch (ev->type) {
    case REPLAY_MOVE:
        H.queued.mouse_x = ev->x;
        H.queued.mouse_y = ev->y;
        break;
    case REPLAY_PRESS:
    case REPLAY_RELEASE:
        iui_port_queue_button_after(&H.queued, &H.keys, ev->buttons,
                                    ev->type == REPLAY_PRESS, H.queued.mouse_x,
                                    H.queued.mouse_y);
        break;
    case REPLAY_KEY:
        return iui_port_key_queue_push(&H.keys, (iui_key_code_t) ev->key,
                                       ev->modifiers, 0);
    case REPLAY_CHAR:
        return iui_port_key_queue_push(&H.keys, IUI_KEY_NONE, 0, ev->codepoint);
    case REPLAY_TEXT:
        for (const char *s = ev->text; *s;) {
            uint32_t cp;
            size_t len = replay_utf8_decode(s, &cp);
            if (!len || !iui_port_key_queue_push(&H.keys, IUI_KEY_NONE, 0, cp))
                return false;
            s += len;
        }
        break;
    case REPLAY_WHEEL:
        H.queued.scroll_x += ev->x * IUI_PORT_WHEEL_STEP;
        H.queued.scroll_y += ev->y * IUI_PORT_WHEEL_STEP;
        break;
    case REPLAY_STEP:
        break;
    case REPLAY_MOVE_TO: /* the harness resolves it first */
        return false;
    }
    return true;
}

static void deliver(iui_port_ctx *port)
{
    iui_port_input frame;
    iui_port_take_frame_input(&frame, &H.queued, &H.keys);
    iui_headless_inject_input(port, &frame);
}

static const replay_adapter argb = {
    "headless", open_argb, close_port, send, deliver, iui_headless_get_pixel};
static const replay_adapter rgb565 = {
    "headless-rgb565", open_rgb565,           close_port, send,
    deliver,           iui_headless_get_pixel};

const replay_adapter *replay_adapter_headless(iui_pixel_format_t format)
{
    return format == IUI_PIXEL_RGB565 ? &rgb565 : &argb;
}
