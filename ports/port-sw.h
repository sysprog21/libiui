/*
 * Software Rendering Utilities for Framebuffer-Based Ports
 *
 * Consolidated header providing:
 *   - Color manipulation and alpha blending (ARGB32)
 *   - Pixel-level drawing operations (rasterizer)
 *   - Vector path tessellation (Bezier curves)
 *   - A framebuffer surface with ready-made renderer and vector callbacks
 *
 * Architecture:
 *   Every port draws through this header into a plain ARGB32 framebuffer, so
 *   the same scene yields the same pixels on all of them. A port only creates
 *   events and presents the buffer: headless.c keeps it for tests and
 *   screenshots, sdl2.c uploads it with SDL_UpdateTexture, wasm.c with
 *   putImageData.
 *
 *   Components:
 *   1. Color functions (iui_color_*, iui_make_color, iui_blend_*)
 *      - Aliased by headless.h for test API consistency
 *
 *   2. Rasterizer (iui_raster_*)
 *      - Software rasterizer with clipping and anti-aliasing
 *
 *   3. Path state and Bezier tessellation (iui_path_*)
 *      - Shared by all ports for vector font rendering
 *      - The _scaled variants store physical pixels for HiDPI
 *
 *   4. Surface (iui_sw_surface_t, iui_sw_*)
 *      - Framebuffer in physical pixels plus the callbacks that scale logical
 *        coordinates by the HiDPI factor (used by sdl2.c and wasm.c)
 *
 * Anti-aliasing rule:
 *   Strokes (lines, path segments, circle outlines, arcs) and the edges of
 *   filled discs and rounded boxes are coverage from a signed distance field.
 *   For a pixel center at signed distance d from the shape boundary (negative
 *   inside, in pixels):
 *
 *       coverage = clamp(0.5 - d, 0, 1)
 *
 *   That is a linear ramp one pixel wide, centered on the boundary; the pixel
 *   is blended with color alpha * coverage. A line or path segment is a
 *   capsule: the distance is taken to the segment, so the ends are round and
 *   all angles get the same edge. A stroke is at least one pixel wide, so it
 *   never vanishes.
 *
 *   A filled disc takes the distance to its center less its radius. A rounded
 *   box has whole-pixel edges, so only its corners have an edge: the distance
 *   to the circle of the corner.
 *
 * Pixel formats:
 *   A raster context writes either ARGB32 (the default) or opaque RGB565, as
 *   uint16_t in host byte order (little-endian on every target). Colors stay
 * 0xAARRGGBB everywhere in the API. An RGB565 destination is opaque: a write
 * encodes 8 bits per channel to 5/6/5 with round to nearest, a blend decodes
 * the destination (bit replication), blends in 8 bits like iui_blend_pixel() on
 * an opaque destination, and encodes the result; the alpha of an opaque write
 * is dropped. Dithering is not done. The ARGB32 path does not depend on any of
 * this.
 *
 * Requirements:
 *   - Framebuffer in straight-alpha ARGB32 format, or RGB565 when the context
 *     says so (for rasterizer functions); ARGB32 may be translucent, see
 *     iui_blend_pixel()
 */

#ifndef IUI_PORT_SW_H
#define IUI_PORT_SW_H

#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Curve flattening: a cubic Bezier is cut into equal steps of the parameter, as
 * many as keep the polyline within IUI_FLATTEN_TOLERANCE pixels of the curve,
 * and never more than IUI_FLATTEN_MAX_SEGMENTS (or the room the path buffer has
 * left). See iui_path_curve_segments().
 */
#ifndef IUI_FLATTEN_TOLERANCE
#define IUI_FLATTEN_TOLERANCE 0.25f
#endif
#ifndef IUI_FLATTEN_MAX_SEGMENTS
#define IUI_FLATTEN_MAX_SEGMENTS 64
#endif

/* Color Manipulation (ARGB32 format) */

static inline uint8_t iui_color_alpha(uint32_t c)
{
    return (c >> 24) & 0xFF;
}

static inline uint8_t iui_color_red(uint32_t c)
{
    return (c >> 16) & 0xFF;
}

static inline uint8_t iui_color_green(uint32_t c)
{
    return (c >> 8) & 0xFF;
}

static inline uint8_t iui_color_blue(uint32_t c)
{
    return c & 0xFF;
}

static inline uint32_t iui_make_color(uint8_t r,
                                      uint8_t g,
                                      uint8_t b,
                                      uint8_t a)
{
    return ((uint32_t) a << 24) | ((uint32_t) r << 16) | ((uint32_t) g << 8) |
           b;
}

/* Alpha Blending: blend src over dst with Porter-Duff "over".
 *
 * Contract: every 0xAARRGGBB color, in the public API and in the framebuffer,
 * is straight (non-premultiplied) alpha. The framebuffer need not be opaque: a
 * headless port can clear to a translucent color and export RGBA, so the
 * destination alpha takes part in the blend:
 *
 *     ao = sa + da * (1 - sa)
 *     co = (cs * sa + cd * da * (1 - sa)) / ao      (co = 0 when ao = 0)
 *
 * Fast paths: sa == 0 returns dst unchanged (dst RGB is kept even when da is
 * 0), sa == 255 returns src, and an opaque dst (da == 255) uses (cs * sa + cd *
 * (255 - sa)) / 255 truncated, which matches the reference within 1 LSB. Any
 * other dst uses round-to-nearest, so a translucent result is within 1 LSB per
 * channel as well. ao == 0 needs sa == 0 and da == 0; the result is then dst,
 * whose RGB is ignored wherever alpha is 0.
 */
static inline uint32_t iui_blend_pixel(uint32_t dst, uint32_t src)
{
    uint32_t sa = iui_color_alpha(src);
    if (sa == 0)
        return dst;
    if (sa == 255)
        return src;

    uint32_t da = iui_color_alpha(dst);
    uint32_t sr = iui_color_red(src), sg = iui_color_green(src),
             sb = iui_color_blue(src);
    uint32_t dr = iui_color_red(dst), dg = iui_color_green(dst),
             db = iui_color_blue(dst);
    uint32_t inv_sa = 255 - sa;

    if (da == 255) {
        return iui_make_color((uint8_t) ((sr * sa + dr * inv_sa) / 255),
                              (uint8_t) ((sg * sa + dg * inv_sa) / 255),
                              (uint8_t) ((sb * sa + db * inv_sa) / 255), 255);
    }

    /* Translucent dst. Alpha scaled by 255 * 255: sa > 0, so a > 0 */
    uint32_t wd = da * inv_sa;
    uint32_t a = sa * 255 + wd;
    uint32_t ws = sa * 255;
    return iui_make_color((uint8_t) ((sr * ws + dr * wd + a / 2) / a),
                          (uint8_t) ((sg * ws + dg * wd + a / 2) / a),
                          (uint8_t) ((sb * ws + db * wd + a / 2) / a),
                          (uint8_t) ((a + 127) / 255));
}

/* @a color with its alpha scaled by @a brightness, which is in (0, 1] */
static inline uint32_t iui_aa_color(uint32_t color, float brightness)
{
    uint8_t new_alpha = (uint8_t) (iui_color_alpha(color) * brightness);
    return ((uint32_t) new_alpha << 24) | (color & 0x00FFFFFF);
}

/* Blend pixel with fractional alpha (for anti-aliasing) */
static inline uint32_t iui_blend_aa(uint32_t dst,
                                    uint32_t color,
                                    float brightness)
{
    if (!(brightness > 0.0f))
        return dst;
    if (brightness > 1.0f)
        brightness = 1.0f;

    return iui_blend_pixel(dst, iui_aa_color(color, brightness));
}

/* RGB565 pixels (uint16_t, bits 15..11 red, 10..5 green, 4..0 blue). The
 * destination is always opaque.
 */

/* The 0xAARRGGBB @a c as RGB565: each channel rounded to nearest; the alpha is
 * ignored. Exact, since 255 over 31 and over 63 is never a tie.
 */
static inline uint16_t iui_rgb565_encode(uint32_t c)
{
    uint32_t r = (iui_color_red(c) * 31u + 127u) / 255u;
    uint32_t g = (iui_color_green(c) * 63u + 127u) / 255u;
    uint32_t b = (iui_color_blue(c) * 31u + 127u) / 255u;
    return (uint16_t) ((r << 11) | (g << 5) | b);
}

/* The opaque 0xFFRRGGBB of an RGB565 pixel: the top bits of each channel are
 * repeated into the low bits, so 0 stays 0 and the maximum stays 255.
 */
static inline uint32_t iui_rgb565_decode(uint16_t p)
{
    uint32_t r = (p >> 11) & 0x1Fu, g = (p >> 5) & 0x3Fu, b = p & 0x1Fu;
    return iui_make_color((uint8_t) ((r << 3) | (r >> 2)),
                          (uint8_t) ((g << 2) | (g >> 4)),
                          (uint8_t) ((b << 3) | (b >> 2)), 255);
}

/* Blend @a src over the RGB565 pixel @a dst: the scalar reference for every
 * write to an RGB565 framebuffer
 */
static inline uint16_t iui_blend_pixel_rgb565(uint16_t dst, uint32_t src)
{
    uint32_t sa = iui_color_alpha(src);
    if (sa == 0)
        return dst;
    if (sa == 255)
        return iui_rgb565_encode(src);
    return iui_rgb565_encode(iui_blend_pixel(iui_rgb565_decode(dst), src));
}

/* iui_blend_aa() for an RGB565 destination */
static inline uint16_t iui_blend_aa_rgb565(uint16_t dst,
                                           uint32_t color,
                                           float brightness)
{
    if (!(brightness > 0.0f))
        return dst;
    if (brightness > 1.0f)
        brightness = 1.0f;

    return iui_blend_pixel_rgb565(dst, iui_aa_color(color, brightness));
}

/* Rasterizer Context and Primitives */

/* Bytes of one pixel of @a format */
static inline size_t iui_pixel_bytes(iui_pixel_format_t format)
{
    return format == IUI_PIXEL_RGB565 ? sizeof(uint16_t) : sizeof(uint32_t);
}

