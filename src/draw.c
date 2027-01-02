#include "internal.h"

#include <float.h>
#include <limits.h>
#include <stddef.h>

/* Ink-bounds tracking */

void iui_ink_bounds_reset(iui_context *ctx)
{
    if (!ctx)
        return;
    ctx->ink_bounds.min_x = FLT_MAX;
    ctx->ink_bounds.min_y = FLT_MAX;
    ctx->ink_bounds.max_x = -FLT_MAX;
    ctx->ink_bounds.max_y = -FLT_MAX;
    ctx->ink_bounds.valid = false;
}

/* Report whether any of the box reaches the clip, and grow the bounds. Reset
 * initializes them to FLT_MAX/-FLT_MAX so the first extend wins all comparisons
 * without a 'valid' branch (cheaper on Arm Cortex-M).
 */
static bool ink_bounds_grow(iui_context *ctx,
                            float x,
                            float y,
                            float w,
                            float h)
{
    float x1 = x + w, y1 = y + h;
    if (iui_clip_misses(ctx, x, y, x1, y1))
        return false;
    if (!ctx->ink_bounds.enabled)
        return true;

    /* Reject NaN/Inf early: NaN silently fails all comparisons (leaving bounds
     * untouched) and Inf corrupts the bounding box geometry. isfinite() is C99
     * <math.h>, typically a compiler builtin on ARM.
     */
    if (!isfinite(x) || !isfinite(y) || !isfinite(x1) || !isfinite(y1))
        return true;

    /* Normalize: handle negative width/height */
    if (w < 0) {
        float t = x;
        x = x1;
        x1 = t;
    }
    if (h < 0) {
        float t = y;
        y = y1;
        y1 = t;
    }

    /* Only the part inside the active clip reaches the target */
    const iui_ink_bounds_t *ink = &ctx->ink_bounds;
    if (x < ink->clip_x0)
        x = ink->clip_x0;
    if (y < ink->clip_y0)
        y = ink->clip_y0;
    if (x1 > ink->clip_x1)
        x1 = ink->clip_x1;
    if (y1 > ink->clip_y1)
        y1 = ink->clip_y1;
    if (x >= x1 || y >= y1)
        return true;

    if (x < ctx->ink_bounds.min_x)
        ctx->ink_bounds.min_x = x;
    if (y < ctx->ink_bounds.min_y)
        ctx->ink_bounds.min_y = y;
    if (x1 > ctx->ink_bounds.max_x)
        ctx->ink_bounds.max_x = x1;
    if (y1 > ctx->ink_bounds.max_y)
        ctx->ink_bounds.max_y = y1;
    ctx->ink_bounds.valid = true;
    return true;
}

/* Count the primitive and grow the bounds for it */
bool iui_ink_bounds_extend(iui_context *ctx, float x, float y, float w, float h)
{
    /* Every box, line, circle and arc the library draws passes here */
    ctx->draw_count++;
    return ink_bounds_grow(ctx, x, y, w, h);
}

void iui_ink_bounds_enable(iui_context *ctx, bool enable)
{
    if (!ctx)
        return;
    ctx->ink_bounds.enabled = enable;
    if (enable)
        iui_ink_bounds_reset(ctx);
}

bool iui_ink_bounds_get(const iui_context *ctx, iui_rect_t *out)
{
    if (!ctx || !ctx->ink_bounds.enabled || !ctx->ink_bounds.valid || !out)
        return false;
    out->x = ctx->ink_bounds.min_x;
    out->y = ctx->ink_bounds.min_y;
    out->width = ctx->ink_bounds.max_x - ctx->ink_bounds.min_x;
    out->height = ctx->ink_bounds.max_y - ctx->ink_bounds.min_y;
    return true;
}

#if IUI_TEXT_CACHE_SIZE > 0

/* Hash @text and measure its length in one pass.
 *
 * Returns false when the text is too long to be a cache key. font_height bits
 * are mixed in because typography paths temporarily change ctx->font_height, so
 * with the vector font the same text at different sizes must not share an
 * entry.
 */
static bool text_cache_key(const char *text,
                           float font_height,
                           uint32_t *hash,
                           size_t *len)
{
    uint32_t h = IUI_FNV_OFFSET_BASIS;
    size_t n = 0;
    for (; text[n]; n++) {
        if (n == IUI_TEXT_CACHE_KEY_SIZE - 1)
            return false;
        h = (h ^ (unsigned char) text[n]) * IUI_FNV_PRIME;
    }
    uint32_t fh;
    memcpy(&fh, &font_height, sizeof(fh));
    h ^= fh * 2654435761u; /* Knuth multiplicative hash mixing */
    *hash = h ? h : 1;
    *len = n;
    return true;
}

/* The cache keeps up to IUI_TEXT_CACHE_SIZE entries, any text in any entry: an
 * open-addressing index of four times as many slots maps a hash to its entry. A
 * new text replaces an entry that the current frame has not used, found by a
 * clock hand. Once a frame draws more distinct texts than the cache holds, the
 * rest are measured uncached, so the texts that are cached stay cached instead
 * of evicting each other in turn.
 */
