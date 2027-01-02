/*
 * Renderer callbacks shared by the fuzz harnesses: they draw nothing, but read
 * what they are given, so a bad pointer or an unterminated string is seen by
 * the sanitizers.
 */

#ifndef FUZZ_MOCK_H
#define FUZZ_MOCK_H

#include <string.h>

#include "iui.h"

static inline void mock_draw_box(iui_rect_t rect,
                                 float r,
                                 uint32_t color,
                                 void *user)
{
    (void) rect, (void) r, (void) color, (void) user;
}

/* Read by the renderer so that the optimizer cannot drop the strlen */
static volatile size_t text_sink;

static inline void mock_draw_text(float x,
                                  float y,
                                  const char *text,
                                  uint32_t color,
                                  void *user)
{
    (void) x, (void) y, (void) color, (void) user;
    /* The text is a C string the renderer may read to its end */
    if (text)
        text_sink += strlen(text);
}

static inline void mock_set_clip(uint16_t a,
                                 uint16_t b,
                                 uint16_t c,
                                 uint16_t d,
                                 void *user)
{
    (void) a, (void) b, (void) c, (void) d, (void) user;
}

static inline float mock_text_width(const char *text, void *user)
{
    (void) user;
    return text ? 8.f * (float) strlen(text) : 0.f;
}

#endif /* FUZZ_MOCK_H */