/* Span operations: the only loops that write runs of pixels.
 *
 * Each function works on n contiguous pixels of one format from dst (n may be
 * 0, which touches nothing). Pixel i depends only on pixel i of the destination
 * and of cov, so a run can be cut anywhere and processed in any order or width.
 * dst is aligned for one pixel and no more (a row can start at any offset); a
 * version that wants an aligned body splits a head and a tail with
 * iui_span_head(). dst and cov do not overlap.
 *
 * - fill_opaque: store color in every pixel (ARGB8888 keeps its alpha, RGB565
 *   drops it); the destination is not read.
 * - fill_alpha: blend color over every pixel with alpha in place of its own.
 * - blend_coverage: blend color over pixel i with alpha alpha(color) * cov[i] /
 *   255, rounded down; coverage 0 leaves the pixel, 255 is fill_alpha().
 *
 * A port substitutes functions through iui_raster_ctx_t.span_ops (see
 * docs/span-ops.md); a NULL entry is the scalar function of the format, the
 * reference to match byte for byte.
 */
typedef struct {
    void (*fill_opaque)(void *restrict dst, int n, uint32_t color);
    void (*fill_alpha)(void *restrict dst,
                       int n,
                       uint32_t color,
                       uint8_t alpha);
    void (*blend_coverage)(void *restrict dst,
                           int n,
                           uint32_t color,
                           const uint8_t *restrict cov);
} iui_span_ops_t;

/* Pixels a primitive hands to blend_coverage() at a time */
#define IUI_RASTER_SPAN_RUN 64

/* Rasterizer context - minimal state for drawing operations */
typedef struct {
    /* Pixels of pixel_format, aligned for it: reached through iui_raster_row()
     * for ARGB8888 and iui_raster_row16() for RGB565
     */
    void *framebuffer;
    int width, height;

    /* Bytes between the starts of two rows: at least width pixels and a
     * multiple of the pixel size, or 0 for packed rows. Bytes of a row past its
     * width pixels are padding and are never written.
     */
    size_t stride_bytes;
    iui_pixel_format_t pixel_format;
    int clip_min_x, clip_min_y;
    int clip_max_x, clip_max_y;
    uint64_t pixels_drawn; /* Optional counter for profiling */
    /* Band: the rows [band_y0, band_y1) of the width by height screen that the
     * storage holds, in rows [0, band_y1 - band_y0); drawing is clipped to
     * them. A band_y1 of 0 (a context filled in by hand) means the whole
     * height. @a rows is the storage capacity in rows (set by setup).
     */
    int band_y0, band_y1;
    int rows;

    /* Draw calls by kind, for profiling: single pixels (iui_raster_pixel and
     * iui_raster_pixel_aa calls that pass the clip), horizontal spans
     * (iui_raster_hline, including the rows of a fill) and rectangle fills
     * requested (every iui_raster_fill_rect call, clipped away or not). Line
     * and circle strokes write their pixels in runs and only add to
     * pixels_drawn.
     */
    uint64_t pixel_calls, span_calls, fill_calls;

    /* Span functions for pixel_format that replace the scalar ones, or NULL
     * (set by iui_raster_init(), so set it after setup); see iui_span_ops_t
     */
    const iui_span_ops_t *span_ops;
} iui_raster_ctx_t;

/* Coordinates beyond this many pixels from the origin are clamped or skipped
 * before they are converted to int, which would be undefined for NaN, infinite
 * or huge values.
 */
#define IUI_RASTER_COORD_LIMIT 1048576.f

/* @a v limited to [@a lo, @a hi], for a difference of coordinates taken in 64
 * bits so that it cannot overflow int
 */
static inline int iui_raster_clamp_i64(int64_t v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : (int) v);
}

/* The pixel span [*lo, *hi) covering @a to @b, clipped to [@min, @max) before
 * it is converted to int.
 *
 * Returns false when it is empty or not a number.
 */
static inline bool iui_raster_span(float a,
                                   float b,
                                   int min,
                                   int max,
                                   int *lo,
                                   int *hi)
{
    float fa = floorf(a), fb = ceilf(b);
    if (!(fa < (float) max) || !(fb > (float) min))
        return false;
    *lo = fa > (float) min ? (int) fa : min;
    *hi = fb < (float) max ? (int) fb : max;
    return *lo < *hi;
}

/* Whether a framebuffer of @a w by @a h pixels of @a format with rows @a
 * stride_bytes apart is a valid layout: a positive size, a stride that holds a
 * row and keeps every pixel aligned, and a total size that fits in size_t.
 */
static inline bool iui_raster_layout_valid_format(int w,
                                                  int h,
                                                  size_t stride_bytes,
                                                  iui_pixel_format_t format)
{
    size_t px = iui_pixel_bytes(format);
    if (w <= 0 || h <= 0 || (size_t) w > SIZE_MAX / px)
        return false;
    if (stride_bytes < (size_t) w * px || stride_bytes % px != 0)
        return false;
    return stride_bytes <= SIZE_MAX / (size_t) h;
}

/* iui_raster_layout_valid_format() for ARGB8888 */
static inline bool iui_raster_layout_valid(int w, int h, size_t stride_bytes)
{
    return iui_raster_layout_valid_format(w, h, stride_bytes,
                                          IUI_PIXEL_ARGB8888);
}

/* Bytes a framebuffer of @a h rows spaced @a stride_bytes apart occupies */
static inline size_t iui_raster_buffer_bytes(int h, size_t stride_bytes)
{
    return stride_bytes * (size_t) h;
}

/* End (exclusive) of the band: the height unless a band is set */
static inline int iui_raster_band_end(const iui_raster_ctx_t *r)
{
    return r->band_y1 > 0 ? r->band_y1 : r->height;
}

/* Start of row @a y, a screen row inside the band (the whole framebuffer when
 * no band is set). A stride of 0 means packed rows, so a context filled in by
 * hand still draws correctly. Rows of an RGB565 framebuffer are only 2-byte
 * aligned, so they are not typed.
 */
static inline void *iui_raster_row_ptr(const iui_raster_ctx_t *r, int y)
{
    size_t stride = r->stride_bytes
                        ? r->stride_bytes
                        : (size_t) r->width * iui_pixel_bytes(r->pixel_format);
    return (uint8_t *) r->framebuffer + (size_t) (y - r->band_y0) * stride;
}

/* Start of row @a y of an ARGB8888 framebuffer */
static inline uint32_t *iui_raster_row(const iui_raster_ctx_t *r, int y)
{
    return (uint32_t *) iui_raster_row_ptr(r, y);
}

/* Start of row @a y of an RGB565 framebuffer */
static inline uint16_t *iui_raster_row16(const iui_raster_ctx_t *r, int y)
{
    return (uint16_t *) iui_raster_row_ptr(r, y);
}

/* The pixel at (@a x, @a y), inside the framebuffer or band, as 0xAARRGGBB: an
 * RGB565 pixel is decoded and opaque
 */
static inline uint32_t iui_raster_get(const iui_raster_ctx_t *r, int x, int y)
{
    return r->pixel_format == IUI_PIXEL_RGB565
               ? iui_rgb565_decode(iui_raster_row16(r, y)[x])
               : iui_raster_row(r, y)[x];
}

/* Blend @a color into pixel @a x of @a row, a row of the framebuffer, in its
 * format
 */
static inline void iui_raster_blend(const iui_raster_ctx_t *r,
                                    void *row,
                                    int x,
                                    uint32_t color)
{
    if (r->pixel_format == IUI_PIXEL_RGB565) {
        uint16_t *px = (uint16_t *) row + x;
        *px = iui_blend_pixel_rgb565(*px, color);
    } else {
        uint32_t *px = (uint32_t *) row + x;
        *px = iui_blend_pixel(*px, color);
    }
}

/* Scalar span functions: the reference of iui_span_ops_t */

static inline void iui_span_fill_opaque_argb8888(void *restrict dst,
                                                 int n,
                                                 uint32_t color)
{
    uint32_t *d = (uint32_t *) dst;
    for (int i = 0; i < n; i++)
        d[i] = color;
}

static inline void iui_span_fill_alpha_argb8888(void *restrict dst,
                                                int n,
                                                uint32_t color,
                                                uint8_t alpha)
{
    uint32_t *d = (uint32_t *) dst;
    uint32_t src = (color & 0x00FFFFFFu) | ((uint32_t) alpha << 24);
    for (int i = 0; i < n; i++)
        d[i] = iui_blend_pixel(d[i], src);
}

static inline void iui_span_blend_coverage_argb8888(void *restrict dst,
                                                    int n,
                                                    uint32_t color,
                                                    const uint8_t *restrict cov)
{
    uint32_t *d = (uint32_t *) dst;
    uint32_t sa = iui_color_alpha(color), rgb = color & 0x00FFFFFFu;
    for (int i = 0; i < n; i++) {
        uint32_t c = cov[i];
        if (c)
            d[i] = iui_blend_pixel(
                d[i], rgb | ((c == 255 ? sa : sa * c / 255u) << 24));
    }
}

static inline void iui_span_fill_opaque_rgb565(void *restrict dst,
                                               int n,
                                               uint32_t color)
{
    uint16_t *d = (uint16_t *) dst;
    uint16_t solid = iui_rgb565_encode(color);
    for (int i = 0; i < n; i++)
        d[i] = solid;
}

static inline void iui_span_fill_alpha_rgb565(void *restrict dst,
                                              int n,
                                              uint32_t color,
                                              uint8_t alpha)
{
    uint16_t *d = (uint16_t *) dst;
    uint32_t src = (color & 0x00FFFFFFu) | ((uint32_t) alpha << 24);
    for (int i = 0; i < n; i++)
        d[i] = iui_blend_pixel_rgb565(d[i], src);
}

static inline void iui_span_blend_coverage_rgb565(void *restrict dst,
                                                  int n,
                                                  uint32_t color,
                                                  const uint8_t *restrict cov)
{
    uint16_t *d = (uint16_t *) dst;
    uint32_t sa = iui_color_alpha(color), rgb = color & 0x00FFFFFFu;
    for (int i = 0; i < n; i++) {
        uint32_t c = cov[i];
        if (c)
            d[i] = iui_blend_pixel_rgb565(
                d[i], rgb | ((c == 255 ? sa : sa * c / 255u) << 24));
    }
}

