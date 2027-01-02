/*
 * Cortex-M4 reference port: the replay scene on the firmware
 *
 * Reads a script in the wire format of tests/replay-wire.h from the host file
 * "script.bin" through semihosting, feeds it through the port's input queue and
 * draws the replay scene (tests/replay-scene.c) into RGB565 bands with the
 * vector font, as the headless port does. Per frame it writes the RGBA bytes to
 * "frames.rgba", the action log line to "actions.log" and the instructions the
 * frame took to "insns.log", and it prints "key=value" lines for
 * scripts/check-parity.py. docs/mcu.md explains how it differs from main.c.
 *
 * The scene is 320x360 RGB565, 225 KiB: no frame buffer and, with vector text,
 * no command buffer fits (docs/mcu.md). Each band is drawn by running the frame
 * again, straight into a band-sized buffer. The context and the scene's state
 * are saved before the frame and put back before every pass but the first, so
 * each pass sees the input once and the passes end in one state.
 */

#include <stddef.h>
#include <string.h>

/* Before iui.h, so the capacities match the library's */
#include <iui_config.h>

#include "port-sw.h"
#include "replay-wire.h"
#include "semihost.h"
#include "startup.h"
#include "systick.h"

#define BAND_ROWS 20
#define CONTEXT_CAPACITY 8192u
#define STATE_CAPACITY 256u
#define HEAP_BYTES 2048u
#define SCRIPT_PATH "script.bin"
#define FRAMES_PATH "frames.rgba"
#define LOG_PATH "actions.log"
#define INSNS_PATH "insns.log"
/* -icount shift=0: one instruction per nanosecond, SysTick at 25 MHz */
#define INSN_PER_TICK 40u
/* The headless port's frame clear (ports/headless.c) */
#define BACKGROUND iui_make_color(40, 44, 52, 255)

static uint16_t band_pixels[REPLAY_WIDTH * BAND_ROWS];
static uint64_t context_memory[CONTEXT_CAPACITY / sizeof(uint64_t)];
static uint64_t context_saved[CONTEXT_CAPACITY / sizeof(uint64_t)];
static uint8_t state_saved[STATE_CAPACITY];
static char heap[HEAP_BYTES];

static iui_sw_surface_t surface;
static iui_vector_t vector;

/* vsnprintf of the scene formats floats with a few dtoa buffers from the heap.
 * The rest of the C library's system calls are the ones stdio links in and the
 * firmware never makes: they fail, as the nosys stubs do, without the linker
 * warning about each.
 */
void *_sbrk(ptrdiff_t incr);
void *_sbrk(ptrdiff_t incr)
{
    static size_t used;
    if (incr < 0 || (size_t) incr > sizeof(heap) - used)
        return (void *) -1;
    void *block = heap + used;
    used += (size_t) incr;
    return block;
}

int _close(int fd);
int _fstat(int fd, void *st);
int _getpid(void);
int _isatty(int fd);
int _kill(int pid, int sig);
long _lseek(int fd, long offset, int whence);
long _read(int fd, void *buf, size_t len);
long _write(int fd, const void *buf, size_t len);
int _close(int fd)
{
    return (void) fd, -1;
}
int _fstat(int fd, void *st)
{
    return (void) fd, (void) st, -1;
}
int _getpid(void)
{
    return 1;
}
int _isatty(int fd)
{
    return (void) fd, 0;
}
int _kill(int pid, int sig)
{
    return (void) pid, (void) sig, -1;
}
long _lseek(int fd, long offset, int whence)
{
    return (void) fd, (void) offset, (void) whence, -1;
}
long _read(int fd, void *buf, size_t len)
{
    return (void) fd, (void) buf, (void) len, -1;
}
long _write(int fd, const void *buf, size_t len)
{
    return (void) fd, (void) buf, (void) len, -1;
}

typedef struct {
    iui_port_input queued;
    iui_port_key_queue keys;
} input_t;

/* One event into the queue: what the headless adapter does with a packed event
 * (tests/replay-headless.c); the firmware has no other event source
 */
