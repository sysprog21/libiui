/*
 * Span operations
 *
 * A span table (iui_span_ops_t) is checked against the scalar reference on
 * random spans: unaligned starts, lengths 0 to 33 and every alpha, byte for
 * byte, with guard pixels around the span. The scalar table passes by
 * construction; a table that works on groups of pixels passes too, and a table
 * that is wrong is caught. The primitives of the rasterizer must reach the
 * table of the context, and draw the same pixels as without it.
 */

#include "common.h"
#include "port-sw.h"

#define SPAN_MAX 66 /* past 64, the run of a capsule */
#define SPAN_GUARD 4
#define SPAN_SLACK 4 /* start offsets 0..3 pixels */
#define SPAN_BUF (SPAN_GUARD + SPAN_SLACK + SPAN_MAX + SPAN_GUARD)

/* Pixels of either format, typed for both */
typedef union {
    uint32_t u32[SPAN_BUF];
    uint16_t u16[SPAN_BUF];
    uint8_t b[SPAN_BUF * 4];
} span_buf_t;

static uint32_t span_rng = 1;

static uint32_t span_rand(void)
{
    span_rng ^= span_rng << 13;
    span_rng ^= span_rng >> 17;
    span_rng ^= span_rng << 5;
    return span_rng;
}

/* A destination pixel: random, and translucent often enough to matter */
static void span_fill_random(span_buf_t *buf, iui_pixel_format_t format)
{
    size_t bytes = SPAN_BUF * iui_pixel_bytes(format);
    uint8_t *b = buf->b;
    memset(buf, 0, sizeof(*buf));
    for (size_t i = 0; i < bytes; i++)
        b[i] = (uint8_t) span_rand();
}

/* One op of the three: 0 fill_opaque, 1 fill_alpha, 2 blend_coverage. Runs it
 * from @a ops on a copy of @a seed, and the scalar one on another, and returns
 * whether the two buffers, guards included, are equal.
 */
static bool span_same(const iui_span_ops_t *ops,
                      iui_pixel_format_t format,
                      int op,
                      const span_buf_t *seed,
                      int off,
                      int n,
                      uint32_t color,
                      uint8_t alpha,
                      const uint8_t *cov)
{
    size_t px = iui_pixel_bytes(format), bytes = SPAN_BUF * px;
    span_buf_t got = *seed, want = *seed;
    uint8_t *g = got.b + (SPAN_GUARD + off) * px;
    uint8_t *w = want.b + (SPAN_GUARD + off) * px;
    const iui_span_ops_t *ref = iui_span_ops_scalar(format);

    /* A NULL entry is the scalar function */
    if (op == 0) {
        (ops->fill_opaque ? ops->fill_opaque : ref->fill_opaque)(g, n, color);
        ref->fill_opaque(w, n, color);
    } else if (op == 1) {
        (ops->fill_alpha ? ops->fill_alpha : ref->fill_alpha)(g, n, color,
                                                              alpha);
        ref->fill_alpha(w, n, color, alpha);
    } else {
        (ops->blend_coverage ? ops->blend_coverage : ref->blend_coverage)(
            g, n, color, cov);
        ref->blend_coverage(w, n, color, cov);
    }
    return memcmp(got.b, want.b, bytes) == 0;
}

/* Number of random spans on which @a ops differs from the scalar table */
static int span_mismatches(const iui_span_ops_t *ops, iui_pixel_format_t format)
{
    int bad = 0;
    for (int round = 0; round < 6; round++) {
        span_buf_t seed;
        span_fill_random(&seed, format);
        for (int n = 0; n <= SPAN_MAX; n++) {
            if (n > 33 && n < 64)
                continue; /* 0..33, then the run of a capsule and its edges */
            int off = (int) (span_rand() % SPAN_SLACK);
            uint8_t cov[SPAN_MAX];
            for (int i = 0; i < SPAN_MAX; i++)
                cov[i] =
                    (uint8_t) (span_rand() % 5 == 0 ? (span_rand() & 1) * 255
                                                    : span_rand());
            uint32_t color = span_rand();
            bad += !span_same(ops, format, 0, &seed, off, n, color, 0, NULL);
            /* Every alpha, each on its own span */
            for (int a = 0; a < 256; a++)
                bad += !span_same(ops, format, 1, &seed, off, n, color,
                                  (uint8_t) a, NULL);
            /* The alpha of the color is the scale of the coverage */
            for (int a = 0; a < 256; a += 5) {
                uint32_t c = (color & 0x00FFFFFFu) | ((uint32_t) a << 24);
                bad += !span_same(ops, format, 2, &seed, off, n, c, 0, cov);
            }
        }
    }
    return bad;
}

