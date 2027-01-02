/*
 * WebAssembly Backend Implementation for libiui
 *
 * This backend runs in the browser without SDL2, reducing binary size. Key
 * features:
 * - All drawing is done by the software rasterizer of port-sw.h into a plain
 *   framebuffer in physical pixels (ARGB32, or RGB565 when built with
 *   IUI_PORT_SURFACE_FORMAT set to IUI_PIXEL_RGB565); the browser only presents
 *   it with putImageData, so the pixels match those of every other port
 * - Browser-native event handling via exported C functions
 * - Single-threaded design (WebAssembly execution model)
 *
 * JavaScript Integration:
 * - IuiCanvas.init(width, height) - Initialize canvas
 * - IuiCanvas.present(memory, pixels, width, height, pitch, format) - Upload
 *   the framebuffer
 * - IuiCanvas.pixelSize(), IuiCanvas.resizeBacking() - Follow a change of the
 *   device pixel ratio
 * - iui_wasm_mouse_*() - Inject mouse events from JS
 * - iui_wasm_key() - Inject keyboard events from JS
 */

#include <emscripten.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <iui_config.h>
#include "port-sw.h"
#include "port.h"
#include "wasm-exports.h"

/* WebAssembly port context */
struct iui_port_ctx {
    int width, height; /* Logical width/height */

    /* Framebuffer in physical pixels (the canvas size), with the HiDPI scale */
    iui_sw_surface_t surface;

    /* State */
    bool running;
    bool exit_requested;

    /* Timing */
    double last_frame_time;
    float delta_time;

    /* Input queued by JavaScript event handlers, and this frame's input taken
     * from it by poll_events
     */
    iui_port_input queued_input, frame_input;
    iui_port_key_queue keys; /* keys and text not handed out yet */
    uint8_t buttons_down;    /* iui_mouse_button_t pressed on the canvas */

    /* Callbacks */
    iui_renderer_t render_ops;
    iui_vector_t vector_ops;
};

/* Global context for JavaScript callbacks
 *
 * WebAssembly is single-threaded, so this is safe.
 */
static iui_port_ctx *g_wasm_ctx = NULL;

/* Size the framebuffer to @a pixel_w x @a pixel_h physical pixels for the
 * logical width of the port; false if that cannot be done
 *
 * A new size frees the old framebuffer before it allocates the new one, so the
 * heap never holds both (docs/capacity.md). If the new one cannot be had, the
 * old size is made again, which the block just freed has room for, and false
 * tells the caller to try the new size next frame.
 */
static bool wasm_fit_surface(iui_port_ctx *ctx, int pixel_w, int pixel_h)
{
    if (ctx->width <= 0)
        return false;
    int old_w = ctx->surface.width, old_h = ctx->surface.height;
    if (ctx->surface.pixels && (old_w != pixel_w || old_h != pixel_h))
        iui_sw_surface_free(&ctx->surface);
    if (iui_sw_surface_resize_format(&ctx->surface, pixel_w, pixel_h,
                                     (float) pixel_w / (float) ctx->width,
                                     IUI_PORT_SURFACE_FORMAT))
        return true;
    if (old_w > 0 && old_h > 0)
        (void) iui_sw_surface_resize_format(&ctx->surface, old_w, old_h,
                                            (float) old_w / (float) ctx->width,
                                            IUI_PORT_SURFACE_FORMAT);
    return false;
}

/* Port Interface Implementation (iui_port_t) */

static iui_port_ctx *wasm_init(int width, int height, const char *title)
{
    (void) title; /* Browser handles window title */

    iui_port_ctx *ctx = (iui_port_ctx *) calloc(1, sizeof(iui_port_ctx));
    if (!ctx)
        return NULL;

    ctx->width = width;
    ctx->height = height;
    ctx->running = true;

    /* Store global context for JavaScript callbacks */
    g_wasm_ctx = ctx;

    /* Initialize Canvas via JavaScript
     *
     * IuiCanvas is defined in assets/web/iui-wasm.js which must be loaded
     * before the WASM module. This avoids complex EM_ASM with object literals.
     */
    EM_ASM(
        {
            IuiCanvas.init($0, $1);
            IuiCanvas.wheelStep = $2;
        },
        width, height, (double) IUI_PORT_WHEEL_STEP);

    /* The canvas is as many physical pixels as the device pixel ratio makes of
     * the logical size: the framebuffer has the same size, so it is not scaled
     * when presented
     */
    int pixel_w =
        EM_ASM_INT({ return IuiCanvas.ctx ? IuiCanvas.canvas.width : 0; });
    int pixel_h =
        EM_ASM_INT({ return IuiCanvas.ctx ? IuiCanvas.canvas.height : 0; });
    if (!wasm_fit_surface(ctx, pixel_w, pixel_h)) {
        EM_ASM({ IuiCanvas.destroy(); });
        free(ctx);
        g_wasm_ctx = NULL;
        return NULL;
    }

    /* Initialize timing */
    ctx->last_frame_time = emscripten_get_now();

    return ctx;
}