static bool send_event(input_t *in, const replay_event *ev)
{
    switch (ev->type) {
    case REPLAY_MOVE:
        in->queued.mouse_x = ev->x;
        in->queued.mouse_y = ev->y;
        return true;
    case REPLAY_PRESS:
    case REPLAY_RELEASE:
        iui_port_queue_button_after(&in->queued, &in->keys, ev->buttons,
                                    ev->type == REPLAY_PRESS,
                                    in->queued.mouse_x, in->queued.mouse_y);
        return true;
    case REPLAY_KEY:
        return iui_port_key_queue_push(&in->keys, (iui_key_code_t) ev->key,
                                       ev->modifiers, 0);
    case REPLAY_CHAR:
        return iui_port_key_queue_push(&in->keys, IUI_KEY_NONE, 0,
                                       ev->codepoint);
    case REPLAY_WHEEL:
        in->queued.scroll_x += ev->x * IUI_PORT_WHEEL_STEP;
        in->queued.scroll_y += ev->y * IUI_PORT_WHEEL_STEP;
        return true;
    case REPLAY_STEP:
        return true;
    case REPLAY_TEXT: /* packed as code points */
        break;
    }
    return false;
}

typedef struct {
    int frames, log, insns; /* semihosting handles of the output files */
    uint32_t bad;           /* writes that did not complete */
} sink_t;

static int open_out(const char *path)
{
    return semihost_open_write(path, strlen(path));
}

static void write_all(sink_t *sink, int handle, const void *data, size_t len)
{
    if (semihost_write(handle, data, len))
        sink->bad++;
}

/* The band just drawn as RGBA bytes, one row at a time; what the harness calls
 * a frame is these rows in order, as replay.c records them
 */
static void write_band(sink_t *sink, int rows)
{
    uint8_t rgba[REPLAY_WIDTH * 4];
    for (int y = 0; y < rows; y++) {
        const uint16_t *row = band_pixels + (size_t) y * REPLAY_WIDTH;
        for (int x = 0; x < REPLAY_WIDTH; x++) {
            uint32_t argb = iui_rgb565_decode(row[x]);
            rgba[x * 4 + 0] = (uint8_t) (argb >> 16);
            rgba[x * 4 + 1] = (uint8_t) (argb >> 8);
            rgba[x * 4 + 2] = (uint8_t) argb;
            rgba[x * 4 + 3] = (uint8_t) (argb >> 24);
        }
        write_all(sink, sink->frames, rgba, sizeof(rgba));
    }
}

typedef struct {
    iui_context *ctx;
    size_t context_bytes;
    size_t state_bytes;
    void *state;
    sink_t sink;
    unsigned frame;
    bool failed;
} scene_t;

/* One frame of @a ms milliseconds in every band.
 *
 * Returns the ticks it took, not counting the writes of the frame.
 */
static uint32_t draw_frame(scene_t *s, unsigned ms)
{
    char line[512];
    uint32_t t_save = systick_now();
    memcpy(context_saved, context_memory, s->context_bytes);
    memcpy(state_saved, s->state, s->state_bytes);
    uint32_t total = systick_elapsed(t_save, systick_now());

    for (int y0 = 0; y0 < REPLAY_HEIGHT; y0 += BAND_ROWS) {
        int rows =
            REPLAY_HEIGHT - y0 < BAND_ROWS ? REPLAY_HEIGHT - y0 : BAND_ROWS;
        uint32_t t0 = systick_now();
        if (y0) {
            memcpy(context_memory, context_saved, s->context_bytes);
            memcpy(s->state, state_saved, s->state_bytes);
        }
        if (!iui_sw_surface_set_band(&surface, y0, rows)) {
            s->failed = true;
            break;
        }
        iui_sw_surface_begin(&surface, BACKGROUND);
        iui_begin_frame(s->ctx, (float) ms / 1000.f);
        replay_scene_frame(s->ctx, s->frame, line, sizeof(line));
        iui_end_frame(s->ctx);
        if (iui_get_status(s->ctx) != IUI_OK) {
            semihost_put_number("status", (uint32_t) iui_get_status(s->ctx));
            semihost_put_number("status_detail",
                                (uint32_t) iui_get_status_detail(s->ctx));
            s->failed = true;
        }
        total += systick_elapsed(t0, systick_now());
        write_band(&s->sink, rows);
    }

    size_t len = strlen(line);
    line[len] = '\n';
    write_all(&s->sink, s->sink.log, line, len + 1);
    return total;
}

static void write_insns(sink_t *sink, uint32_t ticks)
{
    char line[12];
    size_t n = semihost_utoa(line, ticks * INSN_PER_TICK);
    line[n++] = '\n';
    write_all(sink, sink->insns, line, n);
}