/* The scalar functions of @a format as a table: the reference to compare a
 * port's table with
 */
static inline const iui_span_ops_t *iui_span_ops_scalar(
    iui_pixel_format_t format)
{
    static const iui_span_ops_t argb = {iui_span_fill_opaque_argb8888,
                                        iui_span_fill_alpha_argb8888,
                                        iui_span_blend_coverage_argb8888};
    static const iui_span_ops_t rgb = {iui_span_fill_opaque_rgb565,
                                       iui_span_fill_alpha_rgb565,
                                       iui_span_blend_coverage_rgb565};
    return format == IUI_PIXEL_RGB565 ? &rgb : &argb;
}

/* Pixels from @a dst to the next @a align_bytes boundary, at most @a n: the
 * head to handle on its own before an aligned body. @a align_bytes is a power
 * of two and a multiple of @a pixel_bytes, and @a dst is pixel aligned.
 */
static inline int iui_span_head(const void *dst,
                                size_t align_bytes,
                                size_t pixel_bytes,
                                int n)
{
    size_t off = (uintptr_t) dst & (align_bytes - 1);
    size_t head = off ? (align_bytes - off) / pixel_bytes : 0;
    return head < (size_t) n ? (int) head : n;
}

/* The fill of a box and its alpha loop stay out of line: the compiler inlines
 * them into the box code or not by how many callers they have, and inlined
 * there they ran up to 15% slower (the dashboard scene of make bench).
 */
#if defined(__GNUC__)
#define IUI_SPAN_NOINLINE __attribute__((noinline))
#else
#define IUI_SPAN_NOINLINE
#endif

/* Run a span function of the context: its own or the scalar one */

static inline void iui_span_fill_opaque(const iui_raster_ctx_t *r,
                                        void *dst,
                                        int n,
                                        uint32_t color)
{
    const iui_span_ops_t *o = r->span_ops;
    if (o && o->fill_opaque)
        o->fill_opaque(dst, n, color);
    else if (r->pixel_format == IUI_PIXEL_RGB565)
        iui_span_fill_opaque_rgb565(dst, n, color);
    else
        iui_span_fill_opaque_argb8888(dst, n, color);
}

static IUI_SPAN_NOINLINE void iui_span_fill_alpha(const iui_raster_ctx_t *r,
                                                  void *dst,
                                                  int n,
                                                  uint32_t color,
                                                  uint8_t alpha)
{
    const iui_span_ops_t *o = r->span_ops;
    if (o && o->fill_alpha)
        o->fill_alpha(dst, n, color, alpha);
    else if (r->pixel_format == IUI_PIXEL_RGB565)
        iui_span_fill_alpha_rgb565(dst, n, color, alpha);
    else
        iui_span_fill_alpha_argb8888(dst, n, color, alpha);
}

static inline void iui_span_blend_coverage(const iui_raster_ctx_t *r,
                                           void *dst,
                                           int n,
                                           uint32_t color,
                                           const uint8_t *cov)
{
    const iui_span_ops_t *o = r->span_ops;
    if (o && o->blend_coverage)
        o->blend_coverage(dst, n, color, cov);
    else if (r->pixel_format == IUI_PIXEL_RGB565)
        iui_span_blend_coverage_rgb565(dst, n, color, cov);
    else
        iui_span_blend_coverage_argb8888(dst, n, color, cov);
}

/* Pixel @a x of row @a y, for the start of a span */
static inline void *iui_raster_px_ptr(const iui_raster_ctx_t *r, int x, int y)
{
    return (uint8_t *) iui_raster_row_ptr(r, y) +
           (size_t) x * iui_pixel_bytes(r->pixel_format);
}

/* Initialize raster context with full-screen clipping and packed rows */
static inline void iui_raster_init(iui_raster_ctx_t *r,
                                   uint32_t *fb,
                                   int w,
                                   int h)
{
    r->framebuffer = fb;
    r->width = w;
    r->height = h;
    r->stride_bytes = w > 0 ? (size_t) w * sizeof(uint32_t) : 0;
    r->pixel_format = IUI_PIXEL_ARGB8888;
    r->clip_min_x = 0;
    r->clip_min_y = 0;
    r->clip_max_x = w;
    r->clip_max_y = h;
    r->band_y0 = 0;
    r->band_y1 = h;
    r->rows = h;
    r->pixels_drawn = 0;
    r->pixel_calls = r->span_calls = r->fill_calls = 0;
    r->span_ops = NULL;
}

/* Like iui_raster_init() for pixels of @a format, with rows @a stride_bytes
 * apart; 0 means packed rows. The buffer must hold iui_raster_buffer_bytes()
 * and be aligned for its pixels (@a fb is a uint32_t pointer only by type).
 *
 * Returns false, leaving @a r as it was, when @a fb is NULL or misaligned or
 * the layout is not valid.
 */
static inline bool iui_raster_setup_format(iui_raster_ctx_t *r,
                                           void *fb,
                                           int w,
                                           int h,
                                           size_t stride_bytes,
                                           iui_pixel_format_t format)
{
    size_t px = iui_pixel_bytes(format);
    if (w > 0 && stride_bytes == 0 && (size_t) w <= SIZE_MAX / px)
        stride_bytes = (size_t) w * px;
    if (!fb || (uintptr_t) fb % px != 0 ||
        !iui_raster_layout_valid_format(w, h, stride_bytes, format))
        return false;
    iui_raster_init(r, (uint32_t *) fb, w, h);
    r->stride_bytes = stride_bytes;
    r->pixel_format = format;
    return true;
}

/* iui_raster_setup_format() for ARGB8888 */
static inline bool iui_raster_setup(iui_raster_ctx_t *r,
                                    uint32_t *fb,
                                    int w,
                                    int h,
                                    size_t stride_bytes)
{
    return iui_raster_setup_format(r, fb, w, h, stride_bytes,
                                   IUI_PIXEL_ARGB8888);
}

/* Set clipping rectangle, in screen coordinates; the part outside the band (the
 * framebuffer when none is set) is cut off. An empty or inverted rectangle
 * becomes an empty one on its minimum edge, so the clip always lies inside the
 * band with min <= max, and the distances drawing takes to its edges cannot
 * overflow.
 */
static inline void iui_raster_set_clip(iui_raster_ctx_t *r,
                                       int min_x,
                                       int min_y,
                                       int max_x,
                                       int max_y)
{
    int band_end = iui_raster_band_end(r);
    min_x = min_x < 0 ? 0 : (min_x > r->width ? r->width : min_x);
    min_y =
        min_y < r->band_y0 ? r->band_y0 : (min_y > band_end ? band_end : min_y);
    r->clip_min_x = min_x;
    r->clip_min_y = min_y;
    r->clip_max_x =
        max_x > r->width ? r->width : (max_x < min_x ? min_x : max_x);
    r->clip_max_y =
        max_y > band_end ? band_end : (max_y < min_y ? min_y : max_y);
}

/* Reset clipping to the whole band (the framebuffer when none is set) */
static inline void iui_raster_reset_clip(iui_raster_ctx_t *r)
{
    r->clip_min_x = 0;
    r->clip_min_y = r->band_y0;
    r->clip_max_x = r->width;
    r->clip_max_y = iui_raster_band_end(r);
}

/* Draw the screen rows [@a y0, @a y0 + @a rows) next: the storage row 0 becomes
 * screen row @a y0 and the clip is reset to the band. A band running past the
 * screen is cut (a short last band). Storage is not cleared.
 *
 * Returns false, leaving the band as it was, when @a y0 is outside the screen,
 * @a rows is not positive or more than the storage holds.
 */
static inline bool iui_raster_ctx_set_band(iui_raster_ctx_t *r,
                                           int y0,
                                           int rows)
{
    int capacity = r->rows > 0 ? r->rows : r->height; /* 0: filled by hand */
    if (y0 < 0 || y0 >= r->height || rows <= 0 || rows > capacity)
        return false;
    r->band_y0 = y0;
    r->band_y1 = rows > r->height - y0 ? r->height : y0 + rows;
    iui_raster_reset_clip(r);
    return true;
}

/* Like iui_raster_setup_format() for a screen of @a w by @a screen_h pixels
 * whose storage holds @a band_rows rows only: one band at a time is drawn into
 * it with iui_raster_ctx_set_band(). Geometry, clips and pixel reads stay in
 * screen coordinates. The band starts as the first band_rows rows (fewer if the
 * screen is shorter). The buffer must hold iui_raster_buffer_bytes() of @a
 * band_rows.
 *
 * Returns false, leaving @a r as it was, as iui_raster_setup_format() does, or
 * when @a screen_h or @a band_rows is not positive.
 */
static inline bool iui_raster_setup_band_format(iui_raster_ctx_t *r,
                                                void *fb,
                                                int w,
                                                int screen_h,
                                                int band_rows,
                                                size_t stride_bytes,
                                                iui_pixel_format_t format)
{
    if (screen_h <= 0 || band_rows <= 0 ||
        !iui_raster_setup_format(r, fb, w, band_rows, stride_bytes, format))
        return false;
    r->height = screen_h;
    return iui_raster_ctx_set_band(r, 0, band_rows);
}

/* Set pixel with clipping and alpha blending */
static inline void iui_raster_pixel(iui_raster_ctx_t *r,
                                    int x,
                                    int y,
                                    uint32_t color)
{
    if (x < r->clip_min_x || x >= r->clip_max_x || y < r->clip_min_y ||
        y >= r->clip_max_y)
        return;

    iui_raster_blend(r, iui_raster_row_ptr(r, y), x, color);
    r->pixels_drawn++;
    r->pixel_calls++;
}

/* Set pixel with anti-aliasing brightness factor */
static inline void iui_raster_pixel_aa(iui_raster_ctx_t *r,
                                       int x,
                                       int y,
                                       uint32_t color,
                                       float brightness)
{
    if (!(brightness > 0.0f))
        return;
    if (x < r->clip_min_x || x >= r->clip_max_x || y < r->clip_min_y ||
        y >= r->clip_max_y)
        return;

    /* The alpha scaled like iui_blend_aa() does. One pixel is blended here and
     * not through the span table, whose call would cost more than the blend:
     * the result is that of fill_alpha() for one pixel.
     */
    uint32_t c = iui_aa_color(color, brightness > 1.0f ? 1.0f : brightness);
    iui_raster_blend(r, iui_raster_row_ptr(r, y), x, c);
    r->pixels_drawn++;
    r->pixel_calls++;
}