static void wasm_shutdown(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    /* Cleanup Canvas via JavaScript */
    EM_ASM({ IuiCanvas.destroy(); });

    iui_sw_surface_free(&ctx->surface);
    free(ctx);
    g_wasm_ctx = NULL;
}

static void wasm_configure(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    /* Renderer and vector callbacks draw on the surface, which is the user data
     * of both
     */
    iui_sw_surface_bind(&ctx->surface, &ctx->render_ops, &ctx->vector_ops);
}

static bool wasm_poll_events(iui_port_ctx *ctx)
{
    if (!ctx)
        return false;

    /* Re-establish global context each frame. After
     * emscripten_set_main_loop_arg() exits main() via throw "unwind" with
     * -sASYNCIFY, the g_wasm_ctx global (BSS-resident, initialized to NULL) is
     * lost across the main-loop unwind transition. The ctx passed through the
     * port function table remains valid (heap-allocated), so we restore the
     * global here before JS event callbacks reference it.
     */
    g_wasm_ctx = ctx;

    /* A zoom or a move to another display changes the device pixel ratio and
     * with it the size in physical pixels: follow it. The canvas is resized
     * only once the framebuffer has the new size, so a failed allocation leaves
     * both as they were and is tried again next frame.
     */
    int pixel_w = EM_ASM_INT({ return IuiCanvas.pixelSize().width; });
    int pixel_h = EM_ASM_INT({ return IuiCanvas.pixelSize().height; });
    if (pixel_w > 0 && pixel_h > 0 &&
        (pixel_w != ctx->surface.width || pixel_h != ctx->surface.height) &&
        wasm_fit_surface(ctx, pixel_w, pixel_h))
        EM_ASM({ IuiCanvas.resizeBacking(); });

    /* Update delta time */
    double now = emscripten_get_now();
    ctx->delta_time = (float) (now - ctx->last_frame_time) / 1000.f;
    ctx->last_frame_time = now;

    /* Cap delta time to prevent jumps */
    if (ctx->delta_time > 0.1f)
        ctx->delta_time = IUI_PORT_FRAME_DT;

    /* Events were injected through the exported functions since the last frame:
     * take them, with one queued key or code point, for this frame
     */
    iui_port_take_frame_input(&ctx->frame_input, &ctx->queued_input,
                              &ctx->keys);
    return ctx->running;
}

static bool wasm_should_exit(iui_port_ctx *ctx)
{
    return ctx ? ctx->exit_requested : true;
}

static void wasm_request_exit(iui_port_ctx *ctx)
{
    if (ctx)
        iui_port_request_exit(&ctx->running, &ctx->exit_requested);
}

static void wasm_get_input(iui_port_ctx *ctx, iui_port_input *input)
{
    if (!ctx || !input)
        return;
    *input = ctx->frame_input;
}

static void wasm_begin_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    /* Clear with dark background */
    iui_sw_surface_begin(&ctx->surface, 0xFF282C34);
}

static void wasm_end_frame(iui_port_ctx *ctx)
{
    if (!ctx || !ctx->surface.pixels)
        return;

    /* Upload the frame with the pitch and the pixel format of the surface */
    EM_ASM(
        { IuiCanvas.present(HEAPU8.buffer, $0, $1, $2, $3, $4); },
        ctx->surface.pixels, ctx->surface.width, ctx->surface.height,
        iui_sw_surface_pitch(&ctx->surface),
        (int) iui_sw_surface_format(&ctx->surface));
}

static iui_renderer_t wasm_get_renderer_callbacks(iui_port_ctx *ctx)
{
    if (!ctx) {
        iui_renderer_t empty = {0};
        return empty;
    }
    return ctx->render_ops;
}

static const iui_vector_t *wasm_get_vector_callbacks(iui_port_ctx *ctx)
{
    if (!ctx)
        return NULL;
    return &ctx->vector_ops;
}

static float wasm_get_delta_time(iui_port_ctx *ctx)
{
    return ctx ? ctx->delta_time : IUI_PORT_FRAME_DT;
}

static void wasm_get_window_size(iui_port_ctx *ctx, int *width, int *height)
{
    if (!ctx)
        return;
    if (width)
        *width = ctx->width;
    if (height)
        *height = ctx->height;
}

/* Exported Functions for JavaScript Event Injection */