#define TEXT_CACHE_INDEX_MASK (IUI_TEXT_CACHE_INDEX_SIZE - 1)

/* Index slot holding the entry for @text, or the empty slot ending its probe
 * sequence. *@found tells which.
 */
static unsigned text_cache_find(const iui_text_cache_state *cache,
                                const char *text,
                                size_t len,
                                uint32_t hash,
                                float font_height,
                                bool *found)
{
    unsigned slot = hash & TEXT_CACHE_INDEX_MASK;
    for (; cache->index[slot]; slot = (slot + 1) & TEXT_CACHE_INDEX_MASK) {
        const iui_text_cache_entry *entry =
            &cache->entries[cache->index[slot] - 1];
        if (entry->hash == hash && entry->font_height == font_height &&
            memcmp(entry->text, text, len + 1) == 0) {
            *found = true;
            return slot;
        }
    }
    *found = false;
    return slot;
}

/* Drop entry @e from the index, shifting later members of its probe sequence
 * back so that no lookup stops early at the hole.
 */
static void text_cache_unindex(iui_text_cache_state *cache, unsigned e)
{
    unsigned hole = cache->entries[e].hash & TEXT_CACHE_INDEX_MASK;
    while (cache->index[hole] != e + 1)
        hole = (hole + 1) & TEXT_CACHE_INDEX_MASK;
    unsigned slot = hole;
    for (;;) {
        slot = (slot + 1) & TEXT_CACHE_INDEX_MASK;
        if (!cache->index[slot])
            break;
        unsigned home =
            cache->entries[cache->index[slot] - 1].hash & TEXT_CACHE_INDEX_MASK;
        /* An entry whose home lies cyclically in (hole, slot] stays put */
        if (((slot - home) & TEXT_CACHE_INDEX_MASK) <
            ((slot - hole) & TEXT_CACHE_INDEX_MASK))
            continue;
        cache->index[hole] = cache->index[slot];
        hole = slot;
    }
    cache->index[hole] = 0;
}

/* Entry to replace: the next one from the clock hand that this frame has not
 * used.
 *
 * Returns -1 when the frame uses them all, and remembers that until the frame
 * ends so that later misses do not scan again.
 */
static int text_cache_victim(iui_text_cache_state *cache)
{
    if (cache->full)
        return -1;
    for (unsigned n = 0; n < IUI_TEXT_CACHE_SIZE; n++) {
        unsigned e = cache->hand;
        cache->hand = (uint8_t) ((e + 1) & (IUI_TEXT_CACHE_SIZE - 1));
        if (cache->entries[e].frame != cache->frame)
            return (int) e;
    }
    cache->full = true;
    return -1;
}

#endif /* IUI_TEXT_CACHE_SIZE > 0 */

/* Text Width and Drawing */
float iui_get_text_width(iui_context *ctx, const char *text)
{
    if (!ctx || !text)
        return 0.f;

#if IUI_TEXT_CACHE_SIZE == 0
    return iui_text_is_raster(ctx)
               ? ctx->renderer.text_width(text, ctx->renderer.user)
               : iui_text_width_vec(text, ctx->font_height);
#else
    iui_text_cache_state *cache = &ctx->text_cache;
    /* A renderer measures without a size, so its widths match at any height */
    float key_height = iui_text_is_raster(ctx) ? 0.f : ctx->font_height;
    uint32_t hash = 0;
    size_t len = 0;
    unsigned slot = 0;
    bool cacheable =
        cache->enabled && text_cache_key(text, key_height, &hash, &len);
    if (cacheable) {
        bool found;
        slot = text_cache_find(cache, text, len, hash, key_height, &found);
        if (found) {
            iui_text_cache_entry *entry =
                &cache->entries[cache->index[slot] - 1];
            entry->frame = cache->frame;
            if (cache->hits < INT_MAX)
                cache->hits++;
            return entry->width;
        }
    }

    float width = iui_text_is_raster(ctx)
                      ? ctx->renderer.text_width(text, ctx->renderer.user)
                      : iui_text_width_vec(text, ctx->font_height);
    if (cache->enabled && cache->misses < INT_MAX)
        cache->misses++;
    if (!cacheable)
        return width;

    int e;
    if (cache->count < IUI_TEXT_CACHE_SIZE) {
        e = cache->count++;
        iui_mark(&ctx->marks.text_cache_entries, cache->count);
    } else {
        /* Keep the texts this frame uses rather than cycling through them */
        e = text_cache_victim(cache);
        if (e < 0)
            return width;
        /* Removing the entry may shift the empty slot found above */
        text_cache_unindex(cache, (unsigned) e);
        bool found;
        slot = text_cache_find(cache, text, len, hash, key_height, &found);
    }
    cache->index[slot] = (uint8_t) (e + 1);
    iui_text_cache_entry *entry = &cache->entries[e];
    entry->hash = hash;
    entry->font_height = key_height;
    entry->width = width;
    entry->frame = cache->frame;
    memcpy(entry->text, text, len + 1);
    return width;
#endif /* IUI_TEXT_CACHE_SIZE == 0 */
}

