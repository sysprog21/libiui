/*
 * Button group and split button: a row of 40dp buttons that share one shape
 * language. Connected buttons sit 2dp apart and are round only at the ends of
 * the row, a standard group spaces fully round buttons 8dp apart, and a split
 * button is a label button next to a chevron button.
 */

#include "internal.h"

/* The masks and the split button's two slots limit the button count */
#define GROUP_SLOTS (IUI_BUTTON_GROUP_MAX > 2 ? IUI_BUTTON_GROUP_MAX : 2)
typedef char group_max_fits_a_mask[IUI_BUTTON_GROUP_MAX <= 32 ? 1 : -1];

/* How far a focus ring reaches past the button it surrounds, in dp: its offset
 * and stroke, and the stroke's antialiased edge
 */
#define GROUP_INK_REACH (IUI_FOCUS_RING_OFFSET + IUI_FOCUS_RING_WIDTH + 2.f)

typedef struct {
    uint32_t bg, text;
    uint32_t outline; /* 1dp outline color, or 0 for none */
} group_colors;

/* Colors of one button: an action uses the style, a toggle is the style's
 * resting color when off and a strong accent when on. A bg of 0 draws no
 * container: the outlined and text styles rest on the surface.
 */
static group_colors group_resolve_colors(const iui_context *ctx,
                                         iui_button_style_t style,
                                         bool toggle,
                                         bool on)
{
    const iui_theme_t *c = &ctx->colors;
    if (toggle && on) {
        if (style == IUI_BUTTON_OUTLINED)
            return (group_colors) {c->inverse_surface, c->inverse_on_surface,
                                   0};
        return style == IUI_BUTTON_FILLED || style == IUI_BUTTON_ELEVATED
                   ? (group_colors) {c->primary, c->on_primary, 0}
                   : (group_colors) {c->secondary, c->on_secondary, 0};
    }
    switch (style) {
    case IUI_BUTTON_FILLED:
        return toggle ? (group_colors) {c->surface_container,
                                        c->on_surface_variant, 0}
                      : (group_colors) {c->primary, c->on_primary, 0};
    case IUI_BUTTON_ELEVATED:
        return (group_colors) {c->surface_container_low, c->primary, 0};
    case IUI_BUTTON_OUTLINED:
        return (group_colors) {0, c->on_surface_variant, c->outline};
    case IUI_BUTTON_TEXT:
        return (group_colors) {0, toggle ? c->on_surface_variant : c->primary,
                               0};
    default:
        return (group_colors) {c->secondary_container,
                               c->on_secondary_container, 0};
    }
}

/* One button's shape with every corner at @radius: the focus ring, the fill
 * (@bg, or 0 for none), the outline (@outline, or 0 for none) and the inner
 * focus stroke, in that order
 */
static void group_paint(iui_context *ctx,
                        iui_rect_t rect,
                        float radius,
                        uint32_t bg,
                        uint32_t outline,
                        bool focused)
{
    if (focused)
        iui_draw_focus_ring(ctx, rect, radius);
    if (bg)
        iui_emit_box(ctx, rect, radius, bg);
    if (outline)
        iui_draw_round_outline(ctx, rect, radius, 1.f, outline, 0);
    if (focused)
        iui_draw_focus_inner(ctx, rect, radius);
}

/* Paint a button with full round corners at the ends chosen by @left and @right
 * and @inner corners at the others. The renderer has one radius per shape, so a
 * shape with two kinds of corners is painted twice, once per half of the rect,
 * each time with the radius of that half and a clip that keeps the other half
 * out (docs/shape-contract.md).
 */
static void group_shape(iui_context *ctx,
                        iui_rect_t rect,
                        bool left,
                        bool right,
                        float inner,
                        uint32_t bg,
                        uint32_t outline,
                        bool focused)
{
    float full = rect.height * 0.5f;
    if (left == right) {
        group_paint(ctx, rect, left ? full : inner, bg, outline, focused);
        return;
    }
    float mid = floorf(rect.x + rect.width * 0.5f);
    float x0 = rect.x - GROUP_INK_REACH,
          x1 = rect.x + rect.width + GROUP_INK_REACH;
    float y = rect.y - GROUP_INK_REACH, h = rect.height + 2.f * GROUP_INK_REACH;
    iui_rect_t halves[2] = {{x0, y, mid - x0, h}, {mid, y, x1 - mid, h}};
    for (int i = 0; i < 2; i++) {
        /* A half with no clip slot left is not painted: painting it unclipped
         * would lay the other radius over this half. One with no visible area
         * gets an empty clip and draws nothing.
         */
        if (!iui_push_clip(ctx, halves[i]))
            continue;
        group_paint(ctx, rect, (i == 0 ? left : right) ? full : inner, bg,
                    outline, focused);
        iui_pop_clip(ctx);
    }
}

/* Name of button @i: its label, else its icon for an icon-only button */
static const char *group_name(const iui_button_group_options *o, uint32_t i)
{
    return o->labels && o->labels[i] ? o->labels[i]
                                     : (o->icons ? o->icons[i] : NULL);
}

/* An icon-only button has an icon and no label */
static bool group_icon_only(const iui_button_group_options *o, uint32_t i)
{
    return !(o->labels && o->labels[i]);
}

/* Toggle state of button @i */
static bool group_is_on(const iui_button_group_options *o, uint32_t i)
{
    if (!o->selected || o->kind == IUI_BUTTON_GROUP_SPLIT)
        return false;
    return o->multi ? (*o->selected >> i) & 1u : *o->selected == i;
}