/* Store @a color in (alpha 255) or blend it with @a alpha over the @a count
 * pixels from column @a x0 of the rows [@a y0, @a y1), which are inside the
 * band and the framebuffer (a fill, not a single row: see iui_raster_hline).
 * Rows that follow each other in memory (the whole width of packed rows) are
 * one run, so the span table is called once.
 */
static IUI_SPAN_NOINLINE void iui_raster_fill_rows(const iui_raster_ctx_t *r,
                                                   int x0,
                                                   int count,
                                                   int y0,
                                                   int y1,
                                                   uint32_t color,
                                                   uint8_t alpha)
{
    int rows = y1 - y0;
    bool packed = count == r->width &&
                  (r->stride_bytes == 0 ||
                   r->stride_bytes ==
                       (size_t) r->width * iui_pixel_bytes(r->pixel_format)) &&
                  (int64_t) rows * count <= INT_MAX;
    int step = packed ? rows : 1; /* rows per call */
    for (int y = y0; y < y1; y += step) {
        void *dst = iui_raster_px_ptr(r, x0, y);
        if (alpha == 255)
            iui_span_fill_opaque(r, dst, count * step, color);
        else
            iui_span_fill_alpha(r, dst, count * step, color, alpha);
    }
}

/* Draw horizontal line with clipping */
static inline void iui_raster_hline(iui_raster_ctx_t *r,
                                    int x0,
                                    int x1,
                                    int y,
                                    uint32_t color)
{
    if (y < r->clip_min_y || y >= r->clip_max_y)
        return;

    if (x0 > x1) {
        int tmp = x0;
        x0 = x1;
        x1 = tmp;
    }

    int start = x0 < r->clip_min_x ? r->clip_min_x : x0;
    int end = x1 >= r->clip_max_x ? r->clip_max_x - 1 : x1;

    uint8_t sa = iui_color_alpha(color);
    if (sa == 0)
        return;

    if (start > end)
        return;

    int count = end - start + 1;
    void *dst = iui_raster_px_ptr(r, start, y);
    if (sa == 255)
        iui_span_fill_opaque(r, dst, count, color);
    else
        iui_span_fill_alpha(r, dst, count, color, sa);
    r->pixels_drawn += (uint64_t) count;
    r->span_calls++;
}

/* Fill rectangle (no rounding) */
static inline void iui_raster_fill_rect(iui_raster_ctx_t *r,
                                        int x,
                                        int y,
                                        int w,
                                        int h,
                                        uint32_t color)
{
    r->fill_calls++;
    if (w <= 0 || h <= 0)
        return;

    /* The far edges are summed in 64 bits: the int sums overflow for extreme
     * sizes
     */
    int first = y < r->clip_min_y ? r->clip_min_y : y;
    int end = iui_raster_clamp_i64((int64_t) y + h, first, r->clip_max_y);
    int x1 = iui_raster_clamp_i64((int64_t) x + w - 1, INT_MIN, INT_MAX);
    int start = x < r->clip_min_x ? r->clip_min_x : x;
    if (x1 >= r->clip_max_x)
        x1 = r->clip_max_x - 1;
    uint8_t sa = iui_color_alpha(color);
    if (sa == 0 || start > x1 || first >= end)
        return;

    int count = x1 - start + 1, rows = end - first;
    iui_raster_fill_rows(r, start, count, first, end, color, sa);
    r->pixels_drawn += (uint64_t) count * (uint64_t) rows;
    r->span_calls += (uint64_t) rows;
}

/* Coverage of a pixel whose center lies at signed distance @a d from a shape
 * boundary, negative inside: the anti-aliasing rule of the header comment.
 */
static inline float iui_raster_sdf_coverage(float d)
{
    float c = 0.5f - d;
    return c < 0.0f ? 0.0f : (c > 1.0f ? 1.0f : c);
}

/* Coverage byte of a pixel center at signed distance @d, truncated as
 * iui_aa_color() does
 */
static inline uint8_t iui_raster_sdf_cov_u8(float d)
{
    return (uint8_t) (iui_raster_sdf_coverage(d) * 255.0f);
}

/* Blend the @n coverages @cov of the pixels from (@px, @py) on, those inside
 * the clip, and count the ones that draw
 */
static inline void iui_raster_blend_clipped(iui_raster_ctx_t *r,
                                            int px,
                                            int n,
                                            int py,
                                            uint32_t color,
                                            const uint8_t *cov)
{
    int lo = r->clip_min_x > px ? r->clip_min_x - px : 0;
    int64_t room = (int64_t) r->clip_max_x - px;
    int hi = room < n ? (int) room : n;
    if (lo >= hi)
        return;
    iui_span_blend_coverage(r, iui_raster_px_ptr(r, px + lo, py), hi - lo,
                            color, cov + lo);
    for (int i = lo; i < hi; i++)
        r->pixels_drawn += cov[i] != 0;
}

/* Coverage of the @n pixels from column @px of a row whose pixel centers are
 * @dy2 (squared) below the center of a circle of @radius about x = @cx: the
 * signed distance to the circle
 */
static inline void iui_raster_circle_cov(uint8_t *cov,
                                         int px,
                                         int n,
                                         float cx,
                                         float dy2,
                                         float radius)
{
    for (int i = 0; i < n; i++) {
        float dx = (float) (px + i) + 0.5f - cx;
        cov[i] = iui_raster_sdf_cov_u8(sqrtf(dx * dx + dy2) - radius);
    }
}

/* Blend the pixels [@x0, @x1) of row @py whose coverage is the signed distance
 * to a circle of @radius about (@cx, @cy): a filled disc's edge. @dy2 is the
 * squared vertical distance of the row's pixel centers to @cy. Pixels outside
 * the clip are left alone.
 */
static inline void iui_raster_circle_edge(iui_raster_ctx_t *r,
                                          int x0,
                                          int x1,
                                          int py,
                                          float cx,
                                          float dy2,
                                          float radius,
                                          uint32_t color)
{
    if (x0 < r->clip_min_x)
        x0 = r->clip_min_x;
    if (x1 > r->clip_max_x)
        x1 = r->clip_max_x;
    for (int run = x0; run < x1;) {
        int n = x1 - run < IUI_RASTER_SPAN_RUN ? x1 - run : IUI_RASTER_SPAN_RUN;
        uint8_t cov[IUI_RASTER_SPAN_RUN];
        iui_raster_circle_cov(cov, run, n, cx, dy2, radius);
        iui_raster_blend_clipped(r, run, n, py, color, cov);
        run += n;
    }
}

/* floorf() and ceilf() as integers, for values that fit an int, without a call
 * to the math library
 */
static inline int iui_raster_floor_i(float v)
{
    int i = (int) v;
    return i - (v < (float) i);
}

static inline int iui_raster_ceil_i(float v)
{
    int i = (int) v;
    return i + (v > (float) i);
}

/* The columns that a row of a circle of @radius about x = @cx touches. @dy2 is
 * the squared vertical distance of the row's pixel centers to the center. The
 * pixel centers nearer than radius - 0.5 are solid, those farther than radius +
 * 0.5 are outside, and the rest are the edge.
 *
 * The columns [*first, *end) are not outside.
 *
 * Returns true when the row has a solid core, the columns [*in_first,
 * *in_last]; the edge is then the rest.
 */
static inline bool iui_raster_circle_row(float cx,
                                         float dy2,
                                         float radius,
                                         int *first,
                                         int *end,
                                         int *in_first,
                                         int *in_last)
{
    float outer = radius + 0.5f, inner = radius - 0.5f;
    float s_out = sqrtf(fmaxf(outer * outer - dy2, 0.0f));
    *first = iui_raster_floor_i(cx - s_out - 0.5f);
    *end = iui_raster_ceil_i(cx + s_out - 0.5f) + 1;
    if (!(inner > 0.0f && dy2 < inner * inner))
        return false;
    float s_in = sqrtf(inner * inner - dy2);
    *in_first = iui_raster_ceil_i(cx - s_in - 0.5f);
    *in_last = iui_raster_floor_i(cx + s_in - 0.5f);
    return *in_first <= *in_last;
}

/* The two corners of a row of a rounded box whose left edge is at @x, whose
 * width is @w and whose corner circles have @radius: the row is @dy2 (squared)
 * from the rows of the circle centers. Each corner has the coverage of its
 * pixel centers' signed distance, the right one mirroring the left. Walks from
 * the first pixel center within radius + 0.5 of a circle center to the first
 * one inside radius - 0.5, which is solid: it takes no square root. Gives the
 * number of pixels from each side that the caller must not fill, at most
 * @reach.
 */
static inline int iui_raster_corner_row(iui_raster_ctx_t *r,
                                        int x,
                                        int w,
                                        int py,
                                        float dy2,
                                        float radius,
                                        int reach,
                                        uint32_t color)
{
    float outer = radius + 0.5f, inner = radius - 0.5f;
    float inner2 = inner > 0.0f ? inner * inner : -1.0f;
    float s_out = sqrtf(fmaxf(outer * outer - dy2, 0.0f));
    /* floor() of a value of at least -1 */
    int col = (int) (radius - s_out + 0.5f) - 1;
    if (col < 0)
        col = 0;

    while (col < reach) {
        uint8_t cov[IUI_RASTER_SPAN_RUN], mirror[IUI_RASTER_SPAN_RUN];
        int n = 0;
        for (; n < IUI_RASTER_SPAN_RUN && col + n < reach; n++) {
            float dx = (float) (col + n) + 0.5f - radius;
            float d2 = dx * dx + dy2;
            if (d2 < inner2) {
                reach = col + n; /* the solid core starts here */
                break;
            }
            cov[n] = iui_raster_sdf_cov_u8(sqrtf(d2) - radius);
        }
        for (int i = 0; i < n; i++)
            mirror[i] = cov[n - 1 - i];
        iui_raster_blend_clipped(r, x + col, n, py, color, cov);
        iui_raster_blend_clipped(r, x + w - col - n, n, py, color, mirror);
        col += n;
    }
    return reach;
}