/* Get width of a Unicode codepoint. Uses renderer callback if available,
 * otherwise falls back to built-in vector font.
 *
 * Note: For custom renderers, this measures single codepoints independently.
 * Fonts with kerning may show slight cursor drift vs rendered text. For the
 * built-in vector font (no kerning), width accumulation is exact.
 */
float iui_get_codepoint_width(iui_context *ctx, uint32_t cp)
{
    if (iui_text_is_raster(ctx)) {
        char text[5];
        text[iui_utf8_encode(cp, text)] = '\0';
        return ctx->renderer.text_width(text, ctx->renderer.user);
    }
    return iui_codepoint_width_vec(cp, ctx->font_height);
}

float iui_text_line_height(const iui_context *ctx)
{
    return iui_text_is_raster(ctx) ? ctx->font_height
                                   : iui_text_height_vec(ctx->font_height);
}

void iui_internal_draw_text_w(iui_context *ctx,
                              float x,
                              float y,
                              const char *text,
                              float width,
                              uint32_t color)
{
    if (!text)
        return;
    ctx->draw_count++; /* once per text, whatever the bounds do */

    /* The text box is (x, y) to (x + width, y + font height) for raster text,
     * and as tall as the glyphs (iui_text_height_vec()) for vector text, whose
     * strokes reach past it by half the pen width, plus up to a pixel where the
     * baseline and the glyph points snap to whole pixels.
     */
    if (*text) {
        float pad = 0.f, rows = ctx->font_height;
        if (!iui_text_is_raster(ctx)) {
            pad = iui_text_pen_width_vec(ctx->font_height) * .5f + 1.f;
            rows = iui_text_height_vec(ctx->font_height);
        }
        float top = y - pad, bottom = y + rows + pad;

        /* Text runs right from x when the width is not known, so only its left
         * edge counts then
         */
        if (iui_clip_misses(ctx, x - pad, top,
                            width >= 0.f ? x + width + pad : INFINITY, bottom))
            return;
        if (ctx->ink_bounds.enabled) {
            if (width < 0.f) {
                /* Text is clipped at the clip's right edge. When the box from
                 * (x, y) to that edge is already inside the bounds, the width
                 * cannot grow them, so skip measuring it.
                 */
                const iui_ink_bounds_t *ink = &ctx->ink_bounds;
                float x0 = fmaxf(x - pad, ink->clip_x0);
                float y0 = fmaxf(top, ink->clip_y0);
                float y1 = fminf(bottom, ink->clip_y1);
                if (!(ink->valid && x0 >= ink->min_x && y0 >= ink->min_y &&
                      ink->clip_x1 <= ink->max_x && y1 <= ink->max_y))
                    width = iui_get_text_width(ctx, text);
            }
            if (width >= 0.f)
                ink_bounds_grow(ctx, x - pad, top, width + 2.f * pad,
                                bottom - top);
        }
    }

    if (iui_text_is_raster(ctx))
        ctx->renderer.draw_text(x, y, text, color, ctx->renderer.user);
    else
        iui_draw_text_vec(ctx, x, y, text, color);
}

void draw_align_text(iui_context *ctx,
                     const iui_rect_t *rect,
                     const char *text,
                     uint32_t srgb_color,
                     iui_text_alignment_t alignment)
{
    if (alignment == IUI_ALIGN_LEFT) {
        iui_internal_draw_text(ctx, rect->x, rect->y, text, srgb_color);
        return;
    }
    float text_width = iui_get_text_width(ctx, text);
    float x = alignment == IUI_ALIGN_RIGHT
                  ? rect->x + rect->width - text_width
                  : rect->x + rect->width * .5f - text_width * .5f;
    iui_internal_draw_text_w(ctx, x, rect->y, text, text_width, srgb_color);
}

/* Text rendering - always available regardless of MODULE_BASIC */

/* Format into the context string buffer, truncating to its size. A format
 * without conversions is already the text, so it is used as is.
 */
static const char *text_vformat(iui_context *ctx, const char *fmt, va_list ap)
{
    if (!strchr(fmt, '%'))
        return fmt;
#ifdef CONFIG_FEATURE_PRINTF
    int written =
        vsnprintf(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, fmt, ap);
    if (written < 0)
        ctx->string_buffer[0] = '\0';
    if (written >= IUI_STRING_BUFFER_SIZE)
#else
    size_t written =
        iui_vformat(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, fmt, ap);
    if (written >= IUI_STRING_BUFFER_SIZE)
#endif
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_STRING_BUFFER);
    return ctx->string_buffer;
}

void iui_text(iui_context *ctx,
              iui_text_alignment_t alignment,
              const char *string,
              ...)
{
    if (!ctx || !ctx->current_window || !string)
        return;

    va_list args;
    va_start(args, string);
    const char *text = text_vformat(ctx, string, args);
    va_end(args);

    /* MD3: Use on_surface for body text */
    draw_align_text(ctx, &ctx->layout, text, ctx->colors.on_surface, alignment);
}

