/*
 * Compare what the engine host drew with a direct render
 *
 * examples/engine/host.c writes the draw calls of every frame of its script to
 * a file. This program draws each frame of that stream with the shared software
 * rasterizer (ports/port-sw.h, the one the headless port uses) and renders the
 * same script directly through the same rasterizer, in a second context. The
 * two framebuffers must be identical after every frame: the host's callbacks
 * saw exactly the calls a port would.
 *
 * Both sides give the library the same capabilities as the host: a box, text
 * and clip renderer, no vector primitives.
 *
 * Usage: host-compare <stream-file> Exit status: 0 identical, 1 a frame
 * differs, 2 setup error, 3 bad stream.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "iui.h"
#include "iui_config.h"
#include "port-font.h"
#include "port-sw.h"
#include "scene.h"

#define BG_COLOR 0xFF000000u

static bool read_hex(FILE *in, uint32_t *v)
{
    unsigned x;
    if (fscanf(in, " %8x", &x) != 1)
        return false;
    *v = x;
    return true;
}

static bool read_float(FILE *in, float *f)
{
    uint32_t bits;
    if (!read_hex(in, &bits))
        return false;
    memcpy(f, &bits, sizeof(*f));
    return true;
}

/* Apply the commands of one frame to @surface, up to the next frame marker
 * ('F', left in @kind_next) or the end of the stream (EOF).
 *
 * Returns false on a malformed stream.
 */
static bool replay_frame(FILE *in, iui_sw_surface_t *surface, int *kind_next)
{
    int c;
    while ((c = fgetc(in)) != EOF) {
        if (c == '\n' || c == ' ')
            continue;
        if (c == 'F') {
            *kind_next = 'F';
            return true;
        }
        if (c == 'B') {
            float v[5];
            uint32_t color;
            for (int i = 0; i < 5; i++)
                if (!read_float(in, &v[i]))
                    return false;
            if (!read_hex(in, &color))
                return false;
            iui_sw_draw_box((iui_rect_t) {v[0], v[1], v[2], v[3]}, v[4], color,
                            surface);
        } else if (c == 'C') {
            uint32_t v[4];
            for (int i = 0; i < 4; i++)
                if (!read_hex(in, &v[i]))
                    return false;
            iui_sw_set_clip_rect((uint16_t) v[0], (uint16_t) v[1],
                                 (uint16_t) v[2], (uint16_t) v[3], surface);
        } else if (c == 'T') {
            float x, y;
            uint32_t color, len;
            if (!read_float(in, &x) || !read_float(in, &y) ||
                !read_hex(in, &color) || !read_hex(in, &len) ||
                len > STREAM_TEXT_MAX || fgetc(in) != ' ')
                return false;
            char text[STREAM_TEXT_MAX + 1];
            if (fread(text, 1, len, in) != len)
                return false;
            text[len] = '\0';
            iui_font5x7_draw_text(x, y, text, color, surface);
        } else {
            return false;
        }
    }
    *kind_next = EOF;
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <stream-file>\n", argv[0]);
        return 2;
    }
    FILE *in = fopen(argv[1], "rb");
    if (!in) {
        fprintf(stderr, "host-compare: cannot read %s\n", argv[1]);
        return 2;
    }

    iui_sw_surface_t host_fb = {0}, ref_fb = {0};
    if (!iui_sw_surface_resize_format(&host_fb, (int) SCENE_W, (int) SCENE_H,
                                      1.f, IUI_PIXEL_ARGB8888) ||
        !iui_sw_surface_resize_format(&ref_fb, (int) SCENE_W, (int) SCENE_H,
                                      1.f, IUI_PIXEL_ARGB8888))
        return 2;

    /* The reference: the host's renderer capabilities on the shared rasterizer
     */
    iui_renderer_t render = {
        .draw_box = iui_sw_draw_box,
        .draw_text = iui_font5x7_draw_text,
        .set_clip_rect = iui_sw_set_clip_rect,
        .text_width = iui_font5x7_text_width,
        .user = &ref_fb,
    };
    void *memory = calloc(1, iui_min_memory_size());
    iui_context *ctx = iui_init(&(iui_config_t) {
        .buffer = memory,
        .buffer_size = iui_min_memory_size(),
        .font_height = SCENE_FONT_HEIGHT,
        .renderer = render,
    });
    if (!memory || !ctx)
        return 2;

    static scene_t scene;
    int next = 0;
    bool ok = replay_frame(in, &host_fb, &next) && next == 'F';
    unsigned frames = 0, compared = 0;
    for (; ok && next == 'F'; frames++) {
        uint32_t marker;
        if (!read_hex(in, &marker) || marker != frames) {
            fprintf(stderr, "host-compare: bad frame marker %u\n", frames);
            return 3;
        }
        iui_sw_surface_begin(&host_fb, BG_COLOR);
        ok = replay_frame(in, &host_fb, &next);

        scene.frame = frames;
        iui_input_t events[3];
        unsigned n = scene_input(&scene, events);
        for (unsigned i = 0; i < n; i++)
            iui_input(ctx, &events[i]);
        iui_sw_surface_begin(&ref_fb, BG_COLOR);
        iui_begin_frame(ctx, SCENE_DT);
        scene_draw(ctx, &scene);
        iui_end_frame(ctx);

        size_t row = (size_t) SCENE_W * 4;
        for (int y = 0; y < (int) SCENE_H; y++) {
            const uint8_t *a = (const uint8_t *) host_fb.pixels +
                               (size_t) y * iui_sw_surface_pitch(&host_fb);
            const uint8_t *b = (const uint8_t *) ref_fb.pixels +
                               (size_t) y * iui_sw_surface_pitch(&ref_fb);
            if (memcmp(a, b, row) != 0) {
                fprintf(stderr,
                        "host-compare: frame %u differs from the direct "
                        "render at row %d\n",
                        frames, y);
                return 1;
            }
        }
        compared++;
    }
    if (!ok || compared != SCENE_FRAMES) {
        fprintf(stderr, "host-compare: stream ended after %u of %u frames\n",
                compared, (unsigned) SCENE_FRAMES);
        return 3;
    }
    const char *problem = scene_verify(&scene);
    if (problem) {
        fprintf(stderr, "host-compare: the reference run: %s\n", problem);
        return 1;
    }
    printf("host-compare: %u frames identical\n", compared);
    iui_sw_surface_free(&host_fb);
    iui_sw_surface_free(&ref_fb);
    free(memory);
    fclose(in);
    return 0;
}