/* A table that handles four pixels per step and the rest singly, as a vector
 * port does; it reaches the scalar functions for every pixel
 */
static void group_fill_opaque(void *restrict dst, int n, uint32_t color)
{
    /* One format per table: ARGB8888 */
    uint32_t *d = (uint32_t *) dst;
    int i = 0;
    for (; i + 4 <= n; i += 4)
        iui_span_fill_opaque_argb8888(d + i, 4, color);
    iui_span_fill_opaque_argb8888(d + i, n - i, color);
}

static void group_blend_coverage(void *restrict dst,
                                 int n,
                                 uint32_t color,
                                 const uint8_t *restrict cov)
{
    uint32_t *d = (uint32_t *) dst;
    int i = 0;
    for (; i + 8 <= n; i += 8)
        iui_span_blend_coverage_argb8888(d + i, 8, color, cov + i);
    iui_span_blend_coverage_argb8888(d + i, n - i, color, cov + i);
}

/* Wrong on purpose: the last pixel of a run longer than 16 is skipped */
static void wrong_fill_alpha(void *restrict dst,
                             int n,
                             uint32_t color,
                             uint8_t alpha)
{
    iui_span_fill_alpha_argb8888(dst, n > 16 ? n - 1 : n, color, alpha);
}

/* Wrong on purpose: the coverage is ignored */
static void wrong_blend_coverage(void *restrict dst,
                                 int n,
                                 uint32_t color,
                                 const uint8_t *restrict cov)
{
    (void) cov;
    iui_span_fill_alpha_argb8888(dst, n, color, iui_color_alpha(color));
}

/* Wrong on purpose: writes one pixel past the run (a guard pixel) */
static void wrong_fill_opaque(void *restrict dst, int n, uint32_t color)
{
    iui_span_fill_opaque_argb8888(dst, n + 1, color);
}

static void test_span_scalar_conforms(void)
{
    TEST(span_scalar_conforms);
    ASSERT_EQ(span_mismatches(iui_span_ops_scalar(IUI_PIXEL_ARGB8888),
                              IUI_PIXEL_ARGB8888),
              0);
    ASSERT_EQ(span_mismatches(iui_span_ops_scalar(IUI_PIXEL_RGB565),
                              IUI_PIXEL_RGB565),
              0);
    PASS();
}

static void test_span_grouped_conforms(void)
{
    TEST(span_grouped_conforms);
    /* fill_alpha is NULL: the scalar function */
    iui_span_ops_t ops = {group_fill_opaque, NULL, group_blend_coverage};
    ASSERT_EQ(span_mismatches(&ops, IUI_PIXEL_ARGB8888), 0);
    PASS();
}

static void test_span_wrong_tables_fail(void)
{
    TEST(span_wrong_tables_fail);
    const iui_span_ops_t *ref = iui_span_ops_scalar(IUI_PIXEL_ARGB8888);

    iui_span_ops_t alpha = *ref;
    alpha.fill_alpha = wrong_fill_alpha;
    ASSERT_TRUE(span_mismatches(&alpha, IUI_PIXEL_ARGB8888) > 0);

    iui_span_ops_t cov = *ref;
    cov.blend_coverage = wrong_blend_coverage;
    ASSERT_TRUE(span_mismatches(&cov, IUI_PIXEL_ARGB8888) > 0);

    iui_span_ops_t over = *ref;
    over.fill_opaque = wrong_fill_opaque;
    ASSERT_TRUE(span_mismatches(&over, IUI_PIXEL_ARGB8888) > 0);
    PASS();
}