#ifdef CONFIG_FEATURE_TYPOGRAPHY
/* Font size of each iui_text_style_t in the typography scale */
static float text_style_size(const iui_typography_scale *t,
                             iui_text_style_t style)
{
    static const size_t offsets[] = {
        [IUI_TEXT_HEADLINE_SMALL] =
            offsetof(iui_typography_scale, headline_small),
        [IUI_TEXT_TITLE_LARGE] = offsetof(iui_typography_scale, title_large),
        [IUI_TEXT_TITLE_MEDIUM] = offsetof(iui_typography_scale, title_medium),
        [IUI_TEXT_TITLE_SMALL] = offsetof(iui_typography_scale, title_small),
        [IUI_TEXT_BODY_LARGE] = offsetof(iui_typography_scale, body_large),
        [IUI_TEXT_BODY_MEDIUM] = offsetof(iui_typography_scale, body_medium),
        [IUI_TEXT_BODY_SMALL] = offsetof(iui_typography_scale, body_small),
        [IUI_TEXT_LABEL_LARGE] = offsetof(iui_typography_scale, label_large),
        [IUI_TEXT_LABEL_MEDIUM] = offsetof(iui_typography_scale, label_medium),
        [IUI_TEXT_LABEL_SMALL] = offsetof(iui_typography_scale, label_small),
    };
    float size;
    memcpy(&size, (const char *) t + offsets[style], sizeof(size));
    return size;
}
#endif

void iui_text_styled(iui_context *ctx,
                     iui_text_style_t style,
                     iui_text_alignment_t alignment,
                     const char *string,
                     ...)
{
    if (!ctx || !ctx->current_window || !string ||
        (unsigned) style > IUI_TEXT_LABEL_SMALL)
        return;

    va_list args;
    va_start(args, string);
    const char *text = text_vformat(ctx, string, args);
    va_end(args);

#ifdef CONFIG_FEATURE_TYPOGRAPHY
    /* Draw at the style's size, then advance by its line height */
    float size = text_style_size(&ctx->typography, style);
    float original_height = ctx->font_height;
    ctx->font_height = size;
    draw_align_text(ctx, &ctx->layout, text, ctx->colors.on_surface, alignment);
    ctx->layout.y += iui_text_line_height(ctx) * 1.2f;
    ctx->font_height = original_height;
#else
    /* Without the type scale every style is body text, like iui_text() */
    draw_align_text(ctx, &ctx->layout, text, ctx->colors.on_surface, alignment);
#endif
}

/* Dividers and separators - always available regardless of MODULE_BASIC */

void iui_divider(iui_context *ctx)
{
    if (!ctx || !ctx->current_window)
        return;

    /* MD3: 8dp vertical margin above */
    ctx->layout.y += 8.f;

    /* MD3: 1dp height, outline_variant color */
    float w = ctx->layout.width;

    /* Guard against negative width in narrow containers */
    if (w > 0.f) {
        iui_emit_box(ctx, (iui_rect_t) {ctx->layout.x, ctx->layout.y, w, 1.f},
                     0.f, ctx->colors.outline_variant);
    }

    /* MD3: 8dp vertical margin below (advance by 1dp line + 8dp margin) */
    ctx->layout.y += 1.f + 8.f;
}

/* Drawing Helper: Rectangle Outline */

void iui_draw_rect_outline(iui_context *ctx,
                           iui_rect_t rect,
                           float width,
                           uint32_t color)
{
    /* Top */
    iui_emit_box(ctx, (iui_rect_t) {rect.x, rect.y, rect.width, width}, 0.f,
                 color);
    /* Bottom */
    iui_emit_box(
        ctx,
        (iui_rect_t) {rect.x, rect.y + rect.height - width, rect.width, width},
        0.f, color);

    /* Left */
    iui_emit_box(ctx, (iui_rect_t) {rect.x, rect.y, width, rect.height}, 0.f,
                 color);
    /* Right */
    iui_emit_box(
        ctx,
        (iui_rect_t) {rect.x + rect.width - width, rect.y, width, rect.height},
        0.f, color);
}

