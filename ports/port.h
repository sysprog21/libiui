/*
 * ports/port.h - Backend Abstraction Layer for libiui
 *
 * This header defines the interface that platform backends must implement.
 *
 * Architecture:
 *   - Backends implement iui_port_t function pointers
 *   - Global g_iui_port symbol selected at compile-time
 *   - HiDPI scaling handled transparently by backends
 *   - No runtime dispatch overhead
 *
 * Color contract:
 *   Colors are 0xAARRGGBB with straight (non-premultiplied) alpha, and the
 *   framebuffer a port draws into may be translucent (a headless clear can use
 *   any color and screenshots export RGBA). Ports that do not go through
 *   port-sw.h must composite source-over with the destination alpha: see
 *   iui_blend_pixel() in port-sw.h for the formula and rounding.
 */

#ifndef IUI_PORT_H
#define IUI_PORT_H

#include <stdbool.h>
#include <stdint.h>

#include "iui.h"

/* What a framebuffer pixel is */
typedef enum {
    IUI_PIXEL_ARGB8888 = 0, /* straight-alpha 0xAARRGGBB, uint32_t */
    IUI_PIXEL_RGB565,       /* opaque uint16_t, host byte order */
} iui_pixel_format_t;

#ifdef __cplusplus
extern "C" {
#endif

/* Pixel format of the framebuffer the presenting ports (SDL2, WebAssembly) draw
 * into and upload. RGB565 halves its memory; the upload follows it.
 */
#ifndef IUI_PORT_SURFACE_FORMAT
#define IUI_PORT_SURFACE_FORMAT IUI_PIXEL_ARGB8888
#endif

/* Scroll units one wheel step is worth. Every port reports a wheel in these
 * units, whatever its native ones (SDL steps, browser pixels, lines or pages).
 */
#ifndef IUI_PORT_WHEEL_STEP
#define IUI_PORT_WHEEL_STEP 20.f
#endif

/* Shared constants for port implementations
 *
 * These eliminate duplication across sdl2.c, wasm.c, etc.
 */
#ifndef IUI_PORT_PI
#define IUI_PORT_PI 3.14159265358979323846
#endif

#ifndef IUI_PORT_MAX_PATH_POINTS
#define IUI_PORT_MAX_PATH_POINTS 256
#endif

/* Default frame timing constant (~60fps)
 *
 * Used by headless and WASM ports for consistent timing behavior
 */
#ifndef IUI_PORT_FRAME_DT
#define IUI_PORT_FRAME_DT 0.016f
#endif

/* Forward declaration for opaque port context */
typedef struct iui_port_ctx iui_port_ctx;

/* Input event structure - backends queue these for the application to process.
 * This decouples event polling from input application.
 */
typedef struct {
    float mouse_x, mouse_y;
    uint8_t mouse_pressed;    /* bitfield of iui_mouse_button_t */
    uint8_t mouse_released;   /* bitfield of iui_mouse_button_t */
    iui_key_code_t key;       /* Key code or IUI_KEY_NONE (0) */
    uint32_t text;            /* Unicode codepoint for text input or 0 */
    float scroll_x, scroll_y; /* Scroll delta, signed as IUI_INPUT_SCROLL */
    uint8_t modifiers;        /* iui_modifier_t flags for the queued key */
    /* Set by iui_port_queue_button(): */
    uint8_t released_first; /* released before mouse_pressed (earlier click) */
    uint8_t pressed_again;  /* pressed again after mouse_released: held */
    bool has_press_pos;     /* press_x/press_y hold the first press */
    float press_x, press_y;
    float again_x, again_y; /* position of the pressed_again press */
    /* Positions of the mouse_released and released_first releases */
    bool has_release_pos, has_first_release_pos;
    float release_x, release_y, first_release_x, first_release_y;

    /* Set by iui_port_queue_button_after(): the button edges wait until the key
     * queue has handed out press_after entries in all
     */
    bool press_waits;
    unsigned press_after;
} iui_port_input;

/* Queue a mouse button edge at (@x, @y) in event order. A release followed by a
 * new press of the same button in one batch belongs to an earlier click; it is
 * kept in released_first so iui_port_apply_input() reports the edges in their
 * real order. Press and release positions are kept even if the pointer moves on
 * before the frame. They are those of the left button, the only one the library
 * records positions for, so another button cannot overwrite them. The caller
 * updates mouse_x/mouse_y.
 */
static inline void iui_port_queue_button(iui_port_input *input,
                                         uint8_t buttons,
                                         bool down,
                                         float x,
                                         float y)
{
    if (!buttons)
        return;
    bool left = buttons & IUI_MOUSE_LEFT;
    if (!down) {
        input->mouse_released |= buttons;
        input->pressed_again &= ~buttons;
        if (left) {
            input->has_release_pos = true;
            input->release_x = x;
            input->release_y = y;
        }
        return;
    }

    /* A press after a click already queued in this batch (press, release,
     * press) leaves the button held once the batch is applied. It keeps its own
     * position, so the queued click keeps the position it was pressed at.
     */
    uint8_t again = buttons & input->mouse_pressed & input->mouse_released;
    if (again) {
        input->pressed_again |= again;
        if (again & IUI_MOUSE_LEFT) {
            input->again_x = x;
            input->again_y = y;
        }
        buttons &= ~again;
        if (!buttons)
            return;
    }
    uint8_t earlier = buttons & input->mouse_released & ~input->mouse_pressed;
    if (earlier & IUI_MOUSE_LEFT) {
        input->has_first_release_pos = input->has_release_pos;
        input->first_release_x = input->release_x;
        input->first_release_y = input->release_y;
        input->has_release_pos = false;
    }
    input->released_first |= earlier;
    input->mouse_released &= ~earlier;
    input->mouse_pressed |= buttons;
    if (buttons & IUI_MOUSE_LEFT) {
        input->has_press_pos = true;
        input->press_x = x;
        input->press_y = y;
    }
}

/* Keys and typed code points in arrival order. iui.h takes one key and one code
 * point per frame, so a port pushes every key and code point it receives here
 * and hands out one per frame with iui_port_take_frame_input(): fast typing and
 * multi-character IME commits are spread over frames instead of dropped, and a
 * key keeps its order against text. Only overflow drops input.
 */
#ifndef IUI_PORT_KEY_QUEUE_SIZE
#define IUI_PORT_KEY_QUEUE_SIZE 64
#endif

typedef struct {
    struct {
        iui_key_code_t key; /* IUI_KEY_NONE for a code point */
        uint32_t text;      /* code point, 0 for a key */
        uint8_t modifiers;  /* iui_modifier_t flags of the key */
    } entries[IUI_PORT_KEY_QUEUE_SIZE];
    unsigned head, count;
    unsigned pushed, taken; /* entries ever queued and handed out */
} iui_port_key_queue;

/* Append a key (@text 0) or a code point (@key IUI_KEY_NONE).
 *
 * Returns false, dropping it, if the queue is full or there is nothing to
 * queue.
 */
static inline bool iui_port_key_queue_push(iui_port_key_queue *q,
                                           iui_key_code_t key,
                                           uint8_t modifiers,
                                           uint32_t text)
{
    if ((key == IUI_KEY_NONE && text == 0) ||
        q->count >= IUI_PORT_KEY_QUEUE_SIZE)
        return false;
    unsigned tail = (q->head + q->count++) % IUI_PORT_KEY_QUEUE_SIZE;
    q->entries[tail].key = key;
    q->entries[tail].text = key == IUI_KEY_NONE ? text : 0;
    q->entries[tail].modifiers = modifiers;
    q->pushed++;
    return true;
}

/* Move the oldest queued entry into @input for this frame, unless @input
 * already holds a key or code point.
 */
static inline void iui_port_key_queue_pop(iui_port_key_queue *q,
                                          iui_port_input *input)
{
    if (q->count == 0 || input->key != IUI_KEY_NONE || input->text != 0)
        return;
    input->key = q->entries[q->head].key;
    input->text = q->entries[q->head].text;
    input->modifiers = q->entries[q->head].modifiers;
    q->head = (q->head + 1) % IUI_PORT_KEY_QUEUE_SIZE;
    q->count--;
    q->taken++;
}

/* Queue a mouse button edge as iui_port_queue_button() does, ordered after the
 * keys and code points already in @keys: a left press with input queued ahead
 * of it, and the edges queued with it, are held back from the frames until that
 * input has been handed out. A click therefore cannot move focus before the
 * text typed ahead of it lands in the field it was typed into.
 */
static inline void iui_port_queue_button_after(iui_port_input *input,
                                               const iui_port_key_queue *keys,
                                               uint8_t buttons,
                                               bool down,
                                               float x,
                                               float y)
{
    if (down && (buttons & IUI_MOUSE_LEFT) && !input->press_waits &&
        keys->count > 0) {
        input->press_waits = true;
        input->press_after = keys->pushed;
    }
    iui_port_queue_button(input, buttons, down, x, y);
}

/* Clear event data while preserving the last mouse position. */
static inline void iui_port_reset_input(iui_port_input *input)
{
    const iui_port_input reset = {
        .mouse_x = input->mouse_x,
        .mouse_y = input->mouse_y,
    };
    *input = reset;
}

/* Hand this frame its input: move the events queued since the last frame from
 * @queued, with the oldest key or code point from @keys, into @frame. @queued
 * keeps only the mouse position for the events of the next frame, and the
 * button edges while they wait for input queued ahead of them (handed out in an
 * earlier frame, so the press comes a frame after the last of it).
 */
static inline void iui_port_take_frame_input(iui_port_input *frame,
                                             iui_port_input *queued,
                                             iui_port_key_queue *keys)
{
    bool hold =
        queued->press_waits && (int) (queued->press_after - keys->taken) > 0;
    iui_port_key_queue_pop(keys, queued);
    *frame = *queued;
    iui_port_reset_input(queued);
    if (!hold) {
        frame->press_waits = false;
        return;
    }

    /* @queued keeps the edges, @frame everything else */
    *queued = *frame;
    queued->key = IUI_KEY_NONE;
    queued->text = 0;
    queued->modifiers = 0;
    queued->scroll_x = queued->scroll_y = 0.f;
    frame->mouse_pressed = frame->mouse_released = 0;
    frame->released_first = frame->pressed_again = 0;
    frame->has_press_pos = frame->has_release_pos = false;
    frame->has_first_release_pos = frame->press_waits = false;
}

/* Port lifecycle helper: request exit from application. Sets both running and
 * exit_requested flags consistently.
 */
static inline void iui_port_request_exit(bool *running, bool *exit_requested)
{
    *running = false;
    *exit_requested = true;
}

/* Backend interface - function pointers for platform abstraction.
 *
 * All coordinates are in logical (window) units. Backends handle HiDPI scaling
 * internally and transparently.
 */
typedef struct {
    /* Initialize the backend and create a window.
     * Returns opaque context or NULL on failure.
     */
    iui_port_ctx *(*init)(int width, int height, const char *title);

    /* Shutdown the backend and release all resources. */
    void (*shutdown)(iui_port_ctx *ctx);

    /* Perform platform-specific configuration after init. Called once after
     * init() to set up DPI scaling, color format, etc.
     */
    void (*configure)(iui_port_ctx *ctx);

    /* Poll and process platform events.
     * Returns false when the application should exit (window closed). Queues
     * input events internally for retrieval via get_input().
     */
    bool (*poll_events)(iui_port_ctx *ctx);

    /* Check if exit was requested (window close, quit event) */
    bool (*should_exit)(iui_port_ctx *ctx);

    /* Signal the backend to shut down (from application code) */
    void (*request_exit)(iui_port_ctx *ctx);

    /* Get queued input state since last poll_events().
     * - Mouse position: latest value
     * - Mouse buttons: bitfields of presses/releases this frame
     * - Key/text: the oldest queued key or code point, one per frame; the
     *   rest wait in arrival order (iui_port_key_queue)
     * - Scroll: accumulated deltas
     */
    void (*get_input)(iui_port_ctx *ctx, iui_port_input *input);

    /* Clear screen and prepare for a new frame */
    void (*begin_frame)(iui_port_ctx *ctx);

    /* Present the rendered frame to the display */
    void (*end_frame)(iui_port_ctx *ctx);

    /* Get renderer callbacks for iui_config_t initialization. These callbacks
     * handle HiDPI scaling internally.
     */
    iui_renderer_t (*get_renderer_callbacks)(iui_port_ctx *ctx);

    /* Get vector font callbacks for iui_config_t initialization.
     * Returns NULL if vector font is not supported.
     */
    const iui_vector_t *(*get_vector_callbacks)(iui_port_ctx *ctx);

    /* Get time elapsed since last frame in seconds */
    float (*get_delta_time)(iui_port_ctx *ctx);

    /* Get window dimensions in logical (pre-DPI-scaled) units */
    void (*get_window_size)(iui_port_ctx *ctx, int *width, int *height);

} iui_port_t;

/* Global backend instance - selected at compile-time.
 *
 * Each backend (sdl2.c, wasm.c, etc.) defines this symbol. Only one backend is
 * linked into each build.
 */
extern const iui_port_t g_iui_port;

/* One-event shorthands over iui_input() for the calls below */
static inline void iui_port_mouse_pos(iui_context *ui, float x, float y)
{
    iui_input(ui, &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y});
}