/* Fill rounded rectangle with anti-aliased corners */
static inline void iui_raster_rounded_rect(iui_raster_ctx_t *r,
                                           float fx,
                                           float fy,
                                           float fw,
                                           float fh,
                                           float radius,
                                           uint32_t color)
{
    /* A NaN skips the box. An edge far off the framebuffer is pulled in, which
     * leaves the visible pixels as they were.
     */
    float left = floorf(fx), top = floorf(fy);
    float right = ceilf(fx + fw), bottom = ceilf(fy + fh);
    if (!(left < right) || !(top < bottom))
        return;
    left = fmaxf(left, -IUI_RASTER_COORD_LIMIT);
    top = fmaxf(top, -IUI_RASTER_COORD_LIMIT);
    right = fminf(right, IUI_RASTER_COORD_LIMIT);
    bottom = fminf(bottom, IUI_RASTER_COORD_LIMIT);
    if (!(left < right) || !(top < bottom))
        return;
    int x = (int) left, y = (int) top;
    int w = (int) right - x, h = (int) bottom - y;

    if (!(radius > 0.5f)) {
        iui_raster_fill_rect(r, x, y, w, h, color);
        return;
    }

    /* Clamp radius to half of smaller dimension */
    if (radius > (float) w / 2.0f)
        radius = (float) w / 2.0f;
    if (radius > (float) h / 2.0f)
        radius = (float) h / 2.0f;

    /* A corner is the part of a quarter circle about (x + radius, y + radius)
     * whose pixel centers lie on the outer side of the center; the rest of the
     * row is solid. The box has whole-pixel edges, so no other edge needs
     * coverage. A corner never reaches past the middle column.
     */
    int reach = (int) floorf(radius + 0.5f);
    if (reach > w / 2)
        reach = w / 2;
    float far_c = (float) h - radius;

    /* Only the rows inside the clip are walked */
    int first = iui_raster_clamp_i64((int64_t) r->clip_min_y - y, 0, h);
    int end = iui_raster_clamp_i64((int64_t) r->clip_max_y - y, 0, h);
    for (int row = first; row < end; row++) {
        int line_y = y + row;
        float mid = (float) row + 0.5f;
        float dy = fmaxf(fmaxf(radius - mid, mid - far_c), 0.0f);
        int core = 0;
        if (dy > 0.0f)
            core = iui_raster_corner_row(r, x, w, line_y, dy * dy, radius,
                                         reach, color);
        if (core <= w - 1 - core)
            iui_raster_hline(r, x + core, x + w - 1 - core, line_y, color);
    }
}

/* A stroke is at least this wide, so it covers a pixel center at all */
#define IUI_RASTER_MIN_STROKE_WIDTH 1.0f

/* Draw a capsule (a line segment with a radius, round at both ends) using its
 * signed distance field: the stroke of a line or a path segment.
 *
 * Optimizations:
 * - Squared distance early-out avoids sqrtf for solid core pixels
 * - Pre-clipped bounding box eliminates redundant per-pixel bounds checks
 */
static inline void iui_raster_capsule(iui_raster_ctx_t *r,
                                      float x0,
                                      float y0,
                                      float x1,
                                      float y1,
                                      float radius,
                                      uint32_t color)
{
    if (radius <= 0.0f)
        return;

    /* Precompute squared thresholds for the early-out: the ramp of
     * iui_raster_sdf_coverage spans [radius - 0.5, radius + 0.5]
     */
    float inner_r = radius - 0.5f;
    float outer_r = radius + 0.5f;
    float inner_r2 = (inner_r > 0.0f) ? inner_r * inner_r : 0.0f;
    float outer_r2 = outer_r * outer_r;

    /* Compute bounding box with tighter margin */
    float margin = outer_r + 0.5f;
    float min_xf = fminf(x0, x1) - margin;
    float max_xf = fmaxf(x0, x1) + margin;
    float min_yf = fminf(y0, y1) - margin;
    float max_yf = fmaxf(y0, y1) + margin;

    /* Clip to framebuffer - after this, no per-pixel bounds check needed */
    int min_x, max_x, min_y, max_y;
    if (!iui_raster_span(min_xf, max_xf, r->clip_min_x, r->clip_max_x, &min_x,
                         &max_x) ||
        !iui_raster_span(min_yf, max_yf, r->clip_min_y, r->clip_max_y, &min_y,
                         &max_y))
        return;

    float dx = x1 - x0;
    float dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    /* A segment shorter than this is a point (as in iui_raster_path_stroke) */
    float inv_len2 = (len2 > 0.000001f) ? 1.0f / len2 : 0.0f;

    /* Precompute scaled direction for incremental dot product */
    float dx_scaled = dx * inv_len2;
    float dy_scaled = dy * inv_len2;
    float fx_start = (float) min_x + 0.5f;
    float fx_x0 = fx_start - x0;


    /* For each pixel, compute the coverage; the row is blended in runs */
    for (int py = min_y; py < max_y; py++) {
        float fy = (float) py + 0.5f;
        float fy_y0 = fy - y0;

        /* Incremental dot product: start value for this row */
        float dot_base = fx_x0 * dx_scaled + fy_y0 * dy_scaled;
        float fx = fx_start;

        for (int run = min_x; run < max_x;) {
            int n = max_x - run < IUI_RASTER_SPAN_RUN ? max_x - run
                                                      : IUI_RASTER_SPAN_RUN;
            uint8_t cov[IUI_RASTER_SPAN_RUN];
            uint64_t drawn = 0;

            for (int i = 0; i < n; i++) {
                /* Project point onto line segment, clamp t to [0,1] */
                float t;
                if (inv_len2 == 0.0f) {
                    t = 0.0f;
                } else {
                    t = dot_base;
                    if (t < 0.0f)
                        t = 0.0f;
                    else if (t > 1.0f)
                        t = 1.0f;
                }

                /* Closest point on segment */
                float cx = x0 + t * dx;
                float cy = y0 + t * dy;

                /* Squared distance from pixel center to closest point */
                float dist_x = fx - cx;
                float dist_y = fy - cy;
                float dist2 = dist_x * dist_x + dist_y * dist_y;

                /* Early-out using squared distance comparisons (avoids sqrtf)
                 */
                if (dist2 < inner_r2) {
                    /* Fully inside solid core */
                    cov[i] = 255;
                    drawn++;
                } else if (dist2 < outer_r2) {
                    /* In AA band - need sqrtf for accurate coverage */
                    cov[i] = iui_raster_sdf_cov_u8(sqrtf(dist2) - radius);
                    drawn++;
                } else {
                    cov[i] = 0; /* outside capsule */
                }

                /* Increment for next pixel */
                dot_base += dx_scaled;
                fx += 1.0f;
            }
            iui_span_blend_coverage(r, iui_raster_px_ptr(r, run, py), n, color,
                                    cov);
            r->pixels_drawn += drawn;
            run += n;
        }
    }
}

/* Draw line with thickness: a capsule, like each segment of a path stroke */
static inline void iui_raster_line(iui_raster_ctx_t *r,
                                   float x0,
                                   float y0,
                                   float x1,
                                   float y1,
                                   float width,
                                   uint32_t color)
{
    if (!(width >= IUI_RASTER_MIN_STROKE_WIDTH))
        width = IUI_RASTER_MIN_STROKE_WIDTH;

    iui_raster_capsule(r, x0, y0, x1, y1, width * 0.5f, color);
}

/* Fill circle: the coverage of each pixel comes from its center's signed
 * distance to the boundary, as for a stroke
 */
static inline void iui_raster_circle_fill(iui_raster_ctx_t *r,
                                          float cx,
                                          float cy,
                                          float radius,
                                          uint32_t color)
{
    if (!(radius > 0.5f) || !(radius < IUI_RASTER_COORD_LIMIT) ||
        !(fabsf(cx) < IUI_RASTER_COORD_LIMIT) ||
        !(fabsf(cy) < IUI_RASTER_COORD_LIMIT))
        return;

    /* Only the rows inside the clip are walked */
    int y0 = iui_raster_clamp_i64((int64_t) floorf(cy - radius - 1.0f),
                                  r->clip_min_y, r->clip_max_y);
    int y1 = iui_raster_clamp_i64((int64_t) ceilf(cy + radius + 1.0f),
                                  r->clip_min_y, r->clip_max_y);
    for (int py = y0; py < y1; py++) {
        float dy = (float) py + 0.5f - cy;
        float dy2 = dy * dy;
        float outer = radius + 0.5f;
        if (dy2 >= outer * outer)
            continue;

        int first, end, in_first, in_last;
        bool solid = iui_raster_circle_row(cx, dy2, radius, &first, &end,
                                           &in_first, &in_last);
        if (solid) {
            iui_raster_circle_edge(r, first, in_first, py, cx, dy2, radius,
                                   color);
            iui_raster_hline(r, in_first, in_last, py, color);
            iui_raster_circle_edge(r, in_last + 1, end, py, cx, dy2, radius,
                                   color);
        } else {
            iui_raster_circle_edge(r, first, end, py, cx, dy2, radius, color);
        }
    }
}

/* Stroke circle outline using SDF (signed distance field) for perfect AA.
 * Renders an annulus (ring) by computing distance to the circle center and
 * checking if it falls within the stroke band.
 */