static void test_span_coverage_extremes(void)
{
    TEST(span_coverage_extremes);
    for (int f = 0; f < 2; f++) {
        iui_pixel_format_t format = f ? IUI_PIXEL_RGB565 : IUI_PIXEL_ARGB8888;
        const iui_span_ops_t *ops = iui_span_ops_scalar(format);
        size_t px = iui_pixel_bytes(format);
        span_buf_t seed, a, b;
        uint8_t cov[SPAN_MAX];
        span_fill_random(&seed, format);

        /* Coverage 0 leaves the span alone */
        memset(cov, 0, sizeof(cov));
        a = seed;
        ops->blend_coverage(a.b, SPAN_MAX, 0xC0336699u, cov);
        ASSERT_TRUE(memcmp(a.b, seed.b, SPAN_MAX * px) == 0);

        /* Coverage 255 is fill_alpha with the alpha of the color */
        memset(cov, 255, sizeof(cov));
        a = b = seed;
        ops->blend_coverage(a.b, SPAN_MAX, 0xC0336699u, cov);
        ops->fill_alpha(b.b, SPAN_MAX, 0xC0336699u, 0xC0);
        ASSERT_TRUE(memcmp(a.b, b.b, SPAN_MAX * px) == 0);
    }
    PASS();
}

static void test_span_head(void)
{
    TEST(span_head);
    uint32_t buf[8];
    /* The first 16-byte boundary of the buffer, and 4-byte pixels */
    uint32_t *base = buf;
    while ((uintptr_t) base % 16)
        base++;
    for (int k = 0; k < 4; k++) {
        int want = (4 - k) % 4;
        ASSERT_EQ(iui_span_head(base + k, 16, 4, 9), want);
        /* A short run is all head */
        ASSERT_EQ(iui_span_head(base + k, 16, 4, 1), want > 1 ? 1 : want);
        ASSERT_EQ(iui_span_head(base + k, 16, 4, 0), 0);
    }
    /* 2-byte pixels: RGB565 */
    ASSERT_EQ(iui_span_head((uint8_t *) base + 6, 16, 2, 20), 5);
    PASS();
}

/* Counts the calls of the ops table the context uses */
static int calls_opaque, calls_alpha, calls_cov;

static void count_fill_opaque(void *restrict dst, int n, uint32_t color)
{
    calls_opaque++;
    iui_span_fill_opaque_argb8888(dst, n, color);
}

static void count_fill_alpha(void *restrict dst,
                             int n,
                             uint32_t color,
                             uint8_t alpha)
{
    calls_alpha++;
    iui_span_fill_alpha_argb8888(dst, n, color, alpha);
}

static void count_blend_coverage(void *restrict dst,
                                 int n,
                                 uint32_t color,
                                 const uint8_t *restrict cov)
{
    calls_cov++;
    iui_span_blend_coverage_argb8888(dst, n, color, cov);
}

static void count_fill_opaque16(void *restrict dst, int n, uint32_t color)
{
    calls_opaque++;
    iui_span_fill_opaque_rgb565(dst, n, color);
}

static void count_fill_alpha16(void *restrict dst,
                               int n,
                               uint32_t color,
                               uint8_t alpha)
{
    calls_alpha++;
    iui_span_fill_alpha_rgb565(dst, n, color, alpha);
}

static void count_blend_coverage16(void *restrict dst,
                                   int n,
                                   uint32_t color,
                                   const uint8_t *restrict cov)
{
    calls_cov++;
    iui_span_blend_coverage_rgb565(dst, n, color, cov);
}

#define SPAN_W 70
#define SPAN_H 9

static void span_draw(iui_raster_ctx_t *r)
{
    iui_raster_clear(r, 0xFF203040);
    iui_raster_hline(r, -3, SPAN_W + 3, 0, 0xFF112233);
    iui_raster_hline(r, 5, 66, 1, 0x80FF0000);
    iui_raster_fill_rect(r, 2, 2, 60, 3, 0x40FFFFFF);
    iui_raster_line(r, 2.5f, 6.0f, 67.5f, 7.5f, 2.0f, 0xFF00FF00);
    iui_raster_line(r, 2.5f, 8.0f, 67.5f, 5.5f, 3.0f, 0x80FFFF00);
}

