/*
 * Text support tests
 *
 * The built-in fonts cover ASCII; UTF-8 text is stored and edited by code
 * point; a code point outside the font draws the fallback box; there is no
 * right-to-left layout or shaping (docs/text-support.md).
 */

#include "../src/font.h"
#include "../src/internal.h"
#include "common.h"
#include "port-font.h"
#include "port-sw.h"

#define FONT_H 16.f

/* A key (or, with @cp, one code point of input) through the shared edit core */
static void edit(iui_context *ctx,
                 char *text,
                 size_t size,
                 iui_edit_state *state,
                 int key,
                 uint32_t cp)
{
    size_t len = strlen(text);
    ctx->key_pressed = key;
    ctx->modifiers = 0;
    ctx->char_input = (int) cp;
    iui_edit_process(ctx, text, size, &len, state);
}

/* Non-ASCII input is stored as UTF-8 and the caret, Backspace and Delete move
 * by whole code points
 */
static void test_text_edits_by_code_point(void)
{
    TEST(text_edits_by_code_point);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[32] = "";
    iui_edit_state state = {0};
    /* 1, 2, 3 and 4 byte sequences */
    const uint32_t input[] = {'a', 0xE9, 0x4E2D, 0x1F600};
    for (size_t i = 0; i < 4; i++)
        edit(ctx, text, sizeof(text), &state, 0, input[i]);
    ASSERT_STR_EQ(text, "a\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80");
    ASSERT_EQ(state.cursor, 10u);

    edit(ctx, text, sizeof(text), &state, IUI_KEY_LEFT, 0);
    ASSERT_EQ(state.cursor, 6u);
    edit(ctx, text, sizeof(text), &state, IUI_KEY_LEFT, 0);
    ASSERT_EQ(state.cursor, 3u);

    /* Backspace removes the whole 2-byte code point before the caret */
    edit(ctx, text, sizeof(text), &state, IUI_KEY_BACKSPACE, 0);
    ASSERT_STR_EQ(text, "a\xE4\xB8\xAD\xF0\x9F\x98\x80");
    ASSERT_EQ(state.cursor, 1u);

    /* Delete removes the whole 3-byte code point after it */
    edit(ctx, text, sizeof(text), &state, IUI_KEY_DELETE, 0);
    ASSERT_STR_EQ(text, "a\xF0\x9F\x98\x80");
    ASSERT_EQ(state.cursor, 1u);

    /* An input that does not fit leaves the text as it was */
    char tight[6] = "a";
    iui_edit_state tight_state = {.cursor = 1};
    edit(ctx, tight, sizeof(tight), &tight_state, 0, 0x1F600);
    ASSERT_STR_EQ(tight, "a\xF0\x9F\x98\x80");
    edit(ctx, tight, sizeof(tight), &tight_state, 0, 0x4E2D);
    ASSERT_STR_EQ(tight, "a\xF0\x9F\x98\x80");
    ASSERT_EQ(strlen(tight), 5u);

    free(buffer);
    PASS();
}

/* A code point outside the font measures and draws as the fallback box, and one
 * code point is one glyph whatever its byte length
 */
static void test_text_fallback_glyph(void)
{
    TEST(text_fallback_glyph);
    const signed char *fallback = iui_get_glyph(0);
    const float box = iui_codepoint_width_vec(0, FONT_H);
    const uint32_t outside[] = {0x80,    0xE9,     0x4E2D,
                                0x1F600, 0x10FFFF, 0x110000};
    for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); i++) {
        ASSERT_TRUE(iui_get_glyph(outside[i]) == fallback);
        ASSERT_NEAR(iui_codepoint_width_vec(outside[i], FONT_H), box, 0.f);
    }
    /* ASCII keeps its own glyphs */
    ASSERT_TRUE(iui_get_glyph('A') != fallback);

    ASSERT_TRUE(box > 0.f);
    ASSERT_NEAR(iui_text_width_vec("\xC3\xA9", FONT_H), box, 0.f);
    ASSERT_NEAR(iui_text_width_vec("\xE4\xB8\xAD\xF0\x9F\x98\x80", FONT_H),
                2.f * box, 0.f);
    ASSERT_NEAR(iui_text_width_vec("A\xC3\xA9", FONT_H),
                iui_codepoint_width_vec('A', FONT_H) + box, 0.f);
    PASS();
}

#if defined(CONFIG_MODULE_INPUT)
/* Text that ends inside a sequence is measured without reading past its end:
 * each string sits in a heap block of exactly its size
 */