void iui_draw_round_outline(iui_context *ctx,
                            iui_rect_t rect,
                            float corner,
                            float width,
                            uint32_t color,
                            uint32_t fill)
{
    if (ctx->renderer.draw_arc) {
        /* Straight edges between the corners, then one arc per corner. The ink
         * bounds grow by the stroke width so the corner pixels the arcs stroke
         * outside @rect are covered, and by the arcs of a corner larger than
         * half of a side, which reach past the opposite edge. A shape wholly
         * outside the clip draws none of its parts.
         */
        float padx = width + fmaxf(0.f, 2 * corner - rect.width);
        float pady = width + fmaxf(0.f, 2 * corner - rect.height);
        if (!iui_ink_bounds_extend(ctx, rect.x - padx, rect.y - pady,
                                   rect.width + 2 * padx,
                                   rect.height + 2 * pady))
            return;
        float x0 = rect.x, y0 = rect.y;
        float x1 = rect.x + rect.width, y1 = rect.y + rect.height;
        float inner_w = rect.width - 2 * corner;
        float inner_h = rect.height - 2 * corner;
        iui_emit_box(ctx, (iui_rect_t) {x0 + corner, y0, inner_w, width}, 0.f,
                     color);
        iui_emit_box(ctx,
                     (iui_rect_t) {x0 + corner, y1 - width, inner_w, width},
                     0.f, color);
        iui_emit_box(ctx, (iui_rect_t) {x0, y0 + corner, width, inner_h}, 0.f,
                     color);
        iui_emit_box(ctx,
                     (iui_rect_t) {x1 - width, y0 + corner, width, inner_h},
                     0.f, color);
        iui_draw_arc_soft(ctx, x0 + corner, y0 + corner, corner, IUI_PI,
                          1.5f * IUI_PI, width, color);
        iui_draw_arc_soft(ctx, x1 - corner, y0 + corner, corner, 1.5f * IUI_PI,
                          2.f * IUI_PI, width, color);
        iui_draw_arc_soft(ctx, x1 - corner, y1 - corner, corner, 0.f,
                          0.5f * IUI_PI, width, color);
        iui_draw_arc_soft(ctx, x0 + corner, y1 - corner, corner, 0.5f * IUI_PI,
                          IUI_PI, width, color);
    } else if (fill) {
        /* Outline-colored shape with the fill inset by the stroke width */
        iui_emit_box(ctx, rect, corner, color);
        iui_rect_t inner = rect;
        expand_rect(&inner, -width);
        iui_emit_box(ctx, inner, corner > width ? corner - width : 0.f, fill);
    } else {
        /* No arcs and nothing to inset over: square edges */
        iui_draw_rect_outline(ctx, rect, width, color);
    }
}

/* Boxes standing in for an absent vector primitive: n + 1 squares along a line
 * or an arc, each as wide as the stroke or as long as the step between two of
 * them, so the run has no gaps. Capped so that a big shape stays cheap, at the
 * price of bigger squares; the squares overlap, so a translucent color shows
 * darker joins.
 *
 * Returns -1 for a length that is not sane.
 */
#define IUI_FALLBACK_STEPS 48

static int run_steps(float length, float width, float *side)
{
    if (!(length <= 65536.f))
        return -1;
    float w = fmaxf(width, 1.f), steps = length / w;
    int n = steps < IUI_FALLBACK_STEPS ? (int) steps + 1 : IUI_FALLBACK_STEPS;
    *side = fmaxf(w, length / (float) n);
    return n;
}

static void emit_square(iui_context *ctx,
                        float x,
                        float y,
                        float side,
                        uint32_t color)
{
    iui_emit_box(ctx,
                 (iui_rect_t) {x - side * 0.5f, y - side * 0.5f, side, side},
                 0.f, color);
}

/* Internal: Draw line with fallback to box */
void iui_draw_line_soft(iui_context *ctx,
                        float x0,
                        float y0,
                        float x1,
                        float y1,
                        float width,
                        uint32_t color)
{
    if (iui_draw_line(ctx, x0, y0, x1, y1, width, color))
        return;
    float dx = x1 - x0, dy = y1 - y0;
    if (dx * dx + dy * dy < 0.01f)
        return;

    /* Horizontal and vertical lines are one box */
    if (fabsf(dy) < 0.1f) {
        iui_emit_box(
            ctx,
            (iui_rect_t) {fminf(x0, x1), y0 - width * 0.5f, fabsf(dx), width},
            0.f, color);
    } else if (fabsf(dx) < 0.1f) {
        iui_emit_box(
            ctx,
            (iui_rect_t) {x0 - width * 0.5f, fminf(y0, y1), width, fabsf(dy)},
            0.f, color);
    } else {
        /* A diagonal is a run of squares: the box has no rotation */
        float side;
        int n = run_steps(fmaxf(fabsf(dx), fabsf(dy)), width, &side);
        for (int i = 0; i <= n; i++)
            emit_square(ctx, x0 + dx * i / n, y0 + dy * i / n, side, color);
    }
}

/* Internal: Draw circle with fallback to box */
void iui_draw_circle_soft(iui_context *ctx,
                          float cx,
                          float cy,
                          float radius,
                          uint32_t fill_color,
                          uint32_t stroke_color,
                          float stroke_width)
{
    if (iui_draw_circle(ctx, cx, cy, radius, fill_color, stroke_color,
                        stroke_width))
        return;
    /* A filled and stroked circle is the disc with the ring drawn over it */
    if (fill_color)
        iui_emit_box(
            ctx,
            (iui_rect_t) {cx - radius, cy - radius, radius * 2.f, radius * 2.f},
            radius, fill_color);
    if (stroke_color && (!fill_color || stroke_width > 0.f))
        iui_draw_arc_soft(ctx, cx, cy,
                          fmaxf(radius - stroke_width * 0.5f, 0.5f), 0.f,
                          2.f * IUI_PI, stroke_width, stroke_color);
}