static void test_span_ops_reached(void)
{
    TEST(span_ops_reached);
    static uint32_t plain[SPAN_W * SPAN_H], routed[SPAN_W * SPAN_H];
    iui_raster_ctx_t a, b;
    ASSERT_TRUE(iui_raster_setup(&a, plain, SPAN_W, SPAN_H, 0));
    ASSERT_TRUE(iui_raster_setup(&b, routed, SPAN_W, SPAN_H, 0));
    ASSERT_TRUE(a.span_ops == NULL);

    iui_span_ops_t ops = {count_fill_opaque, count_fill_alpha,
                          count_blend_coverage};
    b.span_ops = &ops;
    calls_opaque = calls_alpha = calls_cov = 0;
    span_draw(&a);
    span_draw(&b);

    /* Clear, opaque hline, translucent spans and the capsules all go there */
    ASSERT_TRUE(calls_opaque == 2);
    ASSERT_TRUE(calls_alpha >= 4);
    ASSERT_TRUE(calls_cov >= 4);
    ASSERT_TRUE(memcmp(plain, routed, sizeof(plain)) == 0);
    ASSERT_EQ(a.pixels_drawn, b.pixels_drawn);

    /* A NULL entry is the scalar function */
    iui_span_ops_t part = {NULL, count_fill_alpha, NULL};
    b.span_ops = &part;
    calls_alpha = 0;
    span_draw(&b);
    ASSERT_TRUE(calls_alpha >= 4);
    ASSERT_TRUE(memcmp(plain, routed, sizeof(plain)) == 0);

    /* The same for RGB565, whose table is its own */
    static uint16_t p16[SPAN_W * SPAN_H], r16[SPAN_W * SPAN_H];
    iui_raster_ctx_t c, d;
    ASSERT_TRUE(
        iui_raster_setup_format(&c, p16, SPAN_W, SPAN_H, 0, IUI_PIXEL_RGB565));
    ASSERT_TRUE(
        iui_raster_setup_format(&d, r16, SPAN_W, SPAN_H, 0, IUI_PIXEL_RGB565));
    iui_span_ops_t ops16 = {count_fill_opaque16, count_fill_alpha16,
                            count_blend_coverage16};
    d.span_ops = &ops16;
    calls_opaque = calls_alpha = calls_cov = 0;
    span_draw(&c);
    span_draw(&d);
    ASSERT_TRUE(calls_opaque == 2 && calls_alpha >= 4 && calls_cov >= 4);
    ASSERT_TRUE(memcmp(p16, r16, sizeof(p16)) == 0);
    PASS();
}

/* A capsule of an opaque color, drawn per pixel the way the distance field
 * defines it: the reference for the runs of blend_coverage
 */
static void test_span_capsule_exact(void)
{
    TEST(span_capsule_exact);
    static uint32_t fb[SPAN_W * SPAN_H], ref[SPAN_W * SPAN_H];
    iui_raster_ctx_t r;
    ASSERT_TRUE(iui_raster_setup(&r, fb, SPAN_W, SPAN_H, 0));
    iui_raster_clear(&r, 0xFF203040);
    iui_raster_line(&r, 2.5f, 3.0f, 67.5f, 6.5f, 2.5f, 0xFFE0A030);

    /* Segment from (2.5, 3) to (67.5, 6.5), radius 1.25 */
    float x0 = 2.5f, y0 = 3.0f, dx = 65.0f, dy = 3.5f, radius = 1.25f;
    float len2 = dx * dx + dy * dy;
    for (int y = 0; y < SPAN_H; y++) {
        for (int x = 0; x < SPAN_W; x++) {
            float fx = (float) x + 0.5f - x0, fy = (float) y + 0.5f - y0;
            float t = (fx * dx + fy * dy) / len2;
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            float ex = fx - t * dx, ey = fy - t * dy;
            float cov =
                iui_raster_sdf_coverage(sqrtf(ex * ex + ey * ey) - radius);
            ref[y * SPAN_W + x] = 0xFF203040;
            if (cov > 0.0f)
                ref[y * SPAN_W + x] = iui_blend_aa(0xFF203040, 0xFFE0A030, cov);
        }
    }

    /* The projection differs in the last bit from the incremental one, so allow
     * one step in a channel on the edge; the solid core is exact
     */
    int worst = 0, core = 0;
    for (int i = 0; i < SPAN_W * SPAN_H; i++) {
        for (int sh = 0; sh < 24; sh += 8) {
            int dlt =
                (int) ((fb[i] >> sh) & 0xFF) - (int) ((ref[i] >> sh) & 0xFF);
            worst = dlt < 0 ? (-dlt > worst ? -dlt : worst)
                            : (dlt > worst ? dlt : worst);
        }
        core += fb[i] == 0xFFE0A030u && ref[i] == 0xFFE0A030u;
    }
    ASSERT_TRUE(core > 30);
    ASSERT_TRUE(worst <= 2);
    PASS();
}

