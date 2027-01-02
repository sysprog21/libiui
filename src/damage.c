/*
 * Damage rectangles: the regions the application marked as changed.
 *
 * The table holds whole-pixel rectangles on the screen. A rectangle that is
 * already covered is dropped, rectangles that a new one swallows are removed,
 * two merge when their union adds no more area than the new one, and when the
 * table is full the new rectangle joins the one it grows least, so the screen
 * is never repainted whole for lack of room.
 */

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "internal.h"

#ifdef CONFIG_FEATURE_DAMAGE

static float area(iui_rect_t r)
{
    return r.width * r.height;
}

static iui_rect_t rect_union(iui_rect_t a, iui_rect_t b)
{
    float x0 = fminf(a.x, b.x), y0 = fminf(a.y, b.y);
    float x1 = fmaxf(a.x + a.width, b.x + b.width);
    float y1 = fmaxf(a.y + a.height, b.y + b.height);
    return (iui_rect_t) {x0, y0, x1 - x0, y1 - y0};
}

/* @outer holds @inner */
static bool rect_covers(iui_rect_t outer, iui_rect_t inner)
{
    return outer.x <= inner.x && outer.y <= inner.y &&
           outer.x + outer.width >= inner.x + inner.width &&
           outer.y + outer.height >= inner.y + inner.height;
}

static void remove_at(iui_rect_t *tab, size_t *count, size_t i)
{
    tab[i] = tab[--*count];
}

void iui_damage_insert(iui_rect_t *tab, size_t *count, size_t cap, iui_rect_t r)
{
    /* Each pass either ends or removes one stored rectangle, so it is finite */
    for (;;) {
        for (size_t i = 0; i < *count; i++)
            if (rect_covers(tab[i], r))
                return;
        for (size_t i = 0; i < *count;) {
            if (rect_covers(r, tab[i]))
                remove_at(tab, count, i);
            else
                i++;
        }

        /* Merge with the rectangle whose union costs the least, if it adds no
         * more than @r itself; a full table must merge with some rectangle
         */
        size_t best = SIZE_MAX;
        float best_growth = 0.f;
        for (size_t i = 0; i < *count; i++) {
            float growth = area(rect_union(tab[i], r)) - area(tab[i]);
            if (best == SIZE_MAX || growth < best_growth) {
                best = i;
                best_growth = growth;
            }
        }
        if (best != SIZE_MAX && (best_growth <= area(r) || *count >= cap)) {
            r = rect_union(tab[best], r);
            remove_at(tab, count, best);
            continue;
        }
        if (*count < cap)
            tab[(*count)++] = r;
        return;
    }
}

void iui_damage_init(iui_context *ctx, float screen_w, float screen_h)
{
    /* Up to 65535 pixels a side keeps every coordinate exact in a float (areas
     * are not, which only makes a merge choice approximate)
     */
    if (!(screen_w >= 1.f) || !(screen_h >= 1.f) || !(screen_w <= 65535.f) ||
        !(screen_h <= 65535.f))
        return;
    ctx->damage.screen_w = floorf(screen_w);
    ctx->damage.screen_h = floorf(screen_h);
    ctx->damage.rect[0] =
        (iui_rect_t) {0.f, 0.f, ctx->damage.screen_w, ctx->damage.screen_h};
    ctx->damage.count = 1;
}

void iui_damage_add(iui_context *ctx, iui_rect_t rect)
{
    if (!ctx || ctx->damage.screen_w <= 0.f)
        return;
    if (!isfinite(rect.x) || !isfinite(rect.y) || !isfinite(rect.width) ||
        !isfinite(rect.height))
        return;
    if (!(rect.width > 0.f) || !(rect.height > 0.f))
        return;
    /* A sliver still covers the pixel it lies in, even when the sum rounds */
    float fx = floorf(rect.x), fy = floorf(rect.y);
    float x0 = fmaxf(fx, 0.f), y0 = fmaxf(fy, 0.f);
    float x1 = fminf(fmaxf(ceilf(rect.x + rect.width), fx + 1.f),
                     ctx->damage.screen_w);
    float y1 = fminf(fmaxf(ceilf(rect.y + rect.height), fy + 1.f),
                     ctx->damage.screen_h);
    if (!(x0 < x1) || !(y0 < y1))
        return;
    iui_damage_insert(ctx->damage.rect, &ctx->damage.count,
                      IUI_MAX_DAMAGE_RECTS,
                      (iui_rect_t) {x0, y0, x1 - x0, y1 - y0});
}

size_t iui_damage_get(iui_context *ctx, iui_rect_t *out, size_t max)
{
    if (!ctx)
        return 0;
    size_t count = ctx->damage.count;
    if (!out)
        max = 0;
    for (size_t i = 0; i < count && i < max; i++)
        out[i] = ctx->damage.rect[i];
    if (count <= max)
        ctx->damage.count = 0;
    return count;
}

#endif /* CONFIG_FEATURE_DAMAGE */