/* Internal: Draw arc with fallback to box */
void iui_draw_arc_soft(iui_context *ctx,
                       float cx,
                       float cy,
                       float radius,
                       float start_angle,
                       float end_angle,
                       float width,
                       uint32_t color)
{
    if (iui_draw_arc(ctx, cx, cy, radius, start_angle, end_angle, width, color))
        return;
    if (!(radius > 0.f) || !(end_angle > start_angle))
        return;

    /* A run of squares along the arc */
    float span = end_angle - start_angle, side;
    int n = run_steps(span * radius, width, &side);
    for (int i = 0; i <= n; i++) {
        float a = start_angle + span * i / n;
        emit_square(ctx, cx + cosf(a) * radius, cy + sinf(a) * radius, side,
                    color);
    }
}

/* Vector Drawing Primitives */

bool iui_has_vector_primitives(const iui_context *ctx)
{
    if (!ctx)
        return false;
    return ctx->renderer.draw_line || ctx->renderer.draw_circle ||
           ctx->renderer.draw_arc;
}

bool iui_draw_line(iui_context *ctx,
                   float x0,
                   float y0,
                   float x1,
                   float y1,
                   float width,
                   uint32_t color)
{
    if (!ctx || !ctx->renderer.draw_line)
        return false;
    float hw = width * 0.5f;
    if (iui_ink_bounds_extend(ctx, fminf(x0, x1) - hw, fminf(y0, y1) - hw,
                              fabsf(x1 - x0) + width, fabsf(y1 - y0) + width))
        ctx->renderer.draw_line(x0, y0, x1, y1, width, color,
                                ctx->renderer.user);
    return true;
}

bool iui_draw_circle(iui_context *ctx,
                     float cx,
                     float cy,
                     float radius,
                     uint32_t fill_color,
                     uint32_t stroke_color,
                     float stroke_width)
{
    if (!ctx || !ctx->renderer.draw_circle)
        return false;
    float outer = radius + stroke_width;
    if (iui_ink_bounds_extend(ctx, cx - outer, cy - outer, outer * 2.f,
                              outer * 2.f))
        ctx->renderer.draw_circle(cx, cy, radius, fill_color, stroke_color,
                                  stroke_width, ctx->renderer.user);
    return true;
}

bool iui_draw_arc(iui_context *ctx,
                  float cx,
                  float cy,
                  float radius,
                  float start_angle,
                  float end_angle,
                  float width,
                  uint32_t color)
{
    if (!ctx)
        return false;

    /* An angle with no direction draws nothing, whatever the renderer does. The
     * primitive counts as handled, so callers do not fall back to a box.
     */
    if (!isfinite(start_angle) || !isfinite(end_angle))
        return true;
    if (!ctx->renderer.draw_arc)
        return false;
    float outer = radius + width * 0.5f;
    if (iui_ink_bounds_extend(ctx, cx - outer, cy - outer, outer * 2.f,
                              outer * 2.f))
        ctx->renderer.draw_arc(cx, cy, radius, start_angle, end_angle, width,
                               color, ctx->renderer.user);
    return true;
}

/* Component state helper implementations */

/* iui_visible_reaches() at @pos, reusing @hovered, its result at the pointer,
 * when @pos is the pointer position: press and release points almost always
 * are, and the surface layer walk is then made once.
 */
static bool reaches_or_hover(const iui_context *ctx,
                             const iui_rect_t *visible,
                             iui_vec2 pos,
                             bool hovered)
{
    if (pos.x == ctx->mouse_pos.x && pos.y == ctx->mouse_pos.y)
        return hovered;
    return iui_visible_reaches(ctx, visible, pos);
}

iui_state_t iui_get_component_state(iui_context *ctx,
                                    iui_rect_t bounds,
                                    bool disabled)
{
    if (!ctx)
        return IUI_STATE_DEFAULT;
    if (disabled)
        return IUI_STATE_DISABLED;

    /* Blocked when a modal is open and this widget is not part of the top modal
     * owner's content, when a surface drawn above this widget last frame
     * (standard sheet, drawer) covers the point, or when the clip hides it. A
     * press is tested where it was pressed, since the pointer may have moved on
     * before the frame ran; hover follows the pointer. The modal and clip
     * checks are shared by every point, so they are made once.
     */
    if (iui_modal_blocks_input(ctx))
        return IUI_STATE_DEFAULT;
    iui_rect_t visible = iui_clip_visible(ctx, bounds);
    bool hovered = iui_visible_reaches(ctx, &visible, ctx->mouse_pos);
    bool pressed =
        (ctx->mouse_pressed & IUI_MOUSE_LEFT) &&
        reaches_or_hover(ctx, &visible, ctx->left_press_pos, hovered);

    /* Not blocked, so a drawing owner is the top one. The click released this
     * frame is judged by where it was pressed and released, not by later input
     * in the same frame.
     */
    if (ctx->modal.rendering > 0 && (ctx->mouse_released & IUI_MOUSE_LEFT))
        iui_modal_note_inside(
            ctx,
            reaches_or_hover(ctx, &visible, ctx->left_release_press_pos,
                             hovered),
            reaches_or_hover(ctx, &visible, ctx->left_release_pos, hovered));

    if (pressed)
        return IUI_STATE_PRESSED;
    return hovered ? IUI_STATE_HOVERED : IUI_STATE_DEFAULT;
}