/* Rows that follow each other in memory are one call of the table; padded rows
 * and partial rows are one call each. The pixels are those of the row loop.
 */
static void test_span_rows_one_call(void)
{
    TEST(span_rows_one_call);
    static uint32_t fb[SPAN_W * SPAN_H], ref[SPAN_W * SPAN_H];
    iui_raster_ctx_t r;
    ASSERT_TRUE(iui_raster_setup(&r, fb, SPAN_W, SPAN_H, 0));
    iui_span_ops_t ops = {count_fill_opaque, count_fill_alpha,
                          count_blend_coverage};
    r.span_ops = &ops;

    calls_opaque = calls_alpha = calls_cov = 0;
    iui_raster_clear(&r, 0xFF203040);
    ASSERT_EQ(calls_opaque, 1);
    iui_raster_fill_rect(&r, -5, 2, SPAN_W + 9, 4, 0xFF102030);
    ASSERT_EQ(calls_opaque, 2);
    ASSERT_EQ(calls_alpha, 0);
    iui_raster_fill_rect(&r, -5, 0, SPAN_W + 9, SPAN_H + 3, 0x80102030);
    ASSERT_EQ(calls_alpha, 1);
    ASSERT_EQ(r.span_calls, (uint64_t) 4 + SPAN_H);
    ASSERT_EQ(r.pixels_drawn, (uint64_t) SPAN_W * (4 + SPAN_H));

    /* A partial row is one call per row */
    calls_opaque = 0;
    iui_raster_fill_rect(&r, 3, 1, SPAN_W - 6, 5, 0xFF102030);
    ASSERT_EQ(calls_opaque, 5);

    /* The same pixels as the rows one at a time */
    memcpy(ref, fb, sizeof(ref));
    iui_raster_ctx_t q;
    ASSERT_TRUE(iui_raster_setup(&q, fb, SPAN_W, SPAN_H, 0));
    iui_raster_clear(&q, 0xFF203040);
    for (int y = 2; y < 6; y++)
        iui_raster_hline(&q, -5, SPAN_W + 3, y, 0xFF102030);
    for (int y = 0; y < SPAN_H; y++)
        iui_raster_hline(&q, 0, SPAN_W - 1, y, 0x80102030);
    for (int y = 1; y < 6; y++)
        iui_raster_hline(&q, 3, SPAN_W - 4, y, 0xFF102030);
    ASSERT_TRUE(memcmp(fb, ref, sizeof(fb)) == 0);

    /* Padded rows are not contiguous: one call for each */
    static uint32_t padded[(SPAN_W + 6) * SPAN_H];
    iui_raster_ctx_t p;
    ASSERT_TRUE(iui_raster_setup(&p, padded, SPAN_W, SPAN_H,
                                 (SPAN_W + 6) * sizeof(uint32_t)));
    p.span_ops = &ops;
    calls_opaque = 0;
    iui_raster_clear(&p, 0xFF203040);
    ASSERT_EQ(calls_opaque, SPAN_H);
    PASS();
}

/* Circles put their edge pixels and rings through the table too, and a ring of
 * an opaque color is the distance field, pixel by pixel
 */