EMSCRIPTEN_KEEPALIVE
void iui_wasm_mouse_motion(int x, int y, int buttons)
{
    if (!g_wasm_ctx)
        return;

    g_wasm_ctx->queued_input.mouse_x = (float) x;
    g_wasm_ctx->queued_input.mouse_y = (float) y;

    /* MouseEvent.buttons uses the iui_mouse_button_t bits (1 left, 2 right, 4
     * middle). A button pressed on the canvas but no longer down was released
     * where no mouseup reached the page (outside the browser window): release
     * it here so a drag does not stick.
     */
    uint8_t up = (uint8_t) (g_wasm_ctx->buttons_down & ~buttons);
    if (up) {
        g_wasm_ctx->buttons_down &= (uint8_t) ~up;
        iui_port_queue_button(&g_wasm_ctx->queued_input, up, false, (float) x,
                              (float) y);
    }
}

EMSCRIPTEN_KEEPALIVE
void iui_wasm_mouse_button(int x, int y, int button, int down)
{
    if (!g_wasm_ctx)
        return;

    /* Map browser button to iui_mouse_button enum:
     * - Browser: 0=left, 1=middle, 2=right
     * - iui: IUI_MOUSE_LEFT=1, IUI_MOUSE_RIGHT=2, IUI_MOUSE_MIDDLE=4
     */
    uint8_t iui_button = 0;
    switch (button) {
    case 0:
        iui_button = IUI_MOUSE_LEFT;
        break;
    case 1:
        iui_button = IUI_MOUSE_MIDDLE;
        break;
    case 2:
        iui_button = IUI_MOUSE_RIGHT;
        break;
    }

    /* Releases arrive from the whole page: only those of a button pressed on
     * the canvas count
     */
    if (down) {
        g_wasm_ctx->buttons_down |= iui_button;
    } else {
        iui_button &= g_wasm_ctx->buttons_down;
        if (!iui_button)
            return;
        g_wasm_ctx->buttons_down &= (uint8_t) ~iui_button;
    }

    g_wasm_ctx->queued_input.mouse_x = (float) x;
    g_wasm_ctx->queued_input.mouse_y = (float) y;
    iui_port_queue_button_after(&g_wasm_ctx->queued_input, &g_wasm_ctx->keys,
                                iui_button, down != 0, (float) x, (float) y);
}

/* Scroll deltas carry the sign of IUI_INPUT_SCROLL (include/iui.h) */
EMSCRIPTEN_KEEPALIVE
void iui_wasm_scroll(float dx, float dy)
{
    if (!g_wasm_ctx || !isfinite(dx) || !isfinite(dy))
        return;

    g_wasm_ctx->queued_input.scroll_x += dx;
    g_wasm_ctx->queued_input.scroll_y += dy;
}

EMSCRIPTEN_KEEPALIVE
int iui_wasm_key(int keycode, int modifiers)
{
    if (!g_wasm_ctx)
        return 0;
    return iui_port_key_queue_push(&g_wasm_ctx->keys, (iui_key_code_t) keycode,
                                   (uint8_t) modifiers, 0);
}

EMSCRIPTEN_KEEPALIVE
int iui_wasm_char(int codepoint)
{
    if (!g_wasm_ctx || codepoint <= 0)
        return 0;
    return iui_port_key_queue_push(&g_wasm_ctx->keys, IUI_KEY_NONE, 0,
                                   (uint32_t) codepoint);
}

EMSCRIPTEN_KEEPALIVE
int iui_wasm_get_width(void)
{
    return g_wasm_ctx ? g_wasm_ctx->width : 0;
}

EMSCRIPTEN_KEEPALIVE
int iui_wasm_get_height(void)
{
    return g_wasm_ctx ? g_wasm_ctx->height : 0;
}

EMSCRIPTEN_KEEPALIVE
void iui_wasm_shutdown(void)
{
    if (!g_wasm_ctx)
        return;
    iui_port_request_exit(&g_wasm_ctx->running, &g_wasm_ctx->exit_requested);
}

/* Global Backend Instance */

const iui_port_t g_iui_port = {
    .init = wasm_init,
    .shutdown = wasm_shutdown,
    .configure = wasm_configure,
    .poll_events = wasm_poll_events,
    .should_exit = wasm_should_exit,
    .request_exit = wasm_request_exit,
    .get_input = wasm_get_input,
    .begin_frame = wasm_begin_frame,
    .end_frame = wasm_end_frame,
    .get_renderer_callbacks = wasm_get_renderer_callbacks,
    .get_vector_callbacks = wasm_get_vector_callbacks,
    .get_delta_time = wasm_get_delta_time,
    .get_window_size = wasm_get_window_size,
};
