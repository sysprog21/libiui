/*
 * Replay adapter for the WebAssembly port
 *
 * The port runs as Emscripten built it, under Node, in the page of
 * tests/wasm-dom.js. Every event is sent as a DOM event to the listeners that
 * assets/web/iui-wasm.js registers, so it goes through the glue's own
 * translation (pointer position, button numbers, key names, wheel units) and
 * the exported functions of the port. The frame is what the glue presented: the
 * ImageData it converted the framebuffer into, which is what the browser would
 * draw.
 */

#include <emscripten.h>
#include <string.h>

#include "replay.h"

#ifdef REPLAY_WASM_RGB565
_Static_assert(IUI_PORT_SURFACE_FORMAT == IUI_PIXEL_RGB565,
               "REPLAY_WASM_RGB565 needs IUI_PORT_SURFACE_FORMAT as RGB565");
#define ADAPTER_NAME "wasm-rgb565"
#else
_Static_assert(IUI_PORT_SURFACE_FORMAT == IUI_PIXEL_ARGB8888,
               "the ARGB8888 adapter needs the default surface format");
#define ADAPTER_NAME "wasm"
#endif

/* The events, as tests/replay-wasm.js sends them */
enum { JS_MOVE, JS_PRESS, JS_RELEASE, JS_KEY, JS_CHAR, JS_TEXT, JS_WHEEL };

/* The JavaScript bodies stay as written: clang-format would split !== */
/* clang-format off */

/* Send one event to the page. Returns 0 if the page has no listener for it. */
EM_JS(int, replay_send_js, (int kind, double a, double b, const char *text), {
    return Module.replay.send(kind, a, b, text ? UTF8ToString(text) : "");
});

/* Copy the image the glue presented into @dst (REPLAY_WIDTH x REPLAY_HEIGHT x 4
 * bytes).
 *
 * Returns 0 if the page has none or it has another size.
 */
EM_JS(int, replay_copy_js, (uint8_t *dst, int width, int height), {
    const image = Module.page.image;
    if (!image || image.width !== width || image.height !== height)
        return 0;
    HEAPU8.set(image.data, dst);
    /* A frame the glue does not present must not show the last one again */
    Module.page.image = null;
    return 1;
});

/* clang-format on */

static uint8_t frame[(size_t) REPLAY_WIDTH * REPLAY_HEIGHT * 4];
static int frame_valid;

static iui_port_ctx *open_port(const char **reason)
{
    frame_valid = 0;
    iui_port_ctx *port = g_iui_port.init(REPLAY_WIDTH, REPLAY_HEIGHT, "replay");
    if (!port)
        *reason = "the WebAssembly port did not open";
    return port;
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
        return replay_send_js(JS_MOVE, ev->x, ev->y, NULL);
    case REPLAY_PRESS:
        return replay_send_js(JS_PRESS, ev->buttons, 0, NULL);
    case REPLAY_RELEASE:
        return replay_send_js(JS_RELEASE, ev->buttons, 0, NULL);
    case REPLAY_KEY:
        return replay_send_js(JS_KEY, ev->key, ev->modifiers, NULL);
    case REPLAY_CHAR:
        return replay_send_js(JS_CHAR, ev->codepoint, 0, NULL);
    case REPLAY_TEXT:
        return replay_send_js(JS_TEXT, 0, 0, ev->text);
    case REPLAY_WHEEL:
        return replay_send_js(JS_WHEEL, ev->x, ev->y, NULL);
    case REPLAY_STEP:
        break;
    case REPLAY_MOVE_TO: /* the harness resolves it first */
        return false;
    }
    return true;
}

/* The events went to the port as they came; its poll_events() hands them out */
static void deliver(iui_port_ctx *port)
{
    (void) port;
}

static uint32_t pixel(iui_port_ctx *port, int x, int y)
{
    (void) port;
    /* The replay reads the frame pixel by pixel from the first: copy it then */
    if (x == 0 && y == 0)
        frame_valid = replay_copy_js(frame, REPLAY_WIDTH, REPLAY_HEIGHT);
    if (!frame_valid)
        return 0;
    const uint8_t *p = frame + ((size_t) y * REPLAY_WIDTH + (size_t) x) * 4;
    return (uint32_t) p[3] << 24 | (uint32_t) p[0] << 16 |
           (uint32_t) p[1] << 8 | p[2];
}

static const replay_adapter adapter = {ADAPTER_NAME, open_port, close_port,
                                       send,         deliver,   pixel};

const replay_adapter *replay_adapter_wasm(void)
{
    return &adapter;
}