static void test_span_circles(void)
{
    TEST(span_circles);
    static uint32_t fb[SPAN_W * SPAN_H], ref[SPAN_W * SPAN_H];
    iui_raster_ctx_t r;
    ASSERT_TRUE(iui_raster_setup(&r, fb, SPAN_W, SPAN_H, 0));
    iui_span_ops_t ops = {count_fill_opaque, count_fill_alpha,
                          count_blend_coverage};
    r.span_ops = &ops;

    /* The fill is a solid core per row between two coverage runs, and every
     * pixel has the coverage of its center's signed distance
     */
    static const struct {
        float cx, cy, radius;
    } discs[] = {{20.3f, 4.6f, 4.2f}, {35.4f, 4.5f, 33.6f}};
    for (size_t i = 0; i < sizeof(discs) / sizeof(discs[0]); i++) {
        iui_raster_clear(&r, 0xFF203040);
        calls_opaque = calls_alpha = calls_cov = 0;
        iui_raster_circle_fill(&r, discs[i].cx, discs[i].cy, discs[i].radius,
                               0xFFE0A030);
        ASSERT_TRUE(calls_cov >= 8 && calls_opaque >= 6);
        for (int y = 0; y < SPAN_H; y++) {
            for (int x = 0; x < SPAN_W; x++) {
                float fx = (float) x + 0.5f - discs[i].cx;
                float fy = (float) y + 0.5f - discs[i].cy;
                float cov = iui_raster_sdf_coverage(sqrtf(fx * fx + fy * fy) -
                                                    discs[i].radius);
                uint32_t want = 0xFF203040;
                if (cov > 0.0f)
                    want = iui_blend_aa(want, 0xFFE0A030, cov);
                ref[y * SPAN_W + x] = want;
            }
        }
        ASSERT_TRUE(memcmp(fb, ref, sizeof(fb)) == 0);
    }

    calls_opaque = calls_alpha = calls_cov = 0;
    iui_raster_clear(&r, 0xFF203040);
    iui_raster_circle_stroke(&r, 45.f, 4.5f, 3.2f, 1.5f, 0xFFE0A030);
    ASSERT_EQ(calls_cov, SPAN_H);

    float cx = 45.f, cy = 4.5f, radius = 3.2f, half_w = 0.75f;
    int ring = 0;
    for (int y = 0; y < SPAN_H; y++) {
        for (int x = 0; x < SPAN_W; x++) {
            float fx = (float) x + 0.5f - cx, fy = (float) y + 0.5f - cy;
            float d = fabsf(sqrtf(fx * fx + fy * fy) - radius);
            float cov = iui_raster_sdf_coverage(d - half_w);
            uint32_t want = 0xFF203040;
            if (cov > 0.0f)
                want = iui_blend_aa(want, 0xFFE0A030, cov);
            ring += want != 0xFF203040;
            ref[y * SPAN_W + x] = want;
        }
    }
    ASSERT_TRUE(ring > 20);
    ASSERT_TRUE(memcmp(fb, ref, sizeof(fb)) == 0);
    PASS();
}

/* The coverage of the pixel centers of a box with whole-pixel edges and rounded
 * corners, from the signed distance of a rounded box
 */
static float
ref_rounded_cov(int x, int y, int w, int h, float radius, int px, int py)
{
    float qx = fabsf((float) px + 0.5f - ((float) x + (float) w * 0.5f)) -
               ((float) w * 0.5f - radius);
    float qy = fabsf((float) py + 0.5f - ((float) y + (float) h * 0.5f)) -
               ((float) h * 0.5f - radius);
    float ox = qx > 0.f ? qx : 0.f, oy = qy > 0.f ? qy : 0.f;
    float inner = qx > qy ? qx : qy;
    float d = sqrtf(ox * ox + oy * oy) + (inner < 0.f ? inner : 0.f) - radius;
    return iui_raster_sdf_coverage(d);
}

/* Filled rounded boxes take the coverage of their corner pixels from the signed
 * distance too: fractional radii, odd sizes, a radius that clamps to half the
 * box (a pill, a disc) and a radius of a pixel or less
 */
