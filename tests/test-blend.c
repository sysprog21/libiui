/*
 * Alpha Blending Tests
 *
 * Colors are straight (non-premultiplied) ARGB and the destination may be
 * translucent. iui_blend_pixel() is compared with a double-precision
 * source-over reference, with the callers that reach it (anti-aliased blend,
 * span fills) checked against the same reference.
 *
 * The RGB565 path is compared bit for bit with a scalar per-write oracle, and
 * every primitive with the ARGB path: the same primitive on the decoded
 * destination, quantized, must give the RGB565 pixels. Framebuffers are
 * surrounded by guard bytes, and rows have padding.
 */

#include "common.h"
#include "headless.h"
#include "port-sw.h"

static const uint8_t blend_alphas[] = {0, 1, 127, 128, 254, 255};

/* Straight-alpha source-over for one channel, in [0, 255] */
static double ref_channel(double cs, double sa, double cd, double da)
{
    double ao = sa + da * (1.0 - sa);
    return ao > 0.0 ? (cs * sa + cd * da * (1.0 - sa)) / ao : 0.0;
}

static double ref_alpha(double sa, double da)
{
    return sa + da * (1.0 - sa);
}

/* Whether @got is within 1 LSB of the reference for @src over @dst */
static bool blend_matches(uint32_t dst, uint32_t src, uint32_t got)
{
    double sa = iui_color_alpha(src) / 255.0, da = iui_color_alpha(dst) / 255.0;
    double ao = ref_alpha(sa, da) * 255.0;
    if (fabs((double) iui_color_alpha(got) - ao) > 1.0)
        return false;
    if (ao == 0.0) /* RGB is meaningless at zero alpha */
        return true;
    const double cs[3] = {iui_color_red(src), iui_color_green(src),
                          iui_color_blue(src)};
    const double cd[3] = {iui_color_red(dst), iui_color_green(dst),
                          iui_color_blue(dst)};
    const double cg[3] = {iui_color_red(got), iui_color_green(got),
                          iui_color_blue(got)};
    for (int i = 0; i < 3; i++) {
        if (fabs(cg[i] - ref_channel(cs[i], sa, cd[i], da)) > 1.0)
            return false;
    }
    return true;
}

/* The 8 RGB cube corners plus mid-gray */
static uint32_t blend_rgb(int i)
{
    if (i == 8)
        return 0x808080;
    return (i & 1 ? 0xff0000u : 0) | (i & 2 ? 0x00ff00u : 0) |
           (i & 4 ? 0x0000ffu : 0);
}

/* Count the (dst, src) pairs of the sweep that miss the reference.
 *
 * Returns the first failing pair in @bad_dst and @bad_src.
 */
static int blend_sweep(bool aa, uint32_t *bad_dst, uint32_t *bad_src)
{
    int failures = 0;
    size_t n = sizeof(blend_alphas);
    for (size_t da = 0; da < n; da++)
        for (size_t sa = 0; sa < n; sa++)
            for (int dc = 0; dc < 9; dc++)
                for (int sc = 0; sc < 9; sc++) {
                    uint32_t dst =
                        ((uint32_t) blend_alphas[da] << 24) | blend_rgb(dc);
                    uint32_t src =
                        ((uint32_t) blend_alphas[sa] << 24) | blend_rgb(sc);
                    /* Full coverage must not change the result */
                    uint32_t got = aa ? iui_blend_aa(dst, src, 1.0f)
                                      : iui_blend_pixel(dst, src);
                    if (!blend_matches(dst, src, got) && failures++ == 0) {
                        *bad_dst = dst;
                        *bad_src = src;
                    }
                }
    return failures;
}

static void test_blend_translucent_destination(void)
{
    TEST(blend_translucent_destination);
    /* Half-transparent red over transparent black keeps the red */
    ASSERT_EQ(iui_blend_pixel(0x00000000, 0x80ff0000), 0x80ff0000u);
    /* Two half-transparent layers of the same color stay that color */
    uint32_t two = iui_blend_pixel(0x80ff0000, 0x80ff0000);
    ASSERT_TRUE(abs((int) iui_color_alpha(two) - 191) <= 1);
    ASSERT_EQ(iui_color_red(two), 255);
    ASSERT_EQ(iui_color_green(two), 0);
    PASS();
}