/* MD3 State Layers and Shadows */

/* MD3 Elevation Shadow System
 *
 * Multi-layer shadow rendering following Material Design 3 guidelines
 *
 * Material Design 3 shadows consist of two components:
 * 1. Key shadow (umbra): Directional shadow from light source above
 * - Has vertical offset (light from top)
 * - Sharp edges, high contrast
 * - Creates primary depth perception
 *
 * 2. Ambient shadow (penumbra): Omnidirectional diffuse shadow
 * - No offset, only expansion
 * - Soft edges, low contrast
 * - Creates subtle depth around edges
 *
 * Shadow parameters per elevation level (dp values from MD3 spec):
 * - elevation_0: No shadow (flat)
 * - elevation_1: key=1dp, ambient=1dp (cards, chips)
 * - elevation_2: key=2dp, ambient=1dp (buttons, FAB at rest)
 * - elevation_3: key=4dp, ambient=2dp (menus, dialogs)
 * - elevation_4: key=6dp, ambient=3dp (navigation drawers)
 * - elevation_5: key=8dp, ambient=4dp (modals, FAB pressed)
 */

#ifdef CONFIG_FEATURE_SHADOWS

/* Shadow configuration constants defined in iui-spec.h */

/* Per-level shadow parameters (key_offset, key_spread, ambient_spread)
 *
 * Based on MD3 elevation dp values scaled for typical UI
 */
static const float iui_shadow_params[][3] = {
    {0.0f, 0.0f, 0.0f}, /* elevation_0: no shadow */
    {1.5f, 1.0f, 1.0f}, /* elevation_1: subtle (cards) */
    {3.0f, 1.5f, 1.5f}, /* elevation_2: medium (buttons) */
    {5.0f, 2.5f, 2.0f}, /* elevation_3: pronounced (dialogs) */
    {7.0f, 3.5f, 2.5f}, /* elevation_4: high (drawers) */
    {9.0f, 4.5f, 3.0f}, /* elevation_5: maximum (modals) */
};

/* Alpha falloff weights for multi-layer rendering (outer to inner) */
static const float iui_shadow_key_weights[] = {0.45f, 0.35f, 0.20f};
static const float iui_shadow_ambient_weights[] = {0.6f, 0.4f};

/* The layer loops read one weight per layer */
IUI_CAPACITY_CHECK_(shadow_key_layers,
                    (IUI_SHADOW_KEY_LAYERS) >= 0 &&
                        (IUI_SHADOW_KEY_LAYERS) <= 3);
IUI_CAPACITY_CHECK_(shadow_ambient_layers,
                    (IUI_SHADOW_AMBIENT_LAYERS) >= 0 &&
                        (IUI_SHADOW_AMBIENT_LAYERS) <= 2);

void iui_draw_shadow(iui_context *ctx,
                     iui_rect_t bounds,
                     float corner_radius,
                     iui_elevation_t level)
{
    if (!ctx)
        return;

    /* Clamp level to valid range */
    int lv = (int) level; /* the enum may be unsigned: compare as int */
    if (lv < (int) IUI_ELEVATION_0)
        level = IUI_ELEVATION_0;
    if (level > IUI_ELEVATION_5)
        level = IUI_ELEVATION_5;
    if (level == IUI_ELEVATION_0)
        return;

    /* Get shadow color from theme (strip alpha, apply own alpha) */
    uint32_t shadow_rgb = ctx->colors.shadow & 0x00FFFFFF;

    /* Get parameters for this elevation level */
    float key_offset = iui_shadow_params[level][0];
    float key_spread = iui_shadow_params[level][1];
    float ambient_spread = iui_shadow_params[level][2];

    /* Render ambient shadow (omnidirectional, no offset)
     *
     * Draws first (furthest back) to create soft halo effect
     */
    for (int i = 0; i < IUI_SHADOW_AMBIENT_LAYERS; i++) {
        /* Outer layers have more spread, less alpha */
        float layer_factor = (float) (IUI_SHADOW_AMBIENT_LAYERS - i) /
                             (float) IUI_SHADOW_AMBIENT_LAYERS;
        float spread = ambient_spread * (1.0f + layer_factor * 0.5f);
        float alpha = IUI_SHADOW_AMBIENT_ALPHA * iui_shadow_ambient_weights[i];

        uint8_t alpha_byte = (uint8_t) (alpha * 255.f + 0.5f);
        if (alpha_byte == 0)
            continue;

        uint32_t color = shadow_rgb | ((uint32_t) alpha_byte << 24);
        iui_rect_t rect = {
            .x = bounds.x - spread,
            .y = bounds.y - spread,
            .width = bounds.width + spread * 2.f,
            .height = bounds.height + spread * 2.f,
        };

        iui_emit_box(ctx, rect, corner_radius + spread * 0.5f, color);
    }

    /* Render key shadow (directional, offset down)
     *
     * Light source is above, so shadow falls below with slight right offset
     */
    for (int i = 0; i < IUI_SHADOW_KEY_LAYERS; i++) {
        /* Outer layers: more offset/spread, less alpha */
        float layer_factor =
            (float) (IUI_SHADOW_KEY_LAYERS - i) / (float) IUI_SHADOW_KEY_LAYERS;
        float offset_y = key_offset * layer_factor;
        float offset_x = offset_y * 0.15f; /* Slight horizontal offset */
        float spread = key_spread * layer_factor;
        float alpha = IUI_SHADOW_KEY_ALPHA * iui_shadow_key_weights[i];

        uint8_t alpha_byte = (uint8_t) (alpha * 255.f + 0.5f);
        if (alpha_byte == 0)
            continue;

        uint32_t color = shadow_rgb | ((uint32_t) alpha_byte << 24);
        iui_rect_t rect = {
            .x = bounds.x + offset_x - spread * 0.5f,
            .y = bounds.y + offset_y - spread * 0.25f,
            .width = bounds.width + spread,
            .height = bounds.height + spread,
        };

        iui_emit_box(ctx, rect, corner_radius + spread * 0.3f, color);
    }
}

