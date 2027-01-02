/*
 * Dynamic Color Tests
 *
 * iui_theme_from_seed() against the reference themes of
 * tests/md3-dynamic-ref.inc (material-color-utilities, TonalSpot, contrast
 * level 0), and the WCAG contrast of the themes it builds.
 */

#include "common.h"

#define THEME_COLORS (offsetof(iui_theme_t, focus_ring) / sizeof(uint32_t))

typedef struct {
    uint32_t seed;
    bool dark;
    uint32_t color[THEME_COLORS]; /* field order */
} ref_theme_t;

static const ref_theme_t g_ref[] = {
#include "md3-dynamic-ref.inc"
};

static void unpack(const iui_theme_t *theme, uint32_t out[THEME_COLORS])
{
    memcpy(out, theme, THEME_COLORS * sizeof(uint32_t));
}

static int channel_gap(uint32_t a, uint32_t b)
{
    int worst = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        int d = (int) ((a >> shift) & 0xFF) - (int) ((b >> shift) & 0xFF);
        if (d < 0)
            d = -d;
        if (d > worst)
            worst = d;
    }
    return worst;
}

static void test_dynamic_color_matches_reference(void)
{
    TEST(dynamic_color_matches_reference);

    int worst = 0;
    for (size_t i = 0; i < sizeof(g_ref) / sizeof(g_ref[0]); i++) {
        iui_theme_t theme;
        uint32_t got[THEME_COLORS];
        ASSERT_TRUE(iui_theme_from_seed(g_ref[i].seed, g_ref[i].dark, &theme));
        unpack(&theme, got);
        for (size_t f = 0; f < THEME_COLORS; f++) {
            int gap = channel_gap(got[f], g_ref[i].color[f]);
            if (gap > worst)
                worst = gap;
            if (gap > 1)
                printf("  seed %08X %s field %zu: got %08X, reference %08X\n",
                       (unsigned) g_ref[i].seed,
                       g_ref[i].dark ? "dark" : "light", f, (unsigned) got[f],
                       (unsigned) g_ref[i].color[f]);
        }
    }
    /* Each channel within 1 of the reference */
    ASSERT_TRUE(worst <= 1);
    PASS();
}

static void test_dynamic_color_reference_covers_both_modes(void)
{
    TEST(dynamic_color_reference_covers_both_modes);

    size_t n = sizeof(g_ref) / sizeof(g_ref[0]);
    ASSERT_EQ(n % 2, 0u);
    ASSERT_TRUE(n >= 40); /* 20 seeds, light and dark */
    for (size_t i = 0; i < n; i += 2) {
        ASSERT_EQ(g_ref[i].seed, g_ref[i + 1].seed);
        ASSERT_FALSE(g_ref[i].dark);
        ASSERT_TRUE(g_ref[i + 1].dark);
    }
    PASS();
}

/* A seed of step/72 of the hue circle: in each 60-degree sector one channel is
 * at @top, one at 0x20 and one between them
 */
static uint32_t sweep_seed(uint32_t step, uint32_t top)
{
    static const uint32_t pick[6][3] = {{2, 1, 0}, {1, 2, 0}, {0, 2, 1},
                                        {0, 1, 2}, {1, 0, 2}, {2, 0, 1}};
    uint32_t between = 0x20 + (top - 0x20) * (step % 12) / 12;
    uint32_t v[3] = {0x20, between, top}, rgb[3];
    for (int i = 0; i < 3; i++)
        rgb[i] = v[pick[step / 12][i]];
    return 0xFF000000u | rgb[0] << 16 | rgb[1] << 8 | rgb[2];
}

/* The contrast check is part of the accessibility feature; without it the
 * seeded themes are still built, only their readability goes unchecked
 */
#ifdef CONFIG_FEATURE_ACCESSIBILITY
#define ASSERT_THEME_READABLE(theme) \
    ASSERT_EQ(iui_theme_validate_contrast(theme), 0)
#else
#define ASSERT_THEME_READABLE(theme) ((void) (theme))
#endif

static void test_dynamic_color_contrast(void)
{
    TEST(dynamic_color_contrast);

    /* The reference seeds, then a sweep of the hue circle, in both modes */
    for (size_t i = 0; i < sizeof(g_ref) / sizeof(g_ref[0]); i++) {
        iui_theme_t theme;
        ASSERT_TRUE(iui_theme_from_seed(g_ref[i].seed, g_ref[i].dark, &theme));
        ASSERT_THEME_READABLE(&theme);
    }
    for (uint32_t step = 0; step < 72; step++) {
        static const uint32_t tops[] = {0x60, 0xB0, 0xFF};
        for (size_t t = 0; t < sizeof(tops) / sizeof(tops[0]); t++) {
            uint32_t top = tops[t];
            for (int dark = 0; dark < 2; dark++) {
                iui_theme_t theme;
                ASSERT_TRUE(iui_theme_from_seed(sweep_seed(step, top),
                                                dark != 0, &theme));
                ASSERT_THEME_READABLE(&theme);
            }
        }
    }
    PASS();
}

static void test_dynamic_color_opaque_and_stable(void)
{
    TEST(dynamic_color_opaque_and_stable);

    iui_theme_t a, b;
    uint32_t colors[THEME_COLORS];
    ASSERT_TRUE(iui_theme_from_seed(0xFF3366CC, false, &a));
    unpack(&a, colors);
    for (size_t f = 0; f < THEME_COLORS; f++)
        ASSERT_EQ(colors[f] >> 24, 0xFFu);

    /* The seed's alpha is ignored, and the result depends on nothing else */
    ASSERT_TRUE(iui_theme_from_seed(0x003366CC, false, &b));
    ASSERT_TRUE(memcmp(&a, &b, sizeof(a)) == 0);
    ASSERT_TRUE(iui_theme_from_seed(0xFF3366CC, false, &b));
    ASSERT_TRUE(memcmp(&a, &b, sizeof(a)) == 0);

    /* Light and dark differ */
    ASSERT_TRUE(iui_theme_from_seed(0xFF3366CC, true, &b));
    ASSERT_TRUE(a.surface != b.surface);
    PASS();
}

static void test_dynamic_color_null_out(void)
{
    TEST(dynamic_color_null_out);
    ASSERT_FALSE(iui_theme_from_seed(0xFF6750A4, false, NULL));
    PASS();
}

static void test_dynamic_color_gray_seed(void)
{
    TEST(dynamic_color_gray_seed);

    /* Black, gray and white have no hue; they give a valid, readable theme */
    static const uint32_t grays[] = {0xFF000000, 0xFF808080, 0xFFFFFFFF};
    for (size_t i = 0; i < sizeof(grays) / sizeof(grays[0]); i++) {
        iui_theme_t theme;
        ASSERT_TRUE(iui_theme_from_seed(grays[i], false, &theme));
        ASSERT_THEME_READABLE(&theme);
    }
    PASS();
}

void run_dynamic_color_tests(void)
{
    SECTION_BEGIN("Dynamic Color");

    test_dynamic_color_matches_reference();
    test_dynamic_color_reference_covers_both_modes();
    test_dynamic_color_contrast();
    test_dynamic_color_opaque_and_stable();
    test_dynamic_color_null_out();
    test_dynamic_color_gray_seed();

    SECTION_END();
}
