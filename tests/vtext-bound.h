/*
 * The recorded extent of a vector text contains every glyph point
 *
 * Shared by tests/test-cmdbuf.c (the build's font scale) and
 * tests/vtext-scale.c (a font scale other than the default).
 */

#ifndef VTEXT_BOUND_H
#define VTEXT_BOUND_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include <iui_config.h>
#include "../src/internal.h"
#include "port-cmd.h"

/* The rows every glyph point of one emission reaches, a stroke's half width
 * past them
 */
typedef struct {
    float top, bottom, pen;
} vtext_reach_t;

static inline void vtext_reach_point(float y, vtext_reach_t *r)
{
    if (y - r->pen * .5f < r->top)
        r->top = y - r->pen * .5f;
    if (y + r->pen * .5f > r->bottom)
        r->bottom = y + r->pen * .5f;
}

static inline void vtext_move(float x, float y, void *user)
{
    (void) x;
    vtext_reach_point(y, (vtext_reach_t *) user);
}

static inline void
vtext_curve(float a, float b, float c, float d, float e, float f, void *user)
{
    (void) a, (void) c, (void) e;
    vtext_reach_point(b, (vtext_reach_t *) user);
    vtext_reach_point(d, (vtext_reach_t *) user);
    vtext_reach_point(f, (vtext_reach_t *) user);
}

static inline void vtext_stroke(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
}

/* Record every printable character at several sizes and check that the rows the
 * recorder keeps for it hold the rows its strokes reach.
 *
 * Returns false at the first glyph that pokes out.
 */
static inline bool vtext_bound_holds(void)
{
    static const float sizes[] = {7.f, 13.5f, 16.f, 24.f, 40.f};
    static const iui_vector_t vec = {.path_move = vtext_move,
                                     .path_line = vtext_move,
                                     .path_curve = vtext_curve,
                                     .path_stroke = vtext_stroke};
    static iui_cmd_t cmds[2];
    static iui_cmd_clip_t clips[1];
    static char text[8];
    static uint16_t rows[2][2];
    const float y = 100.f;

    for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
        for (char ch = 32; ch <= 126; ch++) {
            char str[2] = {ch, 0};
            iui_cmdbuf_t buf;
            iui_renderer_t none = {0};
            iui_cmdbuf_init(&buf, cmds, 2, clips, 1, text, sizeof(text));
            iui_cmdbuf_wrap(&buf, &none, &vec);
            iui_cmdbuf_set_extents(&buf, rows, 1.f);
            iui_cmdbuf_rec_text_vec(10.f, y, str, sizes[s],
                                    iui_vector_font_ascent(), 0xFF000000u,
                                    &buf);
            if (buf.cmd_count != 1)
                return false;

            vtext_reach_t reach = {.top = INFINITY,
                                   .bottom = -INFINITY,
                                   .pen = iui_text_pen_width_vec(sizes[s])};
            if (!iui_vector_text_emit(&vec, &reach, 10.f, y, str, sizes[s],
                                      iui_vector_font_ascent(), 0xFF000000u))
                return false;
            if (reach.top > reach.bottom) /* a blank glyph */
                continue;
            if (reach.top < (float) rows[0][0] ||
                reach.bottom > (float) rows[0][1])
                return false;
        }
    }
    return true;
}

#endif /* VTEXT_BOUND_H */
