/*
 * SDL2 Backend Implementation for libiui
 *
 * This file implements the iui_port_t interface using SDL2. All HiDPI scaling
 * is handled transparently.
 *
 * Architecture:
 *   SDL2 only creates the window, collects events and presents pixels. All
 *   drawing is done by the software rasterizer of port-sw.h into a plain
 *   framebuffer in physical pixels (ARGB32, or RGB565 when built with
 *   IUI_PORT_SURFACE_FORMAT set to IUI_PIXEL_RGB565), which end_frame uploads
 *   to a streaming texture of the same format with SDL_UpdateTexture, using the
 *   pitch of the framebuffer, and copies to the window. The pixels therefore
 *   match those of every other port.
 */

#include <SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <iui_config.h>
#include "iui.h"
#include "port-sw.h"
#include "port.h"

/* SDL2 port context - holds all platform-specific state. */
struct iui_port_ctx {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture; /* framebuffer upload target, surface-sized */

    /* Framebuffer in physical pixels, drawn by the rasterizer of port-sw.h,
     * with the HiDPI scale factor
     */
    iui_sw_surface_t surface;

    /* The framebuffer or texture could not be sized to the window: end_frame
     * draws nothing until begin_frame has made them again
     */
    bool resize_failed;

    /* Timing */
    Uint64 last_frame_ticks;
    float delta_time;

    /* Event state */
    bool running;
    bool exit_requested;

    /* Input queued by the events of poll_events, and this frame's input taken
     * from it at its end
     */
    iui_port_input queued_input, frame_input;
    iui_port_key_queue keys; /* keys and text not handed out yet */

    /* Callbacks (stored for get_renderer_callbacks) */
    iui_renderer_t render_ops;
    iui_vector_t vector_ops;
};

/* Port Interface Implementation (iui_port_t) */

static iui_port_ctx *sdl2_init(int width, int height, const char *title)
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return NULL;
    }

    SDL_Window *window = SDL_CreateWindow(
        title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
        SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return NULL;
    }

    /* Only the upload and the copy to the window are left to the renderer, so a
     * software one (a display without acceleration) is as good
     */
    SDL_Renderer *renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer)
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC);
    if (!renderer)
        renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return NULL;
    }

    SDL_StartTextInput();

    iui_port_ctx *ctx = (iui_port_ctx *) calloc(1, sizeof(iui_port_ctx));
    if (!ctx) {
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return NULL;
    }

    ctx->window = window;
    ctx->renderer = renderer;
    ctx->running = true;
    ctx->last_frame_ticks = SDL_GetPerformanceCounter();

    return ctx;
}

static void sdl2_shutdown(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    SDL_StopTextInput();
    iui_sw_surface_free(&ctx->surface);
    if (ctx->texture)
        SDL_DestroyTexture(ctx->texture);
    if (ctx->renderer)
        SDL_DestroyRenderer(ctx->renderer);
    if (ctx->window)
        SDL_DestroyWindow(ctx->window);
    SDL_Quit();
    free(ctx);
}

/* Size the framebuffer and its texture to the renderer output, and take the
 * HiDPI scale factor from it: physical over logical width, 1:1 if the sizes are
 * unavailable. It changes when the window moves to a display with another pixel
 * ratio.
 *
 * Returns false when no framebuffer or texture could be made, so nothing is
 * drawn until a later call succeeds.
 */