static void test_text_truncated_sequences_stay_inside(void)
{
    TEST(text_truncated_sequences_stay_inside);
    const float box = iui_codepoint_width_vec(0, FONT_H);
    const char *cases[] = {"\xC3", "\xE4\xB8", "\xF0\x9F\x98",
                           "\xF0", "\x80",     "a\xE4"};
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        size_t n = strlen(cases[i]);
        char *exact = malloc(n + 1);
        ASSERT_NOT_NULL(exact);
        memcpy(exact, cases[i], n + 1);
        float width = iui_text_width_vec(exact, FONT_H);
        ASSERT_TRUE(isfinite(width) && width > 0.f);
        /* a cut-short sequence is one unit: one fallback glyph (after 'a') */
        float lead =
            cases[i][0] == 'a' ? iui_codepoint_width_vec('a', FONT_H) : 0.f;
        ASSERT_NEAR(width, lead + box, 0.f);
        free(exact);
    }

    /* The field reads a cut-short sequence without leaving its buffer */
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    char *field = malloc(5);
    ASSERT_NOT_NULL(field);
    memcpy(field, "ab\xE4\xB8", 5);
    iui_edit_state state = {.cursor = 3};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 320, 200, IUI_WINDOW_PINNED);
    iui_textfield(ctx, field, 5, &state, &(iui_textfield_options) {0});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(state.cursor, 2u); /* the caret leaves the cut-short unit */
    free(field);
    free(buffer);
    PASS();
}
#endif

/* The path points a vector-font draw produced */
static float g_path_sum;
static unsigned g_path_points;

static void path_point(float x, float y, void *user)
{
    (void) user;
    g_path_sum += x * 31.f + y;
    g_path_points++;
}

static void path_curve(float x1,
                       float y1,
                       float x2,
                       float y2,
                       float x3,
                       float y3,
                       void *user)
{
    path_point(x1, y1, user);
    path_point(x2, y2, user);
    path_point(x3, y3, user);
}

static void path_stroke(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
}

/* The vector font draws the fallback glyph's path for any code point outside
 * it: the same points as code point 0, one glyph per code point
 */
static void test_text_vector_fallback_draws_box(void)
{
    TEST(text_vector_fallback_draws_box);
    static const iui_vector_t vector = {.path_move = path_point,
                                        .path_line = path_point,
                                        .path_curve = path_curve,
                                        .path_stroke = path_stroke};
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->vector = &vector;

    g_path_sum = 0.f;
    g_path_points = 0;
    iui_draw_text_vec(ctx, 10.f, 10.f, "\x01", 0xFFFFFFFF);
    float box_sum = g_path_sum;
    unsigned box_points = g_path_points;
    ASSERT_TRUE(box_points > 0);

    const char *outside[] = {"\xC3\xA9", "\xE4\xB8\xAD", "\xF0\x9F\x98\x80"};
    for (size_t i = 0; i < 3; i++) {
        g_path_sum = 0.f;
        g_path_points = 0;
        iui_draw_text_vec(ctx, 10.f, 10.f, outside[i], 0xFFFFFFFF);
        ASSERT_EQ(g_path_points, box_points);
        ASSERT_NEAR(g_path_sum, box_sum, 0.f);
    }
    free(buffer);
    PASS();
}

/* The 5x7 bitmap font draws one '?' per byte of a multibyte sequence, and
 * measures the same advance
 */
static void test_text_bitmap_fallback_per_byte(void)
{
    TEST(text_bitmap_fallback_per_byte);
    ASSERT_NEAR(iui_font5x7_text_width("\xC3\xA9", NULL),
                iui_font5x7_text_width("??", NULL), 0.f);
    ASSERT_NEAR(iui_font5x7_text_width("\xF0\x9F\x98\x80", NULL),
                4.f * IUI_FONT5X7_ADVANCE * IUI_FONT5X7_DOT, 0.f);

    iui_sw_surface_t a = {0}, b = {0};
    ASSERT_TRUE(iui_sw_surface_resize(&a, 64, 24, 1.f));
    ASSERT_TRUE(iui_sw_surface_resize(&b, 64, 24, 1.f));
    iui_sw_surface_begin(&a, 0xFF000000);
    iui_sw_surface_begin(&b, 0xFF000000);
    iui_font5x7_draw_text(0.f, 0.f, "\xC3\xA9", 0xFFFFFFFF, &a);
    iui_font5x7_draw_text(0.f, 0.f, "??", 0xFFFFFFFF, &b);
    ASSERT_TRUE(memcmp(a.pixels, b.pixels, (size_t) 64 * 24 * 4) == 0);
    iui_sw_surface_free(&a);
    iui_sw_surface_free(&b);
    PASS();
}

void run_text_tests(void)
{
    SECTION_BEGIN("Text Support");
    test_text_edits_by_code_point();
    test_text_fallback_glyph();
    test_text_vector_fallback_draws_box();
    test_text_bitmap_fallback_per_byte();
#if defined(CONFIG_MODULE_INPUT)
    test_text_truncated_sequences_stay_inside();
#endif
    SECTION_END();
}
