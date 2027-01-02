/*
 * Alpha Blending Tests
 *
 * Colors are straight (non-premultiplied) ARGB and the destination may be
 * translucent. iui_blend_pixel() is compared with a double-precision
 * source-over reference, with the callers that reach it (anti-aliased blend,
 * span fills) checked against the same reference.
 */

#include "common.h"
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

/* Count the (dst, src) pairs of the sweep that miss the reference. Returns
 * the first failing pair in @bad_dst and @bad_src.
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

void run_blend_tests(void)
{
    SECTION_BEGIN("Alpha Blending");
    test_blend_translucent_destination();
    test_blend_fast_paths();
    test_blend_pixel_reference();
    test_blend_aa_reference();
    test_blend_raster_callers();
    SECTION_END();
}
