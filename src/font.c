/* Built-in vector font implementation */

#include "internal.h"

/* Vector font glyph bytecode table (printable ASCII 0x20-0x7E).
 *
 * Format: [left, right, ascent, descent, n_snap_x, n_snap_y, snap_x[],
 * snap_y[], opcodes...]. Coords in 1/64 units; scale = font_height / 64.0f.
 */
static const signed char iui_glyph_table[] = {
#include "glyphs-data.inc"
};

/* clang-format off */
static const uint16_t iui_glyph_offsets[128] = {
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0,    28,   40,   90,   114,
    152,  224,  323,  390,  419,  441,  463,  494,  520,  556,  575,  604,
    622,  666,  691,  736,  780,  809,  860,  919,  944,  1004, 1063, 1109,
    1162, 1183, 1209, 1230, 1288, 1375, 1406, 1455, 1499, 1534, 1572, 1604,
    1655, 1686, 1703, 1731, 1761, 1785, 1821, 1851, 1895, 1931, 1981, 2023,
    2074, 2100, 2128, 2152, 2188, 2212, 2240, 2271, 2296, 2314, 2339, 2363,
    2381, 2417, 2467, 2517, 2561, 2611, 2659, 2693, 2758, 2790, 2826, 2870,
    2900, 2917, 2963, 2995, 3039, 3089, 3139, 3168, 3219, 3252, 3283, 3307,
    3343, 3367, 3399, 3430, 3474, 3491, 3535, 0,
};
/* clang-format on */

const signed char *iui_get_glyph(uint32_t cp)
{
    if (cp < 32 || cp > 126)
        cp = 0;
    return iui_glyph_table + iui_glyph_offsets[cp];
}

int iui_vector_font_ascent(void)
{
    int ascent = 0;
    for (uint32_t cp = 32; cp <= 126; ++cp) {
        const signed char *glyph = iui_get_glyph(cp);
        if (IUI_GLYPH_ASCENT(glyph) > ascent)
            ascent = IUI_GLYPH_ASCENT(glyph);
    }
    return ascent;
}

float iui_text_height_vec(float font_height)
{
    return font_height * (IUI_FONT_EXTENT_UNITS / IUI_FONT_UNITS_PER_EM);
}

float iui_text_pen_width_vec(float font_height)
{
    return fmaxf(font_height / IUI_FONT_PEN_WIDTH_DIVISOR,
                 IUI_FONT_PEN_WIDTH_MIN);
}

static float vector_side_bearing(float scale, float pen)
{
    return fmaxf(pen + scale * IUI_FONT_SIDE_BEARING_EXTRA,
                 scale * IUI_FONT_SIDE_BEARING_MIN);
}

static float glyph_advance(const signed char *glyph, float scale, float side)
{
    return (IUI_GLYPH_RIGHT(glyph) - IUI_GLYPH_LEFT(glyph)) * scale +
           side * 2.f;
}

float iui_text_width_vec(const char *text, float font_height)
{
    if (!text || !isfinite(font_height) || font_height <= 0.f)
        return 0.f;

    float scale = font_height / IUI_FONT_UNITS_PER_EM;
    float side =
        vector_side_bearing(scale, iui_text_pen_width_vec(font_height));
    float width = 0.f;
    size_t len = strlen(text);
    for (size_t pos = 0; pos < len; pos = iui_utf8_next(text, pos, len)) {
        const signed char *glyph =
            iui_get_glyph(iui_utf8_decode(text, pos, len));
        width += glyph_advance(glyph, scale, side);
    }
    return width;
}

float iui_codepoint_width_vec(uint32_t cp, float font_height)
{
    if (!isfinite(font_height) || font_height <= 0.f)
        return 0.f;

    float scale = font_height / IUI_FONT_UNITS_PER_EM;
    float side =
        vector_side_bearing(scale, iui_text_pen_width_vec(font_height));
    return glyph_advance(iui_get_glyph(cp), scale, side);
}

static float snap_px(float value)
{
    return floorf(value + 0.5f);
}

/* Stroke the path and ask the port whether it dropped points (see
 * iui_vector_t.path_overflowed).
 *
 * Returns false if it did.
 */
static bool stroke_path(const iui_vector_t *vector,
                        void *user,
                        float pen,
                        uint32_t color)
{
    vector->path_stroke(pen, color, user);
    return !(vector->path_overflowed && vector->path_overflowed(user));
}

static bool emit_glyph(const iui_vector_t *vector,
                       void *user,
                       const signed char *glyph,
                       iui_vec2 origin,
                       float scale,
                       float pen,
                       uint32_t color)
{
    origin.x -= IUI_GLYPH_LEFT(glyph) * scale;
    const signed char *point = IUI_GLYPH_DRAW(glyph);
    bool in_path = false, ok = true;

    for (;;) {
        switch (*point++) {
        case 'm':
            if (in_path)
                ok &= stroke_path(vector, user, pen, color);
            vector->path_move(snap_px(origin.x + point[0] * scale),
                              snap_px(origin.y + point[1] * scale), user);
            in_path = false;
            point += 2;
            break;
        case 'l':
            vector->path_line(snap_px(origin.x + point[0] * scale),
                              snap_px(origin.y + point[1] * scale), user);
            in_path = true;
            point += 2;
            break;
        case 'c':
            vector->path_curve(snap_px(origin.x + point[0] * scale),
                               snap_px(origin.y + point[1] * scale),
                               snap_px(origin.x + point[2] * scale),
                               snap_px(origin.y + point[3] * scale),
                               snap_px(origin.x + point[4] * scale),
                               snap_px(origin.y + point[5] * scale), user);
            in_path = true;
            point += 6;
            break;
        case 'e':
            return ok & stroke_path(vector, user, pen, color);
        default:
            return ok;
        }
    }
}

bool iui_vector_text_emit(const iui_vector_t *vector,
                          void *user,
                          float x,
                          float y,
                          const char *text,
                          float font_height,
                          int ascent,
                          uint32_t color)
{
    float scale = font_height / IUI_FONT_UNITS_PER_EM;
    float pen = iui_text_pen_width_vec(font_height);
    float side = vector_side_bearing(scale, pen);
    iui_vec2 cursor = {
        .x = snap_px(x),
        .y = snap_px(y + ascent * scale),
    };
    bool ok = true;

    size_t len = strlen(text);
    for (size_t pos = 0; pos < len; pos = iui_utf8_next(text, pos, len)) {
        const signed char *glyph =
            iui_get_glyph(iui_utf8_decode(text, pos, len));
        ok &= emit_glyph(vector, user, glyph,
                         (iui_vec2) {cursor.x + side, cursor.y}, scale, pen,
                         color);
        cursor.x += glyph_advance(glyph, scale, side);
    }
    return ok;
}

void iui_draw_text_vec(iui_context *ctx,
                       float x,
                       float y,
                       const char *text,
                       uint32_t color)
{
    void *user = ctx->renderer.user;
    if (ctx->renderer_text_vec) {
        ctx->renderer_text_vec(x, y, text, ctx->font_height, ctx->font_ascent,
                               color, user);
        return;
    }
    if (!iui_vector_text_emit(ctx->vector, user, x, y, text, ctx->font_height,
                              ctx->font_ascent, color))
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_PATH_POINTS);
}