#else /* !CONFIG_FEATURE_SHADOWS */

/* Stub: shadows disabled */
void iui_draw_shadow(iui_context *ctx,
                     iui_rect_t bounds,
                     float corner_radius,
                     iui_elevation_t level)
{
    (void) ctx;
    (void) bounds;
    (void) corner_radius;
    (void) level;
}

#endif /* CONFIG_FEATURE_SHADOWS */

void iui_draw_elevated_box(iui_context *ctx,
                           iui_rect_t bounds,
                           float corner_radius,
                           iui_elevation_t level,
                           uint32_t color)
{
    if (!ctx)
        return;

#ifdef CONFIG_FEATURE_SHADOWS
    /* Draw shadow first (behind the box) */
    iui_draw_shadow(ctx, bounds, corner_radius, level);
#else
    (void) level;
#endif

    /* Draw the box on top */
    iui_emit_box(ctx, bounds, corner_radius, color);
}

void iui_apply_clip(iui_context *ctx)
{
    iui_clip_rect clip = {0, 0, UINT16_MAX, UINT16_MAX};
    if (ctx->clip.depth > 0) {
        iui_rect_t rect = ctx->clip.stack[ctx->clip.depth - 1];
        clip = (iui_clip_rect) {
            iui_float_to_u16(rect.x),
            iui_float_to_u16(rect.y),
            iui_float_to_u16(rect.x + rect.width),
            iui_float_to_u16(rect.y + rect.height),
        };
    }
    iui_ink_bounds_clip(ctx, clip);
    ctx->renderer.set_clip_rect(clip.minx, clip.miny, clip.maxx, clip.maxy,
                                ctx->renderer.user);
}

bool iui_push_clip_unbounded(iui_context *ctx, iui_rect_t rect)
{
    if (!ctx)
        return false;
    if (ctx->clip.depth >= IUI_CLIP_STACK_SIZE) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_CLIP_STACK);
        return false;
    }

    iui_mark(&ctx->marks.clip_depth, ctx->clip.depth + 1);
    ctx->clip.stack[ctx->clip.depth++] = rect;
    iui_apply_clip(ctx);
    return true;
}

/* A NaN anywhere or an infinite origin clips everything: fmaxf() and fminf() in
 * iui_clip_visible() drop a NaN operand, which would widen the clip to the
 * parent's edge. An infinite size still reaches that edge.
 */
static iui_rect_t clip_finite(iui_rect_t rect)
{
    if (isnan(rect.width) || isnan(rect.height) || !isfinite(rect.x) ||
        !isfinite(rect.y))
        return (iui_rect_t) {0};
    return rect;
}

/* Push @rect, or an empty clip if it has no area */
static bool push_clip_area(iui_context *ctx, iui_rect_t rect)
{
    if (!(rect.width > 0.f && rect.height > 0.f))
        rect = (iui_rect_t) {0};
    return iui_push_clip_unbounded(ctx, rect);
}

bool iui_push_clip(iui_context *ctx, iui_rect_t rect)
{
    if (!ctx)
        return false;
    return push_clip_area(ctx, iui_clip_visible(ctx, clip_finite(rect)));
}

bool iui_push_edge_clip(iui_context *ctx, iui_rect_t rect)
{
    if (!ctx)
        return false;
    return push_clip_area(ctx, clip_finite(rect));
}

bool iui_push_screen_clip(iui_context *ctx)
{
    return iui_push_clip_unbounded(
        ctx, (iui_rect_t) {0, 0, (float) UINT16_MAX, (float) UINT16_MAX});
}

void iui_pop_clip(iui_context *ctx)
{
    if (!ctx || ctx->clip.depth <= ctx->window_clip_depth)
        return;

    ctx->clip.depth--;
    iui_apply_clip(ctx);
}
