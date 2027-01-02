/*
 * SDL2 port: a texture that could not be made, and typed text
 *
 * The port is included to count and to fail the calls it makes into SDL, under
 * SDL's dummy video driver, so no display is needed. Built and run by
 * scripts/check-sdl2-texture.sh, which links SDL; the unit test binary has no
 * SDL headers.
 *
 * Fails the first SDL_CreateTexture and asserts that the frame after it makes a
 * texture, uploads the frame to it, and presents. Then it pushes SDL_TEXTINPUT
 * events, well formed or not, and asserts the code points that reach the
 * frames.
 */

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>

static int create_calls, create_fail_left, upload_calls, copy_calls,
    present_calls;

static SDL_Texture *counting_create_texture(SDL_Renderer *renderer,
                                            Uint32 format,
                                            int access,
                                            int w,
                                            int h)
{
    create_calls++;
    if (create_fail_left > 0) {
        create_fail_left--;
        SDL_SetError("injected texture failure");
        return NULL;
    }
    return SDL_CreateTexture(renderer, format, access, w, h);
}

static int counting_upload(SDL_Texture *texture,
                           const SDL_Rect *rect,
                           const void *pixels,
                           int pitch)
{
    upload_calls++;
    return SDL_UpdateTexture(texture, rect, pixels, pitch);
}

static int counting_copy(SDL_Renderer *renderer,
                         SDL_Texture *texture,
                         const SDL_Rect *src,
                         const SDL_Rect *dst)
{
    copy_calls++;
    return SDL_RenderCopy(renderer, texture, src, dst);
}

static void counting_present(SDL_Renderer *renderer)
{
    present_calls++;
    SDL_RenderPresent(renderer);
}

#define SDL_CreateTexture counting_create_texture
#define SDL_UpdateTexture counting_upload
#define SDL_RenderCopy counting_copy
#define SDL_RenderPresent counting_present
#include "../ports/sdl2.c"

static int failures;

#define CHECK(cond)                                                 \
    do {                                                            \
        if (!(cond)) {                                              \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
            failures++;                                             \
        }                                                           \
    } while (0)

/* Push @utf8 as one SDL_TEXTINPUT event and check the code points the next
 * frames hand out, ended by 0
 */
static void text_input(iui_port_ctx *port,
                       const char *utf8,
                       const uint32_t *want)
{
    SDL_Event e = {.type = SDL_TEXTINPUT};
    SDL_strlcpy(e.text.text, utf8, sizeof(e.text.text));
    CHECK(SDL_PushEvent(&e) > 0);
    iui_port_input in = {0};
    do {
        CHECK(g_iui_port.poll_events(port));
        g_iui_port.get_input(port, &in);
        CHECK(in.text == *want);
    } while (*want++);
}

int main(void)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_RENDER_DRIVER", "software", 1);

    iui_port_ctx *port = g_iui_port.init(320, 240, "texture failure");
    if (!port) {
        fprintf(stderr, "SDL could not open a window: %s\n", SDL_GetError());
        return 1; /* the dummy driver is part of SDL: no window is a failure */
    }

    /* The first texture cannot be made: nothing to draw into yet */
    create_fail_left = 1;
    g_iui_port.configure(port);
    CHECK(create_calls == 1);
    CHECK(port->texture == NULL);
    CHECK(port->resize_failed);
    g_iui_port.end_frame(port);
    CHECK(upload_calls == 0 && copy_calls == 0 && present_calls == 0);

    /* The next frame makes the texture again and presents it */
    g_iui_port.begin_frame(port);
    CHECK(create_calls == 2);
    CHECK(port->texture != NULL);
    CHECK(!port->resize_failed);
    g_iui_port.end_frame(port);
    CHECK(upload_calls == 1 && copy_calls == 1 && present_calls == 1);

    /* A texture that is there is not made again */
    g_iui_port.begin_frame(port);
    g_iui_port.end_frame(port);
    CHECK(create_calls == 2);
    CHECK(upload_calls == 2 && copy_calls == 2 && present_calls == 2);

    /* Typed text: one code point a frame, what is not UTF-8 dropped */
    text_input(port, "a\xC3\xA9\xE4\xB8\x96\xF0\x9F\x98\x80",
               (uint32_t[]) {'a', 0xE9, 0x4E16, 0x1F600, 0}); /* whole */
    text_input(port, "a\xE4\xB8", (uint32_t[]) {'a', 0});     /* cut short */
    text_input(port, "\xFF\xC0\x80z", (uint32_t[]) {'z', 0}); /* overlong */
    text_input(port, "\xED\xA0\x80q", (uint32_t[]) {'q', 0}); /* surrogate */
    text_input(port, "\xF4\x90\x80\x80r", (uint32_t[]) {'r', 0}); /* > 10FFFF */

    g_iui_port.shutdown(port);
    if (failures)
        return 1;
    puts("sdl2 texture failure: OK");
    puts("sdl2 text input: OK");
    return 0;
}