static bool sdl2_update_scale_once(iui_port_ctx *ctx)
{
    float scale = 1.f;
    int window_w, render_w, render_h;
    SDL_GetWindowSize(ctx->window, &window_w, NULL);
    if (SDL_GetRendererOutputSize(ctx->renderer, &render_w, &render_h) != 0)
        return false;
    if (window_w > 0 && render_w > 0)
        scale = (float) render_w / (float) window_w;

    if (!iui_sw_surface_resize_format(&ctx->surface, render_w, render_h, scale,
                                      IUI_PORT_SURFACE_FORMAT))
        return false;

    Uint32 tex_format = SDL_PIXELFORMAT_ARGB8888;
    if (iui_sw_surface_format(&ctx->surface) == IUI_PIXEL_RGB565)
        tex_format = SDL_PIXELFORMAT_RGB565;
    Uint32 cur_format = 0;
    int tex_w = 0, tex_h = 0;
    if (ctx->texture)
        SDL_QueryTexture(ctx->texture, &cur_format, NULL, &tex_w, &tex_h);
    if (!ctx->texture || tex_w != render_w || tex_h != render_h ||
        cur_format != tex_format) {
        if (ctx->texture)
            SDL_DestroyTexture(ctx->texture);
        ctx->texture =
            SDL_CreateTexture(ctx->renderer, tex_format,
                              SDL_TEXTUREACCESS_STREAMING, render_w, render_h);
        if (!ctx->texture) {
            SDL_Log("SDL_CreateTexture failed: %s", SDL_GetError());
            return false;
        }
    }
    return true;
}

/* Drop the texture; begin_frame makes it again */
static void sdl2_drop_texture(iui_port_ctx *ctx)
{
    if (ctx->texture)
        SDL_DestroyTexture(ctx->texture);
    ctx->texture = NULL;
}

/* sdl2_update_scale_once() that records a failure, for begin_frame to retry */
static bool sdl2_update_scale(iui_port_ctx *ctx)
{
    ctx->resize_failed = !sdl2_update_scale_once(ctx);
    return !ctx->resize_failed;
}

static void sdl2_configure(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    sdl2_update_scale(ctx);

    /* Renderer and vector callbacks draw on the surface, which is the user data
     * of both
     */
    iui_sw_surface_bind(&ctx->surface, &ctx->render_ops, &ctx->vector_ops);
}

/* Decode the code point at the start of @s, of @len > 0 bytes, into @cp.
 * Returns the bytes it takes, at least one. @cp is 0 for a sequence that is
 * malformed, cut short, overlong, a surrogate or beyond U+10FFFF, of which only
 * its first byte is taken.
 */
static size_t sdl2_utf8_decode(const char *s, size_t len, uint32_t *cp)
{
    const unsigned char *u = (const unsigned char *) s;
    static const uint32_t min[] = {0, 0, 0x80, 0x800, 0x10000};
    size_t n = u[0] >= 0xF0 ? 4 : u[0] >= 0xE0 ? 3 : u[0] >= 0xC0 ? 2 : 1;
    *cp = 0;
    if (u[0] < 0x80) {
        *cp = u[0];
        return 1;
    }
    if (n == 1 || u[0] > 0xF4 || len < n)
        return 1;
    uint32_t v = u[0] & (0x7F >> n);
    for (size_t i = 1; i < n; i++) {
        if ((u[i] & 0xC0) != 0x80)
            return 1;
        v = v << 6 | (u[i] & 0x3F);
    }
    if (v >= min[n] && v <= 0x10FFFF && (v < 0xD800 || v > 0xDFFF))
        *cp = v;
    return *cp ? n : 1;
}

