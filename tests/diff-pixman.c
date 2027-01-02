/*
 * Differential test of the span blending against pixman
 *
 * The rasterizer blends straight-alpha ARGB8888 (ports/port-sw.h); pixman works
 * on premultiplied pixels. Each case fills a span with destination pixels,
 * blends one color over it through the span functions of the rasterizer
 * (fill_alpha, and blend_coverage with a coverage ramp), and does the same with
 * pixman (PIXMAN_OP_OVER, a solid source, an a8 mask for the coverage). The
 * rasterizer's result is converted to premultiplied form and compared channel
 * by channel; the largest difference is printed.
 *
 * A straight pixel with a small alpha cannot hold all the premultiplied values
 * around it, so the two never agree to the bit: the test fails only above
 * MAX_ALLOWED levels.
 *
 * Usage: diff-pixman Exit status: 0 within the bound, 1 above it, 2 setup.
 */

#include <pixman.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "iui.h"
#include "port-sw.h"

#define MAX_ALLOWED 3
#define SPAN 256

static uint32_t rng_state = 0x12345678u;

static uint32_t rng(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

/* Straight 0xAARRGGBB to premultiplied, rounding to nearest */
static uint32_t premultiply(uint32_t c)
{
    uint32_t a = c >> 24;
    uint32_t r = ((c >> 16 & 0xFFu) * a + 127) / 255;
    uint32_t g = ((c >> 8 & 0xFFu) * a + 127) / 255;
    uint32_t b = ((c & 0xFFu) * a + 127) / 255;
    return a << 24 | r << 16 | g << 8 | b;
}

static int max_diff;
static long compared;

static void compare(const uint32_t *ours, const uint32_t *theirs, int n)
{
    for (int i = 0; i < n; i++) {
        uint32_t a = premultiply(ours[i]), b = theirs[i];
        for (int shift = 0; shift < 32; shift += 8) {
            int d = (int) (a >> shift & 0xFFu) - (int) (b >> shift & 0xFFu);
            if (d < 0)
                d = -d;
            if (d > max_diff)
                max_diff = d;
        }
        compared++;
    }
}

/* One pixman OVER of @color (straight) over @dst (straight, SPAN pixels) with
 * the optional coverage @cov; the result is premultiplied in @out
 */
static int pixman_over(const uint32_t *dst,
                       uint32_t color,
                       const uint8_t *cov,
                       uint32_t *out)
{
    uint32_t pre_dst[SPAN];
    for (int i = 0; i < SPAN; i++)
        pre_dst[i] = premultiply(dst[i]);
    uint32_t pre = premultiply(color);
    pixman_color_t pc = {(uint16_t) ((pre >> 16 & 0xFFu) * 257),
                         (uint16_t) ((pre >> 8 & 0xFFu) * 257),
                         (uint16_t) ((pre & 0xFFu) * 257),
                         (uint16_t) ((pre >> 24) * 257)};
    pixman_image_t *d = pixman_image_create_bits(
        PIXMAN_a8r8g8b8, SPAN, 1, pre_dst, SPAN * (int) sizeof(uint32_t));
    pixman_image_t *s = pixman_image_create_solid_fill(&pc);
    pixman_image_t *m = NULL;
    uint32_t mask[SPAN / 4]; /* a8 rows are 4-byte aligned */
    if (cov)
        memcpy(mask, cov, SPAN);
    if (cov)
        m = pixman_image_create_bits(PIXMAN_a8, SPAN, 1, mask, SPAN);
    if (!d || !s || (cov && !m))
        return -1;
    pixman_image_composite32(PIXMAN_OP_OVER, s, m, d, 0, 0, 0, 0, 0, 0, SPAN,
                             1);
    for (int i = 0; i < SPAN; i++)
        out[i] = pre_dst[i];
    pixman_image_unref(d);
    pixman_image_unref(s);
    if (m)
        pixman_image_unref(m);
    return 0;
}

static int run_case(const uint32_t *dst, uint32_t color, const uint8_t *cov)
{
    const iui_span_ops_t *ops = iui_span_ops_scalar(IUI_PIXEL_ARGB8888);
    uint32_t ours[SPAN], theirs[SPAN];
    for (int i = 0; i < SPAN; i++)
        ours[i] = dst[i];
    if (cov)
        ops->blend_coverage(ours, SPAN, color, cov);
    else
        ops->fill_alpha(ours, SPAN, color, (uint8_t) (color >> 24));
    if (pixman_over(dst, color, cov, theirs))
        return -1;
    compare(ours, theirs, SPAN);
    return 0;
}

int main(void)
{
    uint32_t dst[SPAN];
    uint8_t cov[SPAN];
    for (int i = 0; i < SPAN; i++)
        cov[i] = (uint8_t) i;

    /* Every source alpha over an opaque, a translucent and a clear span, and
     * then random colors
     */
    for (int pass = 0; pass < 3; pass++) {
        for (int a = 0; a < 256; a++) {
            for (int i = 0; i < SPAN; i++) {
                uint32_t v = rng();
                dst[i] = pass == 0   ? (v | 0xFF000000u)
                         : pass == 1 ? (v | (rng() << 24))
                                     : 0;
            }
            uint32_t color = (uint32_t) a << 24 | (rng() & 0xFFFFFFu);
            if (run_case(dst, color, NULL) || run_case(dst, color, cov)) {
                fprintf(stderr, "diff-pixman: pixman setup failed\n");
                return 2;
            }
        }
    }

    printf(
        "diff-pixman: %ld pixels compared, max channel difference %d "
        "(allowed %d)\n",
        compared, max_diff, MAX_ALLOWED);
    return max_diff > MAX_ALLOWED ? 1 : 0;
}