int main(void)
{
    scene_t scene = {0};
    input_t input;
    memset(&input, 0, sizeof(input));

    surface = (iui_sw_surface_t) {.pixels = band_pixels,
                                  .width = REPLAY_WIDTH,
                                  .height = REPLAY_HEIGHT,
                                  .scale = 1.f,
                                  .format = IUI_PIXEL_RGB565};
    if (!iui_raster_setup_band_format(
            &surface.raster, band_pixels, REPLAY_WIDTH, REPLAY_HEIGHT,
            BAND_ROWS, REPLAY_WIDTH * sizeof(uint16_t), IUI_PIXEL_RGB565)) {
        semihost_puts("error: band setup\n");
        return 1;
    }
    iui_renderer_t render;
    iui_sw_surface_bind(&surface, &render, &vector);

    scene.context_bytes = iui_min_memory_size();
    semihost_put_number("context_bytes", (uint32_t) scene.context_bytes);
    scene.state = replay_scene_state(&scene.state_bytes);
    if (scene.context_bytes > sizeof(context_memory) ||
        scene.state_bytes > sizeof(state_saved)) {
        semihost_puts("error: context or scene state does not fit\n");
        return 1;
    }
    scene.ctx = iui_init(&(iui_config_t) {
        .buffer = context_memory,
        .buffer_size = scene.context_bytes,
        .renderer = render,
        .vector = &vector,
        .font_height = REPLAY_FONT_HEIGHT,
    });
    if (!scene.ctx) {
        semihost_puts("error: iui_init\n");
        return 1;
    }
    replay_scene_reset();

    int script = semihost_open_read(SCRIPT_PATH, strlen(SCRIPT_PATH));
    uint8_t rec[REPLAY_WIRE_SIZE];
    if (script < 0 || semihost_read(script, rec, sizeof(rec)) ||
        memcmp(rec, REPLAY_WIRE_MAGIC, 4)) {
        semihost_puts("error: no script in " SCRIPT_PATH "\n");
        return 1;
    }
    uint32_t events = replay_wire_get32(rec + 4);
    scene.sink = (sink_t) {.frames = open_out(FRAMES_PATH),
                           .log = open_out(LOG_PATH),
                           .insns = open_out(INSNS_PATH)};
    if (scene.sink.frames < 0 || scene.sink.log < 0 || scene.sink.insns < 0) {
        semihost_puts("error: cannot write the output files\n");
        return 1;
    }
    systick_start();

    uint32_t dropped = 0, max_ticks = 0;
    for (uint32_t i = 0; i < events; i++) {
        replay_event ev;
        if (semihost_read(script, rec, sizeof(rec))) {
            semihost_puts(
                "error: the script is shorter than its header says\n");
            scene.failed = true;
            break;
        }
        replay_wire_decode(rec, &ev);
        if (ev.type != REPLAY_STEP) {
            if (!send_event(&input, &ev))
                dropped++;
            continue;
        }
        iui_port_input frame_input;
        iui_port_take_frame_input(&frame_input, &input.queued, &input.keys);
        iui_port_apply_input(scene.ctx, &frame_input);
        uint32_t ticks = draw_frame(&scene, ev.step_ms);
        write_insns(&scene.sink, ticks);
        if (ticks > max_ticks)
            max_ticks = ticks;
        scene.frame++;
    }
    semihost_close(script);
    scene.sink.bad += (uint32_t) semihost_close(scene.sink.frames);
    scene.sink.bad += (uint32_t) semihost_close(scene.sink.log);
    scene.sink.bad += (uint32_t) semihost_close(scene.sink.insns);

    semihost_put_number("frames", scene.frame);
    semihost_put_number("passes", (REPLAY_HEIGHT + BAND_ROWS - 1) / BAND_ROWS);
    semihost_put_number("dropped", dropped);
    semihost_put_number("write_errors", scene.sink.bad);
    semihost_put_number("stack_peak", (uint32_t) startup_stack_peak_bytes());
    semihost_put_number("stack_free", (uint32_t) startup_stack_free_bytes());
    bool failed = scene.failed || dropped || scene.sink.bad;
    semihost_puts(failed ? "result=fail\n" : "result=ok\n");
    return failed;
}