static bool sdl2_poll_events(iui_port_ctx *ctx)
{
    if (!ctx)
        return false;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            iui_port_request_exit(&ctx->running, &ctx->exit_requested);
            break;

        case SDL_RENDER_TARGETS_RESET:
        case SDL_RENDER_DEVICE_RESET:
            /* The texture contents are lost: make it again */
            sdl2_drop_texture(ctx);
            break;

        case SDL_WINDOWEVENT:
            /* Another display can have another pixel ratio */
            switch (event.window.event) {
            case SDL_WINDOWEVENT_SIZE_CHANGED:
#if SDL_VERSION_ATLEAST(2, 0, 18)
            case SDL_WINDOWEVENT_DISPLAY_CHANGED:
#endif
                sdl2_update_scale(ctx);
                break;
            default:
                break;
            }
            break;

        case SDL_MOUSEMOTION:
            ctx->queued_input.mouse_x = (float) event.motion.x;
            ctx->queued_input.mouse_y = (float) event.motion.y;
            break;

        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
            bool down = event.type == SDL_MOUSEBUTTONDOWN;
            float x = (float) event.button.x, y = (float) event.button.y;
            /* Preserve click position on quick clicks (down+up same frame) */
            if (down || ctx->queued_input.mouse_pressed == 0) {
                ctx->queued_input.mouse_x = x;
                ctx->queued_input.mouse_y = y;
            }
            uint8_t button = 0;
            if (event.button.button == SDL_BUTTON_LEFT)
                button = IUI_MOUSE_LEFT;
            else if (event.button.button == SDL_BUTTON_RIGHT)
                button = IUI_MOUSE_RIGHT;
            else if (event.button.button == SDL_BUTTON_MIDDLE)
                button = IUI_MOUSE_MIDDLE;
            iui_port_queue_button_after(&ctx->queued_input, &ctx->keys, button,
                                        down, x, y);
            break;
        }

        case SDL_KEYDOWN: {
            SDL_Keycode key = event.key.keysym.sym;
            iui_key_code_t code = IUI_KEY_NONE;
            if (key == SDLK_BACKSPACE) {
                code = IUI_KEY_BACKSPACE;
            } else if (key == SDLK_DELETE) {
                code = IUI_KEY_DELETE;
            } else if (key == SDLK_LEFT) {
                code = IUI_KEY_LEFT;
            } else if (key == SDLK_RIGHT) {
                code = IUI_KEY_RIGHT;
            } else if (key == SDLK_HOME) {
                code = IUI_KEY_HOME;
            } else if (key == SDLK_END) {
                code = IUI_KEY_END;
            } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                code = IUI_KEY_ENTER;
            } else if (key == SDLK_TAB) {
                code = IUI_KEY_TAB;
            } else if (key == SDLK_ESCAPE) {
                code = IUI_KEY_ESCAPE;
            } else if (key == SDLK_UP) {
                code = IUI_KEY_UP;
            } else if (key == SDLK_DOWN) {
                code = IUI_KEY_DOWN;
            }
            if (code == IUI_KEY_NONE)
                break;

            uint8_t modifiers = 0;
            Uint16 mod = event.key.keysym.mod;
            if (mod & KMOD_CTRL)
                modifiers |= IUI_MOD_CTRL;
            if (mod & KMOD_SHIFT)
                modifiers |= IUI_MOD_SHIFT;
            if (mod & KMOD_ALT)
                modifiers |= IUI_MOD_ALT;
            iui_port_key_queue_push(&ctx->keys, code, modifiers, 0);
            break;
        }

        case SDL_TEXTINPUT: {
            /* Queue every code point. The text is decoded here rather than by
             * SDL_iconv_string(), whose result depends on the platform's iconv
             * and is not always terminated.
             */
            const char *text = event.text.text;
            const char *end = memchr(text, '\0', sizeof(event.text.text));
            size_t len = end ? (size_t) (end - text) : sizeof(event.text.text);
            for (size_t i = 0; i < len;) {
                uint32_t cp;
                i += sdl2_utf8_decode(text + i, len - i, &cp);
                if (cp)
                    iui_port_key_queue_push(&ctx->keys, IUI_KEY_NONE, 0, cp);
            }
            break;
        }

        case SDL_MOUSEWHEEL:
            /* Accumulate scroll deltas in IUI_PORT_WHEEL_STEP units per step; a
             * fractional step (a trackpad) counts as such. SDL's y is the
             * library's sign.
             */
            {
#if SDL_VERSION_ATLEAST(2, 0, 18)
                float wx = event.wheel.preciseX, wy = event.wheel.preciseY;
#else
                float wx = (float) event.wheel.x, wy = (float) event.wheel.y;
#endif

                /* SDL's x is positive to the right, the library's to the left;
                 * a flipped (natural) device reverses both axes.
                 */
                float dir = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED
                                ? -1.f
                                : 1.f;
                ctx->queued_input.scroll_x -= dir * wx * IUI_PORT_WHEEL_STEP;
                ctx->queued_input.scroll_y += dir * wy * IUI_PORT_WHEEL_STEP;
            }
            break;
        }
    }

    /* This frame's events, with one key or code point, oldest first */
    iui_port_take_frame_input(&ctx->frame_input, &ctx->queued_input,
                              &ctx->keys);

    /* Update delta time */
    Uint64 now = SDL_GetPerformanceCounter();
    ctx->delta_time = (float) (now - ctx->last_frame_ticks) /
                      (float) SDL_GetPerformanceFrequency();
    ctx->last_frame_ticks = now;

    /* Cap delta time to prevent jumps (debugger breakpoints) */
    if (ctx->delta_time > 0.1f)
        ctx->delta_time = IUI_PORT_FRAME_DT;

    return ctx->running;
}