static inline void iui_raster_circle_stroke(iui_raster_ctx_t *r,
                                            float cx,
                                            float cy,
                                            float radius,
                                            float width,
                                            uint32_t color)
{
    if (radius <= 0.0f || width <= 0.0f)
        return;

    float half_w = width * 0.5f;
    if (half_w < IUI_RASTER_MIN_STROKE_WIDTH * 0.5f)
        half_w = IUI_RASTER_MIN_STROKE_WIDTH * 0.5f;

    float outer_r = radius + half_w + 1.0f;

    /* Bounding box, clipped to framebuffer */
    int min_x, max_x, min_y, max_y;
    if (!iui_raster_span(cx - outer_r, cx + outer_r, r->clip_min_x,
                         r->clip_max_x, &min_x, &max_x) ||
        !iui_raster_span(cy - outer_r, cy + outer_r, r->clip_min_y,
                         r->clip_max_y, &min_y, &max_y))
        return;

    for (int py = min_y; py < max_y; py++) {
        float fy = (float) py + 0.5f - cy;
        float fy2 = fy * fy;

        /* The coverage of a row is blended in runs, as a capsule's is */
        for (int run = min_x; run < max_x;) {
            int n = max_x - run < IUI_RASTER_SPAN_RUN ? max_x - run
                                                      : IUI_RASTER_SPAN_RUN;
            uint8_t cov[IUI_RASTER_SPAN_RUN];
            uint64_t drawn = 0;

            for (int i = 0; i < n; i++) {
                float fx = (float) (run + i) + 0.5f - cx;

                /* Distance from pixel center to circle center */
                float dist_to_center = sqrtf(fx * fx + fy2);

                /* Distance to the ring (annulus) - how far from radius line */
                float dist_to_ring = fabsf(dist_to_center - radius);

                float coverage = iui_raster_sdf_coverage(dist_to_ring - half_w);
                /* Truncated, as iui_aa_color() does; NaN draws nothing */
                cov[i] = coverage > 0.0f ? (uint8_t) (coverage * 255.0f) : 0;
                drawn += coverage > 0.0f;
            }
            if (drawn)
                iui_span_blend_coverage(r, iui_raster_px_ptr(r, run, py), n,
                                        color, cov);
            r->pixels_drawn += drawn;
            run += n;
        }
    }
}

/* Normalize a finite angle to [0, 2*PI) in constant time. fmodf() is exact, so
 * its result is in (-2*PI, 2*PI); one correction step then folds negatives up.
 * The addition can round up to exactly 2*PI for a tiny negative input, which is
 * folded to 0. Callers must reject non-finite angles first: NaN and infinity
 * have no meaningful direction.
 */
static inline float iui_normalize_angle(float angle)
{
    const float two_pi = (float) IUI_PORT_PI * 2.0f;
    angle = fmodf(angle, two_pi);
    if (angle < 0.0f)
        angle += two_pi;
    if (angle >= two_pi)
        angle = 0.0f;
    return angle;
}

/* Arc membership for an angle and bounds already in [0, 2*PI). Handles
 * wraparound past 0/2*PI.
 */
static inline int iui_angle_in_arc_norm(float angle, float start, float end)
{
    if (start <= end)
        return angle >= start && angle <= end;
    return angle >= start || angle <= end;
}

/* Radians: a sweep this close under a full turn is drawn as a full ring. About
 * 0.05 px of arc length at a 500 px radius. The test also allows two float ulps
 * of the end angle, the rounding error of "start + 2*PI" for large angles.
 */
#ifndef IUI_RASTER_ARC_FULL_EPS
#define IUI_RASTER_ARC_FULL_EPS 1e-4f
#endif

/* Radians: the least sweep drawn as a full ring, whatever the allowance for
 * large angles: that allowance grows with the angle, and would reach a full
 * turn around 2.6e7 rad, where a short arc would read as a ring.
 */
#ifndef IUI_RASTER_ARC_FULL_MIN
#define IUI_RASTER_ARC_FULL_MIN 6.f
#endif

/* Draw arc using SDF for perfect AA. Combines radial distance check with
 * angular bounds check.
 */
static inline void iui_raster_arc(iui_raster_ctx_t *r,
                                  float cx,
                                  float cy,
                                  float radius,
                                  float start_angle,
                                  float end_angle,
                                  float width,
                                  uint32_t color)
{
    if (radius <= 0.0f || width <= 0.0f || !isfinite(start_angle) ||
        !isfinite(end_angle))
        return;

    /* A sweep of a full turn or more is a complete ring; it has no caps. A
     * sweep short by under IUI_RASTER_ARC_FULL_EPS counts too: "start + 2*PI"
     * rounds in float and must not leave a sliver-wide gap.
     */
    float sweep = end_angle - start_angle;
    if (sweep >= IUI_RASTER_ARC_FULL_MIN &&
        sweep >= (float) IUI_PORT_PI * 2.0f - IUI_RASTER_ARC_FULL_EPS -
                     fabsf(end_angle) * 2.4e-7f) {
        iui_raster_circle_stroke(r, cx, cy, radius, width, color);
        return;
    }

    /* Reduce once so the caps use the same angles as the stroke test; sinf/cosf
     * of a huge raw angle would put the caps elsewhere.
     */
    start_angle = iui_normalize_angle(start_angle);
    end_angle = iui_normalize_angle(end_angle);

    float half_w = width * 0.5f;
    if (half_w < IUI_RASTER_MIN_STROKE_WIDTH * 0.5f)
        half_w = IUI_RASTER_MIN_STROKE_WIDTH * 0.5f;

    float outer_r = radius + half_w + 1.0f;

    /* Bounding box, clipped to framebuffer */
    int min_x, max_x, min_y, max_y;
    if (!iui_raster_span(cx - outer_r, cx + outer_r, r->clip_min_x,
                         r->clip_max_x, &min_x, &max_x) ||
        !iui_raster_span(cy - outer_r, cy + outer_r, r->clip_min_y,
                         r->clip_max_y, &min_y, &max_y))
        return;

    /* Precompute arc endpoint positions for cap rendering */
    float start_x = cx + cosf(start_angle) * radius;
    float start_y = cy + sinf(start_angle) * radius;
    float end_x = cx + cosf(end_angle) * radius;
    float end_y = cy + sinf(end_angle) * radius;

    for (int py = min_y; py < max_y; py++) {
        float fy = (float) py + 0.5f - cy;
        float fy2 = fy * fy;

        for (int px = min_x; px < max_x; px++) {
            float fx = (float) px + 0.5f - cx;
            float dist_to_center = sqrtf(fx * fx + fy2);

            /* Skip if too far from the arc radius */
            if (dist_to_center < radius - half_w - 1.0f ||
                dist_to_center > radius + half_w + 1.0f)
                continue;

            /* Calculate angle of this pixel relative to center */
            float pixel_angle = atan2f(fy, fx);

            /* Check if within arc angular range atan2f returns [-pi, pi]: one
             * add normalizes it
             */
            if (pixel_angle < 0.0f)
                pixel_angle += (float) IUI_PORT_PI * 2.0f;
            int in_arc =
                iui_angle_in_arc_norm(pixel_angle, start_angle, end_angle);

            float dist;
            if (in_arc) {
                /* Inside arc angular range - use radial distance */
                dist = fabsf(dist_to_center - radius);
            } else {
                /* Outside arc - compute distance to nearest endpoint (cap) */
                float dx_start = (float) px + 0.5f - start_x;
                float dy_start = (float) py + 0.5f - start_y;
                float dist_start =
                    sqrtf(dx_start * dx_start + dy_start * dy_start);

                float dx_end = (float) px + 0.5f - end_x;
                float dy_end = (float) py + 0.5f - end_y;
                float dist_end = sqrtf(dx_end * dx_end + dy_end * dy_end);

                dist = fminf(dist_start, dist_end);
            }

            iui_raster_pixel_aa(r, px, py, color,
                                iui_raster_sdf_coverage(dist - half_w));
        }
    }
}

/* Clear framebuffer to a solid color */
static inline void iui_raster_clear(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_fill_rows(r, 0, r->width, r->band_y0, iui_raster_band_end(r),
                         color, 255);
}

/* Vector Path State and Bezier Tessellation */

/* Vector path state container - embed in port context structure */
typedef struct {
    float points_x[IUI_PORT_MAX_PATH_POINTS];
    float points_y[IUI_PORT_MAX_PATH_POINTS];
    int count;
    float pen_x, pen_y;
    bool overflowed; /* a point was dropped; see iui_path_take_overflow() */
} iui_path_state_t;

/* Clear the path and its overflow flag; use it on fresh storage */
static inline void iui_path_init(iui_path_state_t *p)
{
    p->count = 0;
    p->pen_x = 0.0f;
    p->pen_y = 0.0f;
    p->overflowed = false;
}

/* Start a new path. The overflow flag survives a reset: a stroke resets the
 * path before the core polls it with iui_path_take_overflow().
 */
static inline void iui_path_reset(iui_path_state_t *p)
{
    p->count = 0;
    p->pen_x = 0.0f;
    p->pen_y = 0.0f;
}

/* Append a point, or flag an overflow when the buffer is full */
static inline void iui_path_push(iui_path_state_t *p, float x, float y)
{
    if (p->count >= IUI_PORT_MAX_PATH_POINTS) {
        p->overflowed = true;
        return;
    }
    p->points_x[p->count] = x;
    p->points_y[p->count] = y;
    p->count++;
}

/* Returns whether a point was dropped since the last call, and clears the flag.
 * Ports wire it to iui_vector_t.path_overflowed.
 */
static inline bool iui_path_take_overflow(iui_path_state_t *p)
{
    bool overflowed = p->overflowed;
    p->overflowed = false;
    return overflowed;
}

/* Move pen to position, starting a new subpath */
static inline void iui_path_move_to(iui_path_state_t *p, float x, float y)
{
    p->pen_x = x;
    p->pen_y = y;
    p->count = 0;
    iui_path_push(p, x, y);
}

/* Add line segment to current position */
static inline void iui_path_line_to(iui_path_state_t *p, float x, float y)
{
    p->pen_x = x;
    p->pen_y = y;
    iui_path_push(p, x, y);
}

/* Segments that flatten the cubic Bezier p0..p3 to within
 * IUI_FLATTEN_TOLERANCE: a polyline of n equal parameter steps stays within
 * 3/4 * M / n^2 of the curve, M being the larger second difference of the
 * control points (M = 0, so n = 1, for a straight curve with evenly spaced
 * control points). Capped at IUI_FLATTEN_MAX_SEGMENTS and at @a room points of
 * the path buffer, and at least 1; a curve with a NaN control point gives 1, an
 * infinite one the cap.
 */
