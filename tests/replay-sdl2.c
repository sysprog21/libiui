/*
 * Replay adapter for the SDL2 port
 *
 * Every event enters as an SDL event pushed to the queue that sdl2.c polls, so
 * its own translation (buttons, key codes, text input, the wheel) is what runs.
 * The port is included to read its framebuffer before it is uploaded. The dummy
 * video driver is used unless SDL_VIDEODRIVER says otherwise, so no display is
 * needed.
 *
 * Only built with REPLAY_SDL2 (scripts/check-parity.py), which also links SDL:
 * the other builds that compile every test source have no SDL headers.
 */

#ifdef REPLAY_SDL2

#include "../ports/sdl2.c"
#include "replay.h"

/* The same adapter with an RGB565 surface (scripts/check-parity.py builds it
 * with IUI_PORT_SURFACE_FORMAT set to IUI_PIXEL_RGB565)
 */
#ifdef REPLAY_SDL2_RGB565
_Static_assert(IUI_PORT_SURFACE_FORMAT == IUI_PIXEL_RGB565,
               "REPLAY_SDL2_RGB565 needs IUI_PORT_SURFACE_FORMAT as RGB565");
#define ADAPTER_NAME "sdl2-rgb565"
#else
_Static_assert(IUI_PORT_SURFACE_FORMAT == IUI_PIXEL_ARGB8888,
               "the ARGB8888 adapter needs the default surface format");
#define ADAPTER_NAME "sdl2"
#endif

static struct {
    int x, y; /* the pointer, for the button events */
} P;

static iui_port_ctx *open_port(const char **reason)
{
    memset(&P, 0, sizeof(P));
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 0);
    SDL_setenv("SDL_RENDER_DRIVER", "software", 0);
    iui_port_ctx *port = g_iui_port.init(REPLAY_WIDTH, REPLAY_HEIGHT, "replay");
    if (!port) {
        *reason = "SDL could not open a window";
        return NULL;
    }
    g_iui_port.configure(port);
    /* A window larger than its logical size would scale every coordinate */
    if (!port->surface.pixels || port->surface.width != REPLAY_WIDTH ||
        port->surface.height != REPLAY_HEIGHT) {
        g_iui_port.shutdown(port);
        *reason = "the SDL window is not a 1:1 framebuffer";
        return NULL;
    }
    return port;
}

static void close_port(iui_port_ctx *port)
{
    g_iui_port.shutdown(port);
}

static Uint8 sdl_button(uint8_t bit)
{
    return bit == IUI_MOUSE_RIGHT    ? SDL_BUTTON_RIGHT
           : bit == IUI_MOUSE_MIDDLE ? SDL_BUTTON_MIDDLE
                                     : SDL_BUTTON_LEFT;
}

static SDL_Keycode sdl_key(int key)
{
    switch (key) {
    case IUI_KEY_BACKSPACE:
        return SDLK_BACKSPACE;
    case IUI_KEY_TAB:
        return SDLK_TAB;
    case IUI_KEY_ENTER:
        return SDLK_RETURN;
    case IUI_KEY_ESCAPE:
        return SDLK_ESCAPE;
    case IUI_KEY_DELETE:
        return SDLK_DELETE;
    case IUI_KEY_LEFT:
        return SDLK_LEFT;
    case IUI_KEY_RIGHT:
        return SDLK_RIGHT;
    case IUI_KEY_UP:
        return SDLK_UP;
    case IUI_KEY_DOWN:
        return SDLK_DOWN;
    case IUI_KEY_HOME:
        return SDLK_HOME;
    default:
        return SDLK_END;
    }
}

/* One SDL_TEXTINPUT event per run of whole code points that fits its buffer */
static bool push_text(iui_port_ctx *port, const char *s, size_t len)
{
    while (len) {
        SDL_Event e = {.type = SDL_TEXTINPUT};
        /* The SDL3 compatibility layer looks the window of a text event up */
        e.text.windowID = SDL_GetWindowID(port->window);
        size_t n = 0;
        while (n < len) {
            uint32_t cp;
            size_t cl = replay_utf8_decode(s + n, &cp);
            if (!cl || n + cl >= sizeof(e.text.text))
                break;
            n += cl;
        }
        if (!n)
            return false;
        memcpy(e.text.text, s, n);
        if (getenv("IUI_REPLAY_BACKTRACE"))
            fprintf(stderr, "replay: pushing SDL text event, %zu bytes\n", n);
        if (SDL_PushEvent(&e) <= 0)
            return false;
        s += n;
        len -= n;
    }
    return true;
}

static bool send(iui_port_ctx *port, const replay_event *ev)
{
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    switch (ev->type) {
    case REPLAY_MOVE:
        P.x = (int) ev->x;
        P.y = (int) ev->y;
        e.type = SDL_MOUSEMOTION;
        e.motion.x = P.x;
        e.motion.y = P.y;
        break;
    case REPLAY_PRESS:
    case REPLAY_RELEASE:
        e.type =
            ev->type == REPLAY_PRESS ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
        e.button.button = sdl_button(ev->buttons);
        e.button.x = P.x;
        e.button.y = P.y;
        break;
    case REPLAY_KEY:
        e.type = SDL_KEYDOWN;
        e.key.state = SDL_PRESSED;
        e.key.keysym.sym = sdl_key(ev->key);
        e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
        if (ev->modifiers & IUI_MOD_CTRL)
            e.key.keysym.mod |= KMOD_LCTRL;
        if (ev->modifiers & IUI_MOD_SHIFT)
            e.key.keysym.mod |= KMOD_LSHIFT;
        if (ev->modifiers & IUI_MOD_ALT)
            e.key.keysym.mod |= KMOD_LALT;
        break;
    case REPLAY_CHAR: {
        char utf8[5] = {0};
        replay_utf8_encode(ev->codepoint, utf8);
        return push_text(port, utf8, strlen(utf8));
    }
    case REPLAY_TEXT:
        return push_text(port, ev->text, strlen(ev->text));
    case REPLAY_WHEEL:
        /* SDL's y is the library's sign (negative is wheel down); x is opposite
         */
        e.type = SDL_MOUSEWHEEL;
        e.wheel.x = -(Sint32) ev->x;
        e.wheel.y = (Sint32) ev->y;
#if SDL_VERSION_ATLEAST(2, 0, 18)
        e.wheel.preciseX = -ev->x;
        e.wheel.preciseY = ev->y;
#endif
        break;
    case REPLAY_STEP:
        return true;
    case REPLAY_MOVE_TO: /* the harness resolves it first */
        return false;
    }
    if (getenv("IUI_REPLAY_BACKTRACE"))
        fprintf(stderr, "replay: pushing SDL event type 0x%x\n", e.type);
    return SDL_PushEvent(&e) > 0;
}

static void deliver(iui_port_ctx *port)
{
    (void) port; /* poll_events() reads the SDL queue */
}

static uint32_t pixel(iui_port_ctx *port, int x, int y)
{
    return iui_raster_get(&port->surface.raster, x, y);
}

static const replay_adapter sdl2 = {ADAPTER_NAME, open_port, close_port,
                                    send,         deliver,   pixel};

const replay_adapter *replay_adapter_sdl2(void)
{
    return &sdl2;
}

#endif /* REPLAY_SDL2 */