static bool sdl2_should_exit(iui_port_ctx *ctx)
{
    return ctx ? ctx->exit_requested : true;
}

static void sdl2_request_exit(iui_port_ctx *ctx)
{
    if (ctx)
        iui_port_request_exit(&ctx->running, &ctx->exit_requested);
}

static void sdl2_get_input(iui_port_ctx *ctx, iui_port_input *input)
{
    if (!ctx || !input)
        return;
    *input = ctx->frame_input;
}

static void sdl2_begin_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    /* A texture that could not be made (or was lost) is made again, so a
     * transient failure does not leave the window blank for good
     */
    if (ctx->resize_failed || !ctx->texture)
        sdl2_update_scale(ctx);

    /* Clear with dark background */
    iui_sw_surface_begin(&ctx->surface, 0xFF282C34);
}

static void sdl2_end_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;
    if (ctx->resize_failed || !ctx->texture || !ctx->surface.pixels)
        return;

    /* Rows can be padded: the pitch is that of the surface */
    if (SDL_UpdateTexture(ctx->texture, NULL, ctx->surface.pixels,
                          iui_sw_surface_pitch(&ctx->surface)) != 0) {
        SDL_Log("SDL_UpdateTexture failed: %s", SDL_GetError());
        sdl2_drop_texture(ctx);
        return;
    }
    if (SDL_RenderCopy(ctx->renderer, ctx->texture, NULL, NULL) != 0) {
        SDL_Log("SDL_RenderCopy failed: %s", SDL_GetError());
        sdl2_drop_texture(ctx);
        return;
    }
    SDL_RenderPresent(ctx->renderer);
}

static iui_renderer_t sdl2_get_renderer_callbacks(iui_port_ctx *ctx)
{
    if (!ctx) {
        iui_renderer_t empty = {0};
        return empty;
    }
    return ctx->render_ops;
}

static const iui_vector_t *sdl2_get_vector_callbacks(iui_port_ctx *ctx)
{
    if (!ctx)
        return NULL;
    return &ctx->vector_ops;
}

static float sdl2_get_delta_time(iui_port_ctx *ctx)
{
    return ctx ? ctx->delta_time : IUI_PORT_FRAME_DT;
}

static void sdl2_get_window_size(iui_port_ctx *ctx, int *width, int *height)
{
    if (!ctx)
        return;
    SDL_GetWindowSize(ctx->window, width, height);
}

/* Global Backend Instance */
const iui_port_t g_iui_port = {
    .init = sdl2_init,
    .shutdown = sdl2_shutdown,
    .configure = sdl2_configure,
    .poll_events = sdl2_poll_events,
    .should_exit = sdl2_should_exit,
    .request_exit = sdl2_request_exit,
    .get_input = sdl2_get_input,
    .begin_frame = sdl2_begin_frame,
    .end_frame = sdl2_end_frame,
    .get_renderer_callbacks = sdl2_get_renderer_callbacks,
    .get_vector_callbacks = sdl2_get_vector_callbacks,
    .get_delta_time = sdl2_get_delta_time,
    .get_window_size = sdl2_get_window_size,
};