int iui_button_group(iui_context *ctx, const iui_button_group_options *o)
{
    if (!ctx || !ctx->current_window || !o || (!o->labels && !o->icons))
        return -1;

    bool split = o->kind == IUI_BUTTON_GROUP_SPLIT;
    uint32_t n = split ? 2 : o->count;
    if (!split && (n < 2 || n > IUI_BUTTON_GROUP_MAX)) {
        if (n > IUI_BUTTON_GROUP_MAX)
            iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_SEGMENTS);
        return -1;
    }
    for (uint32_t i = 0; i < (split ? 1u : n); i++)
        if (!group_name(o, i))
            return -1;

    /* Widths: the label plus padding; the trailing button of a split is fixed
     */
    float gap = o->kind == IUI_BUTTON_GROUP_STANDARD
                    ? IUI_BUTTON_GROUP_STANDARD_GAP
                    : IUI_BUTTON_GROUP_GAP;
    float text_w[GROUP_SLOTS], width[GROUP_SLOTS];
    float flexible = 0.f, fixed = gap * (float) (n - 1);
    for (uint32_t i = 0; i < n; i++) {
        if (split && i == 1) {
            width[i] = IUI_SPLIT_BUTTON_TRAILING_WIDTH;
            fixed += width[i];
            continue;
        }
        if (group_icon_only(o, i)) {
            text_w[i] = 0.f;
            width[i] = IUI_BUTTON_GROUP_ICON_WIDTH;
        } else {
            text_w[i] = iui_get_text_width(ctx, o->labels[i]);
            width[i] = text_w[i] + 2.f * IUI_BUTTON_GROUP_PADDING;
        }
        flexible += width[i];
    }
    iui_require_content_width(ctx, flexible + fixed);

    /* A row wider than the layout shrinks its label buttons to fit */
    float avail = ctx->layout.width - fixed;
    if (flexible > avail && avail > 0.f) {
        float k = avail / flexible;
        for (uint32_t i = 0; i < n; i++)
            if (!(split && i == 1))
                width[i] *= k;
    }

    float h = IUI_BUTTON_GROUP_HEIGHT, x = ctx->layout.x,
          y = ctx->layout.y + ctx->padding;
    float inner =
        split ? IUI_SPLIT_BUTTON_INNER_CORNER : IUI_BUTTON_GROUP_INNER_CORNER;
    bool toggle = !split && o->selected;
    int pressed = -1;

    /* Elevated buttons cast their shadows first, so that no shadow falls on the
     * neighbor drawn before it. A shadow is a pill, also under a button whose
     * inner corners are small.
     */
    if (o->style == IUI_BUTTON_ELEVATED) {
        float sx = x;
        for (uint32_t i = 0; i < n; i++) {
            iui_draw_shadow(ctx, (iui_rect_t) {sx, y, width[i], h}, h * 0.5f,
                            IUI_ELEVATION_1);
            sx += width[i] + gap;
        }
    }

    for (uint32_t i = 0; i < n; i++) {
        iui_rect_t rect = {x, y, width[i], h};
        bool open = split && i == 1 && o->menu_open && *o->menu_open;
        bool on = group_is_on(o, i) || open;

        iui_rect_t touch = rect;
        iui_expand_touch_target_h(&touch, IUI_BUTTON_MIN_TOUCH_TARGET);
        iui_state_t state = iui_get_component_state(ctx, touch, false);
        uint32_t id =
            iui_widget_register(ctx, group_name(o, split ? 0 : i), rect);
        bool focused = iui_widget_is_focused(ctx, id);
        if (state == IUI_STATE_PRESSED || (focused && iui_activation_key(ctx)))
            pressed = (int) i;

        /* A selected button is fully round; the others are round only at the
         * ends of a connected row, or everywhere in a standard one
         */
        bool left = on || o->kind == IUI_BUTTON_GROUP_STANDARD || i == 0,
             right = on || o->kind == IUI_BUTTON_GROUP_STANDARD || i == n - 1;

        group_colors col =
            group_resolve_colors(ctx, o->style, toggle || open, on);
        uint32_t bg = col.bg;
        uint8_t alpha = iui_state_get_alpha(
            focused && state == IUI_STATE_DEFAULT ? IUI_STATE_FOCUSED : state);
        if (alpha) {
            uint32_t layer = iui_state_layer(col.text, alpha);
            bg = bg ? iui_blend_color(bg, layer) : layer;
        }

        group_shape(ctx, rect, left, right, inner, bg, col.outline, focused);

        float cx = rect.x + rect.width * 0.5f, cy = y + h * 0.5f;
        if (split && i == 1)
            iui_draw_icon(ctx, cx, cy, IUI_SPLIT_BUTTON_ICON_SIZE,
                          open ? "expand_less" : "expand_more", col.text);
        else if (group_icon_only(o, i))
            iui_draw_icon(ctx, cx, cy, IUI_BUTTON_GROUP_ICON_SIZE, o->icons[i],
                          col.text);
        else {
            /* A squeezed label is cut at its button */
            bool cut = text_w[i] > width[i] && iui_push_clip(ctx, rect);
            iui_draw_text_centered_w(ctx, rect, o->labels[i], text_w[i],
                                     col.text);
            if (cut)
                iui_pop_clip(ctx);
        }
        x += width[i] + gap;
    }

    if (pressed >= 0) {
        if (split && pressed == 1 && o->menu_open)
            *o->menu_open = !*o->menu_open;
        else if (toggle && o->multi)
            *o->selected ^= 1u << pressed;
        else if (toggle)
            *o->selected = (uint32_t) pressed;
    }

    iui_rect_t row = {ctx->layout.x, y, x - gap - ctx->layout.x, h};
    iui_md3_track(ctx,
                  split ? IUI_MD3_COMP_SPLIT_BUTTON : IUI_MD3_COMP_BUTTON_GROUP,
                  row, h * 0.5f);
    ctx->layout.y += h + ctx->padding;
    return pressed;
}