static void test_blend_fast_paths(void)
{
    TEST(blend_fast_paths);
    ASSERT_EQ(iui_blend_pixel(0x12345678, 0x00ffffff), 0x12345678u);
    ASSERT_EQ(iui_blend_pixel(0x12345678, 0xff102030), 0xff102030u);
    /* An opaque destination stays opaque */
    ASSERT_EQ(iui_color_alpha(iui_blend_pixel(0xff000000, 0x01ffffff)), 255);
    ASSERT_EQ(iui_color_alpha(iui_blend_pixel(0xff000000, 0xfeffffff)), 255);
    PASS();
}

static void test_blend_pixel_reference(void)
{
    TEST(blend_pixel_reference);
    uint32_t dst = 0, src = 0;
    int failures = blend_sweep(false, &dst, &src);
    if (failures)
        printf("    %d misses, first dst=%08x src=%08x\n", failures, dst, src);
    ASSERT_EQ(failures, 0);
    PASS();
}

static void test_blend_aa_reference(void)
{
    TEST(blend_aa_reference);
    uint32_t dst = 0, src = 0;
    int failures = blend_sweep(true, &dst, &src);
    if (failures)
        printf("    %d misses, first dst=%08x src=%08x\n", failures, dst, src);
    ASSERT_EQ(failures, 0);

    /* Partial coverage scales the source alpha */
    uint32_t got = iui_blend_aa(0x00000000, 0xffff0000, 0.5f);
    ASSERT_TRUE(blend_matches(0x00000000, 0x7fff0000, got));
    ASSERT_EQ(iui_blend_aa(0x11223344, 0xffff0000, 0.f), 0x11223344u);
    PASS();
}

/* Span and pixel callers blend through the same function */
static void test_blend_raster_callers(void)
{
    TEST(blend_raster_callers);
    uint32_t fb[4 * 4];
    iui_raster_ctx_t r;
    iui_raster_init(&r, fb, 4, 4);
    iui_raster_clear(&r, 0x00000000);

    iui_raster_fill_rect(&r, 0, 0, 4, 2, 0x80ff0000);
    ASSERT_EQ(fb[0], 0x80ff0000u);
    ASSERT_EQ(fb[4 + 3], 0x80ff0000u);
    ASSERT_EQ(fb[8], 0x00000000u);

    /* A capsule over a translucent clear keeps the stroke color */
    iui_raster_clear(&r, 0x00000000);
    iui_raster_line(&r, 0.5f, 2.f, 3.5f, 2.f, 2.f, 0xff00ff00);
    uint32_t mid = fb[2 * 4 + 1];
    ASSERT_EQ(mid, 0xff00ff00u);
    for (int i = 0; i < 16; i++) {
        if (iui_color_alpha(fb[i]) > 0) {
            ASSERT_EQ(iui_color_red(fb[i]), 0);
            ASSERT_EQ(iui_color_green(fb[i]), 255);
            ASSERT_EQ(iui_color_blue(fb[i]), 0);
        }
    }

    /* Opaque clear: the result stays opaque */
    iui_raster_clear(&r, 0xff101010);
    iui_raster_fill_rect(&r, 0, 0, 4, 4, 0x40ffffff);
    for (int i = 0; i < 16; i++)
        ASSERT_EQ(iui_color_alpha(fb[i]), 255);
    PASS();
}

/* RGB565 path */

/* The scalar oracle, written from the rule rather than from the code under
 * test: round each channel to nearest (double), decode by repeating the top
 * bits, blend over an opaque destination in 8 bits and truncate.
 */
static uint16_t oracle_encode(uint32_t c)
{
    unsigned r = (unsigned) floor(iui_color_red(c) * 31.0 / 255.0 + 0.5);
    unsigned g = (unsigned) floor(iui_color_green(c) * 63.0 / 255.0 + 0.5);
    unsigned b = (unsigned) floor(iui_color_blue(c) * 31.0 / 255.0 + 0.5);
    return (uint16_t) (r * 2048u + g * 32u + b);
}

