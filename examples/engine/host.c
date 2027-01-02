/*
 * A game-engine host for libiui: the core and nothing else
 *
 * What an engine supplies, in about 250 lines: its own frame loop, storage for
 * the context, a render target, an input queue and a time source. There is no
 * window library and no libiui port: the library sees four renderer callbacks
 * and iui_input() events. The program allocates nothing (examples/engine/
 * trap-alloc.c aborts on any call of the C allocator) and links only the C and
 * math libraries.
 *
 * The render target here is a stream of commands written to a file, the way an
 * engine queues draw calls for its own renderer; tests/host-compare.c draws the
 * stream with the shared rasterizer and compares it with a direct render. The
 * screen is in scene.h: one settings form in three presentations, swapped while
 * the user types, with every edit and action checked at the end.
 *
 * Usage: engine-host [--dump <file>]
 */

#define _POSIX_C_SOURCE 200112L

#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "iui.h"
#include "scene.h"

/* Storage for the context: as aligned as malloc's, sized by the caller */
static union {
    long double align_ld;
    long long align_ll;
    void *align_ptr;
    unsigned char bytes[32768];
} context_storage;

/* Time source: the engine's tick counter, 1/60 s a tick */
static unsigned long engine_ticks;

/* Input queue: what the engine received since the last frame */
#define QUEUE_SIZE 16
static iui_input_t queue[QUEUE_SIZE];
static unsigned queue_count;

static void queue_push(const iui_input_t *event)
{
    if (queue_count < QUEUE_SIZE)
        queue[queue_count++] = *event;
}

/* Render target: commands to a file descriptor (or nowhere) */
static int target = -1;
static bool target_failed;
static char pending[4096]; /* commands not yet written */
static size_t pending_size;

static void flush_target(void)
{
    size_t done = 0;
    while (target >= 0 && !target_failed && done < pending_size) {
        ssize_t n = write(target, pending + done, pending_size - done);
        if (n <= 0)
            target_failed = true; /* reported at the end of the run */
        else
            done += (size_t) n;
    }
    pending_size = 0;
}

static void put(const char *s, size_t n)
{
    if (target < 0)
        return;
    if (n > sizeof(pending) - pending_size)
        flush_target();
    if (n > sizeof(pending))
        target_failed = true; /* no command is this long */
    else {
        memcpy(pending + pending_size, s, n);
        pending_size += n;
    }
}

static size_t put_hex(char *out, uint32_t v)
{
    static const char digits[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++)
        out[i] = digits[(v >> (28 - 4 * i)) & 0xf];
    return 8;
}

static size_t put_float(char *out, float f)
{
    uint32_t bits;
    memcpy(&bits, &f, sizeof(bits));
    return put_hex(out, bits);
}

static void draw_box(iui_rect_t r, float radius, uint32_t color, void *user)
{
    (void) user;
    char line[64];
    size_t n = 0;
    line[n++] = 'B';
    const float v[4] = {r.x, r.y, r.width, r.height};
    for (int i = 0; i < 4; i++) {
        line[n++] = ' ';
        n += put_float(line + n, v[i]);
    }
    line[n++] = ' ';
    n += put_float(line + n, radius);
    line[n++] = ' ';
    n += put_hex(line + n, color);
    line[n++] = '\n';
    put(line, n);
}

static void draw_text(float x,
                      float y,
                      const char *text,
                      uint32_t color,
                      void *user)
{
    (void) user;
    if (strlen(text) > STREAM_TEXT_MAX) {
        target_failed = true; /* the stream cannot carry it */
        return;
    }
    char line[64];
    size_t n = 0;
    line[n++] = 'T';
    line[n++] = ' ';
    n += put_float(line + n, x);
    line[n++] = ' ';
    n += put_float(line + n, y);
    line[n++] = ' ';
    n += put_hex(line + n, color);
    line[n++] = ' ';
    n += put_hex(line + n, (uint32_t) strlen(text));
    line[n++] = ' ';
    put(line, n);
    put(text, strlen(text));
    put("\n", 1);
}

static void set_clip(uint16_t x0,
                     uint16_t y0,
                     uint16_t x1,
                     uint16_t y1,
                     void *user)
{
    (void) user;
    char line[64];
    size_t n = 0;
    line[n++] = 'C';
    const uint32_t v[4] = {x0, y0, x1, y1};
    for (int i = 0; i < 4; i++) {
        line[n++] = ' ';
        n += put_hex(line + n, v[i]);
    }
    line[n++] = '\n';
    put(line, n);
}

/* Width of a text, in the font the target draws with */
static float text_width(const char *text, void *user)
{
    (void) user;
    return SCENE_GLYPH_ADVANCE * (float) strlen(text);
}

static int fail(const char *what)
{
    static const char prefix[] = "engine-host: ";
    /* Nothing to do if the message itself cannot be written */
    if (write(2, prefix, sizeof(prefix) - 1) > 0 &&
        write(2, what, strlen(what)) > 0)
        (void) !write(2, "\n", 1);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--dump") == 0) {
        target = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (target < 0)
            return fail("cannot open the dump file");
        if (target <= 2)
            return fail("the dump file took a standard descriptor");
    } else if (argc != 1) {
        return fail("usage: engine-host [--dump <file>]");
    }
    if (iui_min_memory_size() > sizeof(context_storage))
        return fail("the context does not fit its storage");

    iui_context *ctx = iui_init(&(iui_config_t) {
        .buffer = &context_storage,
        .buffer_size = sizeof(context_storage),
        .font_height = SCENE_FONT_HEIGHT,
        .renderer = {.draw_box = draw_box,
                     .draw_text = draw_text,
                     .set_clip_rect = set_clip,
                     .text_width = text_width},
    });
    if (!ctx)
        return fail("iui_init failed");

    static scene_t scene;
    unsigned long last_tick = 0;
    for (unsigned frame = 0; frame < SCENE_FRAMES; frame++) {
        scene.frame = frame;
        engine_ticks++; /* the engine's clock moves on */

        /* Input: the events of this frame go through the queue */
        iui_input_t events[3];
        unsigned n = scene_input(&scene, events);
        for (unsigned i = 0; i < n; i++)
            queue_push(&events[i]);
        for (unsigned i = 0; i < queue_count; i++)
            iui_input(ctx, &queue[i]);
        queue_count = 0;

        /* One frame; the target is cleared by the frame marker */
        char mark[16] = "F ";
        size_t len = 2 + put_hex(mark + 2, frame);
        mark[len++] = '\n';
        put(mark, len);
        iui_begin_frame(ctx, (float) (engine_ticks - last_tick) * SCENE_DT);
        last_tick = engine_ticks;
        scene_draw(ctx, &scene);
        iui_end_frame(ctx);
        if (iui_get_status(ctx) != IUI_OK)
            return fail("a frame reported an error");
    }

    const char *problem = scene_verify(&scene);
    if (problem)
        return fail(problem);
    flush_target();
    if (target >= 0 && (target_failed || close(target) != 0))
        return fail("writing the dump file failed");
    static const char done[] = "engine-host: ok\n";
    return write(1, done, sizeof(done) - 1) < 0;
}