static inline int iui_path_curve_segments(float p0x,
                                          float p0y,
                                          float p1x,
                                          float p1y,
                                          float p2x,
                                          float p2y,
                                          float p3x,
                                          float p3y,
                                          int room)
{
    float ax = (p0x - p1x) + (p2x - p1x), ay = (p0y - p1y) + (p2y - p1y);
    float bx = (p1x - p2x) + (p3x - p2x), by = (p1y - p2y) + (p3y - p2y);
    float a2 = ax * ax + ay * ay, b2 = bx * bx + by * by;
    if (!(a2 == a2) || !(b2 == b2))
        return 1; /* NaN */
    float n =
        ceilf(sqrtf(0.75f * sqrtf(a2 > b2 ? a2 : b2) / IUI_FLATTEN_TOLERANCE));
    int cap = room < IUI_FLATTEN_MAX_SEGMENTS ? room : IUI_FLATTEN_MAX_SEGMENTS;
    if (cap < 1)
        cap = 1;
    if (!(n >= 1.0f))
        return 1;
    return n >= (float) cap ? cap : (int) n;
}

/* Add the cubic Bezier from the pen through the control points (x1, y1) and
 * (x2, y2) to (x3, y3), in the units of the path
 */
static inline void iui_path_curve_to(iui_path_state_t *p,
                                     float x1,
                                     float y1,
                                     float x2,
                                     float y2,
                                     float x3,
                                     float y3)
{
    float p0x = p->pen_x, p0y = p->pen_y;
    float p1x = x1, p1y = y1;
    float p2x = x2, p2y = y2;
    float p3x = x3, p3y = y3;

    int segments =
        iui_path_curve_segments(p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y,
                                IUI_PORT_MAX_PATH_POINTS - p->count);
    float inv_seg = 1.0f / (float) segments;

    for (int i = 1; i < segments; i++) {
        float t = (float) i * inv_seg;
        float t2 = t * t;
        float t3 = t2 * t;
        float mt = 1.0f - t;
        float mt2 = mt * mt;
        float mt3 = mt2 * mt;

        /* Cubic Bezier formula: B(t) = (1-t)³P0 + 3(1-t)²tP1 + 3(1-t)t²P2 +
         * t³P3
         */
        float px =
            mt3 * p0x + 3.0f * mt2 * t * p1x + 3.0f * mt * t2 * p2x + t3 * p3x;
        float py =
            mt3 * p0y + 3.0f * mt2 * t * p1y + 3.0f * mt * t2 * p2y + t3 * p3y;

        iui_path_push(p, px, py);
    }
    /* The last point is the end point, whatever t rounds to */
    iui_path_push(p, p3x, p3y);

    p->pen_x = p3x;
    p->pen_y = p3y;
}

/* Scaled versions for HiDPI: the points are stored in physical pixels */

static inline void iui_path_move_to_scaled(iui_path_state_t *p,
                                           float x,
                                           float y,
                                           float scale)
{
    iui_path_move_to(p, x * scale, y * scale);
}

static inline void iui_path_line_to_scaled(iui_path_state_t *p,
                                           float x,
                                           float y,
                                           float scale)
{
    iui_path_line_to(p, x * scale, y * scale);
}

static inline void iui_path_curve_to_scaled(iui_path_state_t *p,
                                            float x1,
                                            float y1,
                                            float x2,
                                            float y2,
                                            float x3,
                                            float y3,
                                            float scale)
{
    /* The pen is already in scaled coordinates from the previous
     * move/line/curve
     */
    iui_path_curve_to(p, x1 * scale, y1 * scale, x2 * scale, y2 * scale,
                      x3 * scale, y3 * scale);
}

/* Stroke path with round caps: each segment is a capsule (see the anti-aliasing
 * rule in the header comment), which also rounds the joins
 */
static inline void iui_raster_path_stroke(iui_raster_ctx_t *r,
                                          iui_path_state_t *p,
                                          float width,
                                          uint32_t color)
{
    if (p->count < 2)
        return;

    if (!(width >= IUI_RASTER_MIN_STROKE_WIDTH))
        width = IUI_RASTER_MIN_STROKE_WIDTH;

    float radius = width * 0.5f;

    for (int i = 0; i < p->count - 1; i++) {
        float x0 = p->points_x[i], y0 = p->points_y[i];
        float x1 = p->points_x[i + 1], y1 = p->points_y[i + 1];

        /* Skip degenerate segments */
        float dx = x1 - x0, dy = y1 - y0;
        if (dx * dx + dy * dy < 0.001f * 0.001f)
            continue;

        iui_raster_capsule(r, x0, y0, x1, y1, radius, color);
    }
}

/* Segments of a path fill taken together (see iui_raster_path_fill()) */
#define IUI_RASTER_FILL_CHUNK 32

/* Take the @a held segments @a hit of the closed path into the squared distance
 * @a best and the winding number @a winding of the @a len pixel centers of row
 * center @a fy from column @a run on
 */
static inline void iui_raster_fill_segments(const iui_path_state_t *p,
                                            const int *hit,
                                            int held,
                                            int run,
                                            float fy,
                                            int len,
                                            float *best,
                                            int *winding)
{
    int n = p->count;
    for (int s = 0; s < held; s++) {
        int i = hit[s], j = i + 1 < n ? i + 1 : 0;
        float ax = p->points_x[i], ay = p->points_y[i];
        float ex = p->points_x[j] - ax, ey = p->points_y[j] - ay;
        float wy = fy - ay, len2 = ex * ex + ey * ey;
        float inv = len2 > 0.000001f ? 1.f / len2 : 0.f, row = wy * ey;
        bool up = ay <= fy, down = p->points_y[j] <= fy;
        for (int k = 0; k < len; k++) {
            float wx = (float) (run + k) + 0.5f - ax;
            float t = (wx * ex + row) * inv;
            t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
            float dx = wx - t * ex, dy = wy - t * ey, d2 = dx * dx + dy * dy;
            best[k] = d2 < best[k] ? d2 : best[k];

            /* The crossings of the ray to the right of the center, up (+1) and
             * down (-1)
             */
            float side = ex * wy - ey * wx;
            if (up && !down && side > 0.f)
                winding[k]++;
            else if (!up && down && side < 0.f)
                winding[k]--;
        }
    }
}

/* Fill the contour of the path, closed by a line from its last point to its
 * first: a pixel is inside when the winding number of the contour about its
 * center is not zero, and its coverage comes from the center's signed distance
 * to the boundary (the anti-aliasing rule of the header comment). The distance
 * is that of the nearest segment, so a curve that was flattened keeps the same
 * edge at every angle. A path is one contour: a move starts it again. A contour
 * that crosses itself is filled where its winding is not zero, but the edges
 * between its regions of winding 1 and 2 ramp like the outer ones.
 */
static inline void iui_raster_path_fill(iui_raster_ctx_t *r,
                                        const iui_path_state_t *p,
                                        uint32_t color)
{
    int n = p->count;
    if (n < 3)
        return;

    float lo_x = p->points_x[0], hi_x = lo_x, lo_y = p->points_y[0],
          hi_y = lo_y;
    for (int i = 0; i < n; i++) {
        float x = p->points_x[i], y = p->points_y[i];
        if (!(fabsf(x) < IUI_RASTER_COORD_LIMIT) ||
            !(fabsf(y) < IUI_RASTER_COORD_LIMIT))
            return; /* a NaN or a point the rasterizer cannot place */
        lo_x = fminf(lo_x, x), hi_x = fmaxf(hi_x, x);
        lo_y = fminf(lo_y, y), hi_y = fmaxf(hi_y, y);
    }

    /* The ramp of an edge reaches half a pixel out of the contour */
    int min_x, max_x, min_y, max_y;
    if (!iui_raster_span(lo_x - 0.5f, hi_x + 0.5f, r->clip_min_x, r->clip_max_x,
                         &min_x, &max_x) ||
        !iui_raster_span(lo_y - 0.5f, hi_y + 0.5f, r->clip_min_y, r->clip_max_y,
                         &min_y, &max_y))
        return;

    for (int py = min_y; py < max_y; py++) {
        float fy = (float) py + 0.5f;
        for (int run = min_x; run < max_x;) {
            int len = max_x - run < IUI_RASTER_SPAN_RUN ? max_x - run
                                                        : IUI_RASTER_SPAN_RUN;
            float best[IUI_RASTER_SPAN_RUN];
            int winding[IUI_RASTER_SPAN_RUN];
            for (int k = 0; k < len; k++)
                best[k] = INFINITY, winding[k] = 0;

            /* The segments that reach the row, a few at a time: the stack holds
             * no more than a chunk, however many points a path can have
             */
            int hit[IUI_RASTER_FILL_CHUNK], held = 0;
            for (int i = 0; i < n; i++) {
                float ya = p->points_y[i];
                float yb = p->points_y[i + 1 < n ? i + 1 : 0];
                if (fminf(ya, yb) - 0.5f <= fy && fy <= fmaxf(ya, yb) + 0.5f)
                    hit[held++] = i;
                if (held == IUI_RASTER_FILL_CHUNK || (i + 1 == n && held)) {
                    iui_raster_fill_segments(p, hit, held, run, fy, len, best,
                                             winding);
                    held = 0;
                }
            }

            uint8_t cov[IUI_RASTER_SPAN_RUN];
            uint64_t drawn = 0;
            for (int k = 0; k < len; k++) {
                /* Beyond half a pixel of the boundary only the side matters,
                 * which saves the square root
                 */
                float d = best[k] >= 0.25f ? 1.f : sqrtf(best[k]);
                cov[k] = iui_raster_sdf_cov_u8(winding[k] ? -d : d);
                drawn += cov[k] != 0;
            }
            if (drawn)
                iui_span_blend_coverage(r, iui_raster_px_ptr(r, run, py), len,
                                        color, cov);
            r->pixels_drawn += drawn;
            run += len;
        }
    }
}

/* Framebuffer Surface for Presenting Ports
 *
 * A surface is a plain framebuffer in physical pixels, ARGB32 by default or
 * RGB565, whose rows start IUI_PORT_ROW_ALIGN bytes apart at the least: a row
 * can be padded, so an upload must use iui_sw_surface_pitch(), the stride of
 * its raster, and iui_sw_surface_format(), never width times pixel size. The
 * renderer and vector callbacks take logical coordinates and scale them by the
 * HiDPI factor, so a port only uploads the pixels (SDL_UpdateTexture,
 * putImageData).
 */