static uint32_t oracle_decode(uint16_t p)
{
    unsigned r = p / 2048u, g = (p / 32u) % 64u, b = p % 32u;
    r = r * 8u + r / 4u;
    g = g * 4u + g / 16u;
    b = b * 8u + b / 4u;
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

static uint16_t oracle_write(uint16_t dst, uint32_t src)
{
    unsigned sa = src >> 24;
    if (sa == 0)
        return dst;
    uint32_t d = oracle_decode(dst), out = 0xff000000u;
    for (int shift = 16; shift >= 0; shift -= 8) {
        unsigned cs = (src >> shift) & 0xffu, cd = (d >> shift) & 0xffu;
        out |= (uint32_t) ((cs * sa + cd * (255u - sa)) / 255u) << shift;
    }
    return oracle_encode(out);
}

/* Every 8-bit level encodes to the nearest level and decodes back to it, and
 * the ends are exact
 */
static void test_rgb565_encode_decode(void)
{
    TEST(rgb565_encode_decode);
    for (uint32_t v = 0; v < 256; v++) {
        uint32_t c = 0x01000000u | (v << 16) | (v << 8) | v;
        ASSERT_EQ(iui_rgb565_encode(c), oracle_encode(c));
    }
    ASSERT_EQ(iui_rgb565_encode(0xff000000u), 0u);
    ASSERT_EQ(iui_rgb565_encode(0x00ffffffu), 0xffffu);
    ASSERT_EQ(iui_rgb565_decode(0), 0xff000000u);
    ASSERT_EQ(iui_rgb565_decode(0xffff), 0xffffffffu);
    for (uint32_t p = 0; p < 65536; p++) {
        ASSERT_EQ(iui_rgb565_decode((uint16_t) p), oracle_decode((uint16_t) p));
        /* Decoded levels are exact: a second encode changes nothing */
        ASSERT_EQ(iui_rgb565_encode(iui_rgb565_decode((uint16_t) p)), p);
    }
    PASS();
}

/* Blend and AA blend against the oracle: every destination pixel and a spread
 * of source colors and alphas
 */
static void test_rgb565_blend_oracle(void)
{
    TEST(rgb565_blend_oracle);
    static const uint32_t rgb[] = {0x000000, 0xffffff, 0xff0000, 0x00ff00,
                                   0x0000ff, 0x808080, 0x336699, 0xc8a064};
    static const uint8_t alphas[] = {0, 1, 2, 64, 127, 128, 200, 254, 255};
    int bad = 0;
    for (uint32_t d = 0; d < 65536; d++)
        for (size_t c = 0; c < sizeof(rgb) / sizeof(rgb[0]); c++)
            for (size_t a = 0; a < sizeof(alphas); a++) {
                uint32_t src = ((uint32_t) alphas[a] << 24) | rgb[c];
                bad += iui_blend_pixel_rgb565((uint16_t) d, src) !=
                       oracle_write((uint16_t) d, src);
                /* Full coverage is the plain blend; none leaves it alone */
                bad += iui_blend_aa_rgb565((uint16_t) d, src, 1.0f) !=
                       oracle_write((uint16_t) d, src);
                bad += iui_blend_aa_rgb565((uint16_t) d, src, 0.0f) != d;
            }
    ASSERT_EQ(bad, 0);
    /* Coverage scales the alpha like the ARGB path does */
    ASSERT_EQ(iui_blend_aa_rgb565(0, 0xffffffff, 0.5f),
              oracle_write(0, 0x7fffffff));
    PASS();
}

#define R565_W 37
#define R565_H 23
#define R565_GUARD 64u /* bytes before and after the pixels */
#define R565_PAD \
    4u /* bytes at the end of each row: rows are 2-byte aligned only */
#define R565_CANARY 0xA5u

/* An RGB565 framebuffer with guard bytes, padded rows, and a known pattern */
typedef struct {
    uint8_t *raw; /* GUARD + pixels + GUARD */
    iui_raster_ctx_t r;
    size_t stride;
} r565_fb_t;

static uint16_t r565_pattern(int i)
{
    return (uint16_t) ((uint32_t) i * 40503u + 12345u);
}

static bool r565_open(r565_fb_t *fb)
{
    fb->stride = R565_W * 2u + R565_PAD;
    size_t bytes = fb->stride * R565_H;
    fb->raw = (uint8_t *) malloc(R565_GUARD + bytes + R565_GUARD);
    if (!fb->raw)
        return false;
    memset(fb->raw, R565_CANARY, R565_GUARD + bytes + R565_GUARD);
    if (!iui_raster_setup_format(&fb->r, fb->raw + R565_GUARD, R565_W, R565_H,
                                 fb->stride, IUI_PIXEL_RGB565)) {
        free(fb->raw);
        return false;
    }
    for (int y = 0; y < R565_H; y++)
        for (int x = 0; x < R565_W; x++)
            iui_raster_row16(&fb->r, y)[x] = r565_pattern(y * R565_W + x);
    return true;
}

/* Count bytes outside the pixels that are not the canary */
static size_t r565_damage(const r565_fb_t *fb)
{
    size_t bad = 0, bytes = fb->stride * R565_H;
    for (size_t i = 0; i < R565_GUARD; i++)
        bad += fb->raw[i] != R565_CANARY;
    for (size_t i = 0; i < R565_GUARD; i++)
        bad += fb->raw[R565_GUARD + bytes + i] != R565_CANARY;
    for (int y = 0; y < R565_H; y++)
        for (size_t i = R565_W * 2u; i < fb->stride; i++)
            bad += fb->raw[R565_GUARD + (size_t) y * fb->stride + i] !=
                   R565_CANARY;
    return bad;
}

/* Draw with every write path on a context; the shapes reach past the edges and
 * into the clip
 */
typedef void (*r565_draw_fn)(iui_raster_ctx_t *r, uint32_t color);

static void draw_pixels(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_pixel(r, 0, 0, color);
    iui_raster_pixel(r, R565_W - 1, R565_H - 1, color);
    iui_raster_pixel(r, -1, 3, color);
    iui_raster_pixel(r, 5, R565_H, color);
    iui_raster_pixel_aa(r, 7, 7, color, 0.3f);
    iui_raster_pixel_aa(r, R565_W, 7, color, 1.0f);
}

static void draw_hlines(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_hline(r, -5, R565_W + 5, 6, color);
    iui_raster_hline(r, 20, 3, 9, color);
    iui_raster_hline(r, 0, R565_W - 1, R565_H - 1, color);
    iui_raster_hline(r, 2, 6, R565_H, color);
    iui_raster_fill_rect(r, 3, 11, 20, 5, color);
    iui_raster_fill_rect(r, -4, -4, 9, 9, color);
}

static void draw_capsules(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_line(r, 2.f, 3.f, 30.f, 17.f, 3.f, color);
    iui_raster_line(r, -6.f, 20.f, 12.f, R565_H + 6.f, 1.f, color);
    iui_raster_line(r, 30.5f, 2.5f, 30.5f, 2.5f, 4.f, color);
}

static void draw_circles(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_circle_stroke(r, 18.f, 11.f, 8.f, 2.f, color);
    iui_raster_circle_stroke(r, 2.f, 2.f, 6.f, 1.f, color);
}

static void draw_arcs(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_arc(r, 12.f, 11.f, 8.f, 0.5f, 4.f, 3.f, color);
    iui_raster_arc(r, 31.f, 14.f, 4.f, 5.f, 1.f, 2.f, color);
}

static void draw_fills(iui_raster_ctx_t *r, uint32_t color)
{
    iui_raster_rounded_rect(r, 2.f, 1.f, 16.f, 10.f, 4.f, color);
    iui_raster_circle_fill(r, 12.f, 17.f, 4.5f, color);
    iui_raster_circle_fill(r, R565_W - 1.f, 2.f, 6.f, color);
}

static const struct {
    const char *name;
    r565_draw_fn draw;
} r565_draws[] = {
    {"pixel", draw_pixels},     {"hline", draw_hlines},
    {"capsule", draw_capsules}, {"circle stroke", draw_circles},
    {"arc", draw_arcs},         {"fill", draw_fills},
};

static const uint32_t r565_colors[] = {0xff336699u, 0x80ff8000u, 0x30ffffffu,
                                       0x01123456u, 0x00ffffffu};

/* Every primitive, several colors, with and without a clip: the RGB565 pixels
 * are the ARGB result over the decoded background, quantized, and nothing
 * outside the pixels changes. A pixel that gets two writes would be quantized
 * between them, so each primitive here writes a pixel once.
 */
static void test_rgb565_primitives_match_argb(void)
{
    TEST(rgb565_primitives_match_argb);
    for (size_t d = 0; d < sizeof(r565_draws) / sizeof(r565_draws[0]); d++)
        for (size_t c = 0; c < sizeof(r565_colors) / sizeof(r565_colors[0]);
             c++)
            for (int clipped = 0; clipped < 2; clipped++) {
                r565_fb_t fb;
                ASSERT_TRUE(r565_open(&fb));
                uint32_t ref[R565_W * R565_H];
                iui_raster_ctx_t ar;
                iui_raster_init(&ar, ref, R565_W, R565_H);
                for (int i = 0; i < R565_W * R565_H; i++)
                    ref[i] = iui_rgb565_decode(r565_pattern(i));

                if (clipped) {
                    iui_raster_set_clip(&fb.r, 5, 4, 25, 15);
                    iui_raster_set_clip(&ar, 5, 4, 25, 15);
                }
                r565_draws[d].draw(&fb.r, r565_colors[c]);
                r565_draws[d].draw(&ar, r565_colors[c]);

                int bad = 0;
                for (int y = 0; y < R565_H; y++)
                    for (int x = 0; x < R565_W; x++)
                        bad += iui_raster_row16(&fb.r, y)[x] !=
                               iui_rgb565_encode(ref[y * R565_W + x]);
                size_t damage = r565_damage(&fb);
                if (bad || damage || fb.r.pixels_drawn != ar.pixels_drawn)
                    printf(
                        "    %s color %08x clip %d: %d pixels, %zu stray "
                        "bytes\n",
                        r565_draws[d].name, r565_colors[c], clipped, bad,
                        damage);
                ASSERT_EQ(bad, 0);
                ASSERT_EQ(damage, 0u);
                ASSERT_TRUE(fb.r.pixels_drawn == ar.pixels_drawn);
                free(fb.raw);
            }
    PASS();
}

/* Span fills and single pixels, which the AA primitives above do not pin to the
 * scalar oracle, and clear, equal it write by write
 */
static void test_rgb565_spans_equal_oracle(void)
{
    TEST(rgb565_spans_equal_oracle);
    for (size_t c = 0; c < sizeof(r565_colors) / sizeof(r565_colors[0]); c++) {
        r565_fb_t fb;
        ASSERT_TRUE(r565_open(&fb));
        iui_raster_fill_rect(&fb.r, 4, 2, 20, 6, r565_colors[c]);
        iui_raster_pixel(&fb.r, 30, 20, r565_colors[c]);
        int bad = 0;
        for (int y = 0; y < R565_H; y++)
            for (int x = 0; x < R565_W; x++) {
                uint16_t want = r565_pattern(y * R565_W + x);
                bool in_fill = x >= 4 && x < 24 && y >= 2 && y < 8;
                if (in_fill || (x == 30 && y == 20))
                    want = oracle_write(want, r565_colors[c]);
                bad += iui_raster_row16(&fb.r, y)[x] != want;
            }
        ASSERT_EQ(bad, 0);
        ASSERT_EQ(r565_damage(&fb), 0u);

        /* Clear writes the rounded color, alpha ignored, in the visible pixels
         * only
         */
        iui_raster_clear(&fb.r, r565_colors[c]);
        for (int y = 0; y < R565_H; y++)
            for (int x = 0; x < R565_W; x++)
                ASSERT_EQ(iui_raster_row16(&fb.r, y)[x],
                          oracle_encode(r565_colors[c]));
        ASSERT_EQ(r565_damage(&fb), 0u);
        free(fb.raw);
    }
    PASS();
}

/* Largest per-channel difference allowed between a stack of translucent shadow
 * layers in RGB565 and in ARGB32. Every layer blends over a pixel the previous
 * one rounded, so the error grows with the depth; measured at 9 layers first,
 * then given a margin. Dithering is out of scope: the ramp bands by a level.
 */
#define SHADOW_LAYERS 9
#define SHADOW_LIMIT 16

/* A card with a soft shadow, nested translucent rounded rectangles and circles,
 * drawn the same way into either format
 */
static void draw_shadow_scene(iui_raster_ctx_t *r)
{
    iui_raster_clear(r, 0xfffef7ff);
    for (int i = 0; i < SHADOW_LAYERS; i++) {
        float grow = (float) (SHADOW_LAYERS - i);
        iui_raster_rounded_rect(r, 12.f - grow, 14.f - grow, 40.f + 2.f * grow,
                                26.f + 2.f * grow, 6.f + grow, 0x18000000);
    }
    iui_raster_rounded_rect(r, 12.f, 10.f, 40.f, 26.f, 6.f, 0xffece6f0);
    iui_raster_circle_fill(r, 30.f, 24.f, 7.f, 0x66ff5040);
    iui_raster_circle_stroke(r, 30.f, 24.f, 9.f, 2.f, 0x906750a4);
    iui_raster_line(r, 4.f, 44.f, 56.f, 40.f, 2.f, 0x90b3261e);
}

static void test_rgb565_shadow_quality(void)
{
    TEST(rgb565_shadow_quality);
    enum { W = 64, H = 48 };
    uint32_t argb[W * H];
    uint16_t rgb[W * H];
    iui_raster_ctx_t a, b;
    iui_raster_init(&a, argb, W, H);
    ASSERT_TRUE(iui_raster_setup_format(&b, rgb, W, H, 0, IUI_PIXEL_RGB565));
    draw_shadow_scene(&a);
    draw_shadow_scene(&b);

    int worst = 0;
    for (int i = 0; i < W * H; i++) {
        uint32_t c = iui_rgb565_decode(rgb[i]);
        for (int shift = 0; shift < 24; shift += 8) {
            int err = abs((int) ((argb[i] >> shift) & 0xffu) -
                          (int) ((c >> shift) & 0xffu));
            if (err > worst)
                worst = err;
        }
    }
    if (g_verbose)
        printf("    shadow scene max error %d (limit %d)\n", worst,
               SHADOW_LIMIT);
    ASSERT_TRUE(worst <= SHADOW_LIMIT);
    PASS();
}

/* Draw calls are counted by kind: clipped pixels, spans (each row of a fill
 * too) and fills
 */
static void test_raster_call_counters(void)
{
    TEST(raster_call_counters);
    uint32_t fb[16 * 16];
    iui_raster_ctx_t r;
    iui_raster_init(&r, fb, 16, 16);
    iui_raster_pixel(&r, 1, 1, 0xFFFF0000u);
    iui_raster_pixel(&r, -1, 1, 0xFFFF0000u); /* clipped: not counted */
    iui_raster_pixel_aa(&r, 2, 2, 0xFFFF0000u, 0.5f);
    iui_raster_hline(&r, 0, 9, 3, 0xFFFF0000u);
    iui_raster_fill_rect(&r, 2, 4, 5, 3, 0xFFFF0000u);
    ASSERT_TRUE(r.pixel_calls == 2);
    ASSERT_TRUE(r.span_calls == 1 + 3);
    ASSERT_TRUE(r.fill_calls == 1);
    ASSERT_TRUE(r.pixels_drawn == 2 + 10 + 15);
    iui_raster_init(&r, fb, 16, 16);
    ASSERT_TRUE(r.pixel_calls == 0 && r.span_calls == 0 && r.fill_calls == 0);
    PASS();
}

/* The layout rules: 2-byte pixels, a stride that holds a row and a whole number
 * of pixels, and an aligned buffer
 */
static void test_rgb565_layout(void)
{
    TEST(rgb565_layout);
    ASSERT_TRUE(iui_raster_layout_valid_format(8, 4, 16, IUI_PIXEL_RGB565));
    ASSERT_TRUE(iui_raster_layout_valid_format(8, 4, 18, IUI_PIXEL_RGB565));
    ASSERT_FALSE(iui_raster_layout_valid_format(8, 4, 14, IUI_PIXEL_RGB565));
    ASSERT_FALSE(iui_raster_layout_valid_format(8, 4, 17, IUI_PIXEL_RGB565));
    ASSERT_FALSE(iui_raster_layout_valid_format(0, 4, 16, IUI_PIXEL_RGB565));
    ASSERT_FALSE(iui_raster_layout_valid_format(8, 4, SIZE_MAX & ~(size_t) 1,
                                                IUI_PIXEL_RGB565));
    /* The ARGB rule is the same function with 4-byte pixels */
    ASSERT_TRUE(iui_raster_layout_valid(8, 4, 32));
    ASSERT_FALSE(iui_raster_layout_valid(8, 4, 30));
    ASSERT_FALSE(iui_raster_layout_valid_format(8, 4, 20, IUI_PIXEL_ARGB8888));

    uint32_t buf[64];
    iui_raster_ctx_t r;
    ASSERT_TRUE(iui_raster_setup_format(&r, buf, 8, 4, 0, IUI_PIXEL_RGB565));
    ASSERT_EQ(r.stride_bytes, 16u);
    ASSERT_EQ(r.pixel_format, IUI_PIXEL_RGB565);
    ASSERT_TRUE(iui_raster_setup_format(&r, buf, 8, 4, 22, IUI_PIXEL_RGB565));
    ASSERT_EQ(r.stride_bytes, 22u);
    ASSERT_FALSE(iui_raster_setup_format(&r, (uint8_t *) buf + 1, 8, 4, 16,
                                         IUI_PIXEL_RGB565));
    ASSERT_FALSE(iui_raster_setup_format(&r, buf, 8, 4, 15, IUI_PIXEL_RGB565));
    ASSERT_EQ(r.stride_bytes, 22u); /* a refused setup leaves it alone */
    /* The ARGB setup and init keep their format */
    ASSERT_TRUE(iui_raster_setup(&r, buf, 8, 4, 0));
    ASSERT_EQ(r.pixel_format, IUI_PIXEL_ARGB8888);
    ASSERT_EQ(r.stride_bytes, 32u);
    iui_raster_init(&r, buf, 8, 4);
    ASSERT_EQ(r.pixel_format, IUI_PIXEL_ARGB8888);
    PASS();
}

/* The headless port: RGB565 framebuffer with padded rows, read back through the
 * ARGB32 accessors
 */
static void test_rgb565_headless_port(void)
{
    TEST(rgb565_headless_port);
    ASSERT_NULL(iui_headless_init_format(8, 8, 0, (iui_pixel_format_t) 7));
    ASSERT_NULL(iui_headless_init_format(8, 8, 15, IUI_PIXEL_RGB565));
    ASSERT_NULL(iui_headless_init_format(8, 8, 14, IUI_PIXEL_RGB565));
    iui_port_ctx *port = iui_headless_init_format(8, 8, 20, IUI_PIXEL_RGB565);
    ASSERT_NOT_NULL(port);
    ASSERT_EQ(iui_headless_get_pixel_format(port), IUI_PIXEL_RGB565);
    ASSERT_EQ(iui_headless_get_framebuffer_stride(port), 20u);

    iui_port_ctx *packed = iui_headless_init_format(8, 8, 0, IUI_PIXEL_RGB565);
    ASSERT_NOT_NULL(packed);
    ASSERT_EQ(iui_headless_get_framebuffer_stride(packed), 16u);
    g_iui_port.shutdown(packed);

    /* A frame clears to the background: read back decoded and opaque */
    g_iui_port.begin_frame(port);
    uint32_t bg = iui_headless_get_pixel(port, 3, 3);
    ASSERT_EQ(bg, iui_rgb565_decode(iui_rgb565_encode(0xff282c34u)));
    ASSERT_EQ(iui_headless_get_pixel(port, 8, 0), 0u);
    g_iui_port.shutdown(port);

    iui_port_ctx *argb = iui_headless_init_format(8, 8, 0, IUI_PIXEL_ARGB8888);
    ASSERT_NOT_NULL(argb);
    ASSERT_EQ(iui_headless_get_pixel_format(argb), IUI_PIXEL_ARGB8888);
    ASSERT_EQ(iui_headless_get_pixel_format(NULL), IUI_PIXEL_ARGB8888);
    g_iui_port.shutdown(argb);
    PASS();
}

void run_blend_tests(void)
{
    SECTION_BEGIN("Alpha Blending");
    test_blend_translucent_destination();
    test_blend_fast_paths();
    test_blend_pixel_reference();
    test_blend_aa_reference();
    test_blend_raster_callers();
    test_rgb565_encode_decode();
    test_rgb565_blend_oracle();
    test_rgb565_primitives_match_argb();
    test_rgb565_spans_equal_oracle();
    test_rgb565_shadow_quality();
    test_rgb565_layout();
    test_raster_call_counters();
    test_rgb565_headless_port();
    SECTION_END();
}