static inline void iui_port_mouse_buttons(iui_context *ui,
                                          uint8_t pressed,
                                          uint8_t released)
{
    iui_input(ui, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                  .pressed = pressed,
                                  .released = released});
}

/* Helper: Apply queued input to an iui_context. This is a convenience function
 * that can be called by applications after poll_events() to update the UI
 * context.
 */
static inline void iui_port_apply_input(iui_context *ui,
                                        const iui_port_input *input)
{
    if (!ui || !input)
        return;

    /* Edges in event order: an earlier click's release, the press at its own
     * position, then the release that followed it.
     */
    if (input->released_first) {
        if (input->has_first_release_pos)
            iui_port_mouse_pos(ui, input->first_release_x,
                               input->first_release_y);
        iui_port_mouse_buttons(ui, 0, input->released_first);
    }
    if (input->mouse_pressed) {
        /* A press filled in by hand, not queued, is at the pointer */
        iui_port_mouse_pos(
            ui, input->has_press_pos ? input->press_x : input->mouse_x,
            input->has_press_pos ? input->press_y : input->mouse_y);
    }
    iui_port_mouse_buttons(ui, input->mouse_pressed, 0);

    /* The release lands where it happened (at the pointer if filled in by
     * hand), then the pointer moves on
     */
    if (input->mouse_released)
        iui_port_mouse_pos(
            ui, input->has_release_pos ? input->release_x : input->mouse_x,
            input->has_release_pos ? input->release_y : input->mouse_y);
    iui_port_mouse_buttons(ui, 0, input->mouse_released);
    iui_port_mouse_pos(ui, input->mouse_x, input->mouse_y);
    /* A new press after that release keeps the button down */
    if (input->pressed_again) {
        iui_port_mouse_pos(ui, input->again_x, input->again_y);
        iui_port_mouse_buttons(ui, input->pressed_again, 0);
        iui_port_mouse_pos(ui, input->mouse_x, input->mouse_y);
    }

    iui_input(ui, &(iui_input_t) {.type = IUI_INPUT_MODIFIERS,
                                  .modifiers = input->modifiers});
    if (input->key == IUI_KEY_TAB) {
        if (input->modifiers & IUI_MOD_SHIFT)
            iui_focus_prev(ui);
        else
            iui_focus_next(ui);
    } else if (input->key != IUI_KEY_NONE) {
        if (input->key == IUI_KEY_ESCAPE)
            iui_clear_focus(ui);
        iui_input(ui,
                  &(iui_input_t) {.type = IUI_INPUT_KEY, .key = input->key});
    }

    if (input->text != 0)
        iui_input(ui, &(iui_input_t) {.type = IUI_INPUT_CHAR,
                                      .codepoint = (int) input->text});

    if (input->scroll_x != 0.0f || input->scroll_y != 0.0f)
        iui_input(ui, &(iui_input_t) {.type = IUI_INPUT_SCROLL,
                                      .x = input->scroll_x,
                                      .y = input->scroll_y});
}

#ifdef __cplusplus
}
#endif

#endif /* IUI_PORT_H */