static void test_span_rounded_box(void)
{
    TEST(span_rounded_box);
    static uint32_t fb[SPAN_W * SPAN_H], ref[SPAN_W * SPAN_H];
    iui_raster_ctx_t r;
    ASSERT_TRUE(iui_raster_setup(&r, fb, SPAN_W, SPAN_H, 0));
    static const struct {
        int x, y, w, h;
        float radius;
    } boxes[] = {
        {3, 1, 30, 8, 3.7f}, {3, 1, 9, 9, 4.5f},   {3, 1, 9, 9, 40.f},
        {3, 1, 30, 8, 4.f},  {3, 1, 31, 7, 2.25f}, {3, 0, 30, 8, 1.2f},
        {3, 1, 8, 5, 2.6f},  {3, 1, 5, 5, 2.5f},
    };
    for (size_t i = 0; i < sizeof(boxes) / sizeof(boxes[0]); i++) {
        iui_raster_clear(&r, 0xFF203040);
        iui_raster_rounded_rect(&r, (float) boxes[i].x, (float) boxes[i].y,
                                (float) boxes[i].w, (float) boxes[i].h,
                                boxes[i].radius, 0xFFE0A030);
        float radius = boxes[i].radius;
        if (radius > (float) boxes[i].w * 0.5f)
            radius = (float) boxes[i].w * 0.5f;
        if (radius > (float) boxes[i].h * 0.5f)
            radius = (float) boxes[i].h * 0.5f;
        for (int y = 0; y < SPAN_H; y++) {
            for (int x = 0; x < SPAN_W; x++) {
                float cov = ref_rounded_cov(boxes[i].x, boxes[i].y, boxes[i].w,
                                            boxes[i].h, radius, x, y);
                uint32_t want = 0xFF203040;
                if (cov > 0.0f)
                    want = iui_blend_aa(want, 0xFFE0A030, cov);
                ref[y * SPAN_W + x] = want;
            }
        }
        ASSERT_TRUE(memcmp(fb, ref, sizeof(fb)) == 0);
    }

    /* Under a narrow clip only its pixels change, and only they are counted */
    iui_raster_clear(&r, 0xFF203040);
    uint32_t pristine[SPAN_W * SPAN_H];
    memcpy(pristine, fb, sizeof(pristine));
    r.clip_min_x = 4;
    r.clip_max_x = 7;
    r.pixels_drawn = 0;
    iui_raster_rounded_rect(&r, 3.f, 1.f, 30.f, 8.f, 3.7f, 0xFFE0A030);
    iui_raster_circle_fill(&r, 5.5f, 4.5f, 4.2f, 0xFFE0A030);
    int changed = 0;
    for (int y = 0; y < SPAN_H; y++) {
        for (int x = 0; x < SPAN_W; x++) {
            bool inside = x >= 4 && x < 7;
            changed += fb[y * SPAN_W + x] != pristine[y * SPAN_W + x];
            ASSERT_TRUE(inside ||
                        fb[y * SPAN_W + x] == pristine[y * SPAN_W + x]);
        }
    }
    ASSERT_TRUE(changed > 0 && r.pixels_drawn <= 2u * 3u * SPAN_H);
    PASS();
}

/* A coverage that is not a number draws nothing */
static void test_span_nan_coverage(void)
{
    TEST(span_nan_coverage);
    static uint32_t fb[SPAN_W * SPAN_H], ref[SPAN_W * SPAN_H];
    iui_raster_ctx_t r;
    ASSERT_TRUE(iui_raster_setup(&r, fb, SPAN_W, SPAN_H, 0));
    iui_raster_clear(&r, 0xFF203040);
    memcpy(ref, fb, sizeof(ref));
    iui_raster_pixel_aa(&r, 3, 3, 0xFFE0A030, NAN);
    iui_raster_circle_stroke(&r, 1e20f, 4.f, 3.f, INFINITY, 0xFFE0A030);
    iui_raster_circle_stroke(&r, 20.f, 4.f, 3.f, NAN, 0xFFE0A030);
    ASSERT_TRUE(memcmp(fb, ref, sizeof(fb)) == 0);
    PASS();
}

void run_span_tests(void)
{
    SECTION_BEGIN("Span Operations");
    test_span_scalar_conforms();
    test_span_grouped_conforms();
    test_span_wrong_tables_fail();
    test_span_coverage_extremes();
    test_span_head();
    test_span_ops_reached();
    test_span_capsule_exact();
    test_span_rows_one_call();
    test_span_circles();
    test_span_rounded_box();
    test_span_nan_coverage();
    SECTION_END();
}