#ifndef IUI_PORT_ROW_ALIGN
#define IUI_PORT_ROW_ALIGN 4u
#endif

typedef struct {
    void *pixels;      /* height rows of iui_sw_surface_pitch() bytes (a band
                        * surface: only the rows of one band)
                        */
    int width, height; /* physical pixels */
    float scale;       /* physical over logical pixels */
    iui_pixel_format_t format;
    iui_raster_ctx_t raster;
    iui_path_state_t path; /* in physical pixels */
} iui_sw_surface_t;

/* Bytes between the starts of two rows of pixels */
static inline int iui_sw_surface_pitch(const iui_sw_surface_t *s)
{
    return s->pixels ? (int) s->raster.stride_bytes : 0;
}

/* Format of the pixels; ARGB8888 while the surface has none */
static inline iui_pixel_format_t iui_sw_surface_format(
    const iui_sw_surface_t *s)
{
    return s->pixels ? s->format : IUI_PIXEL_ARGB8888;
}

/* Give the surface a size in physical pixels, a scale and a pixel format; a new
 * size or format drops the pixels. With @a rows below @a h only @a rows rows of
 * pixels are kept and the surface draws one band of them at a time, see
 * iui_sw_surface_set_band(); iui_sw_surface_resize_format() keeps all @a h. The
 * band is reset to the first one.
 *
 * Returns false, leaving the surface as it was, when @a w, @a h or @a rows is
 * not positive, @a rows is above @a h or the buffer cannot be allocated.
 */
static inline bool iui_sw_surface_resize_band_format(iui_sw_surface_t *s,
                                                     int w,
                                                     int h,
                                                     int rows,
                                                     float scale,
                                                     iui_pixel_format_t format)
{
    size_t px = iui_pixel_bytes(format);
    size_t align = IUI_PORT_ROW_ALIGN > px ? IUI_PORT_ROW_ALIGN : px;
    if (w <= 0 || h <= 0 || rows <= 0 || rows > h ||
        (size_t) w > (SIZE_MAX - align) / px)
        return false;
    size_t stride = ((size_t) w * px + align - 1) / align * align;
    if (stride % px) /* an alignment that is no multiple of a pixel */
        stride += px - stride % px;
    if (stride > (size_t) INT_MAX ||
        !iui_raster_layout_valid_format(w, rows, stride, format))
        return false;
    if (!s->pixels || w != s->width || h != s->height || format != s->format ||
        rows != s->raster.rows) {
        void *pixels = calloc(1, iui_raster_buffer_bytes(rows, stride));
        if (!pixels)
            return false;
        free(s->pixels);
        s->pixels = pixels;
        s->width = w;
        s->height = h;
        s->format = format;
        iui_raster_setup_band_format(&s->raster, s->pixels, w, h, rows, stride,
                                     format);
    } else {
        iui_raster_ctx_set_band(&s->raster, 0, rows); /* the first band again */
    }
    s->scale = scale > 0.f ? scale : 1.f;
    iui_path_reset(&s->path);
    return true;
}

static inline bool iui_sw_surface_resize_format(iui_sw_surface_t *s,
                                                int w,
                                                int h,
                                                float scale,
                                                iui_pixel_format_t format)
{
    return iui_sw_surface_resize_band_format(s, w, h, h, scale, format);
}

/* Draw the physical rows [@a y0, @a y0 + @a rows) next; see
 * iui_raster_ctx_set_band(). False leaves the band as it was.
 */
static inline bool iui_sw_surface_set_band(iui_sw_surface_t *s,
                                           int y0,
                                           int rows)
{
    if (!s->pixels || !iui_raster_ctx_set_band(&s->raster, y0, rows))
        return false;
    iui_path_reset(&s->path);
    return true;
}

/* iui_sw_surface_resize_format() for ARGB8888 pixels */
static inline bool iui_sw_surface_resize(iui_sw_surface_t *s,
                                         int w,
                                         int h,
                                         float scale)
{
    return iui_sw_surface_resize_format(s, w, h, scale, IUI_PIXEL_ARGB8888);
}

static inline void iui_sw_surface_free(iui_sw_surface_t *s)
{
    free(s->pixels);
    s->pixels = NULL;
    s->width = s->height = 0;
}

/* Start a frame: full clip, no pending path, cleared to @a color */
static inline void iui_sw_surface_begin(iui_sw_surface_t *s, uint32_t color)
{
    if (!s->pixels)
        return;
    iui_raster_reset_clip(&s->raster);
    iui_path_reset(&s->path);
    iui_raster_clear(&s->raster, color);
}

static inline void iui_sw_draw_box(iui_rect_t rect,
                                   float radius,
                                   uint32_t color,
                                   void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (!s->pixels)
        return;
    iui_raster_rounded_rect(&s->raster, rect.x * s->scale, rect.y * s->scale,
                            rect.width * s->scale, rect.height * s->scale,
                            radius * s->scale, color);
}

static inline void iui_sw_set_clip_rect(uint16_t min_x,
                                        uint16_t min_y,
                                        uint16_t max_x,
                                        uint16_t max_y,
                                        void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (!s->pixels)
        return;
    if (min_x == 0 && min_y == 0 && max_x == UINT16_MAX &&
        max_y == UINT16_MAX) {
        iui_raster_reset_clip(&s->raster);
        return;
    }
    /* Limited to the framebuffer before the conversion to int */
    float fw = (float) s->width, fh = (float) s->height;
    iui_raster_set_clip(&s->raster,
                        (int) floorf(fminf((float) min_x * s->scale, fw)),
                        (int) floorf(fminf((float) min_y * s->scale, fh)),
                        (int) ceilf(fminf((float) max_x * s->scale, fw)),
                        (int) ceilf(fminf((float) max_y * s->scale, fh)));
}

static inline void iui_sw_draw_line(float x0,
                                    float y0,
                                    float x1,
                                    float y1,
                                    float width,
                                    uint32_t color,
                                    void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (!s->pixels)
        return;
    iui_raster_line(&s->raster, x0 * s->scale, y0 * s->scale, x1 * s->scale,
                    y1 * s->scale, width * s->scale, color);
}

static inline void iui_sw_draw_circle(float cx,
                                      float cy,
                                      float radius,
                                      uint32_t fill_color,
                                      uint32_t stroke_color,
                                      float stroke_width,
                                      void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (!s->pixels)
        return;
    if (fill_color != 0)
        iui_raster_circle_fill(&s->raster, cx * s->scale, cy * s->scale,
                               radius * s->scale, fill_color);
    if (stroke_color != 0 && stroke_width > 0.f)
        iui_raster_circle_stroke(&s->raster, cx * s->scale, cy * s->scale,
                                 radius * s->scale, stroke_width * s->scale,
                                 stroke_color);
}

static inline void iui_sw_draw_arc(float cx,
                                   float cy,
                                   float radius,
                                   float start_angle,
                                   float end_angle,
                                   float width,
                                   uint32_t color,
                                   void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (!s->pixels)
        return;
    iui_raster_arc(&s->raster, cx * s->scale, cy * s->scale, radius * s->scale,
                   start_angle, end_angle, width * s->scale, color);
}

static inline void iui_sw_path_move(float x, float y, void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    iui_path_move_to_scaled(&s->path, x, y, s->scale);
}

static inline void iui_sw_path_line(float x, float y, void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    iui_path_line_to_scaled(&s->path, x, y, s->scale);
}

static inline void iui_sw_path_curve(float x1,
                                     float y1,
                                     float x2,
                                     float y2,
                                     float x3,
                                     float y3,
                                     void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    iui_path_curve_to_scaled(&s->path, x1, y1, x2, y2, x3, y3, s->scale);
}

static inline void iui_sw_path_stroke(float width, uint32_t color, void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (s->pixels)
        iui_raster_path_stroke(&s->raster, &s->path, width * s->scale, color);
    iui_path_reset(&s->path);
}

static inline void iui_sw_path_fill(uint32_t color, void *user)
{
    iui_sw_surface_t *s = (iui_sw_surface_t *) user;
    if (s->pixels)
        iui_raster_path_fill(&s->raster, &s->path, color);
    iui_path_reset(&s->path);
}

static inline bool iui_sw_path_overflowed(void *user)
{
    return iui_path_take_overflow(&((iui_sw_surface_t *) user)->path);
}

/* Whether iui_sw_surface_bind() sets path_fill. The only user in the library is
 * the loading indicator's contour morph, so a build that configures it away
 * (CONFIG_FEATURE_LOADING_CONTOURS off) links no fill: binding refers to it, so
 * it would be linked though never called, about 0.8 KB in the Cortex-M4 replay
 * image. A port may define it. Include iui_config.h first, so the build's
 * choice is seen.
 */
#ifndef IUI_PORT_PATH_FILL
#if defined(CONFIG_CONFIGURED) && !defined(CONFIG_FEATURE_LOADING_CONTOURS)
#define IUI_PORT_PATH_FILL 0
#else
#define IUI_PORT_PATH_FILL 1
#endif
#endif

/* Fill in the callbacks that draw on @a s; the text callbacks stay NULL, so the
 * vector font is used
 */
static inline void iui_sw_surface_bind(iui_sw_surface_t *s,
                                       iui_renderer_t *render_ops,
                                       iui_vector_t *vector_ops)
{
    render_ops->draw_box = iui_sw_draw_box;
    render_ops->draw_text = NULL;
    render_ops->text_width = NULL;
    render_ops->set_clip_rect = iui_sw_set_clip_rect;
    render_ops->draw_line = iui_sw_draw_line;
    render_ops->draw_circle = iui_sw_draw_circle;
    render_ops->draw_arc = iui_sw_draw_arc;
    render_ops->user = s;

    vector_ops->path_move = iui_sw_path_move;
    vector_ops->path_line = iui_sw_path_line;
    vector_ops->path_curve = iui_sw_path_curve;
    vector_ops->path_stroke = iui_sw_path_stroke;
#if IUI_PORT_PATH_FILL
    vector_ops->path_fill = iui_sw_path_fill;
#else
    vector_ops->path_fill = NULL;
#endif
    vector_ops->path_overflowed = iui_sw_path_overflowed;
}

#ifdef __cplusplus
}
#endif

#endif /* IUI_PORT_SW_H */
