/* Chips component implementation */

#include "internal.h"

/* MD3 Chips
 *
 * Chips are compact elements that represent an attribute, text, entity, or
 * action.
 *
 * Four types per MD3:
 * - Assist: Contextual action (optional icon + label)
 * - Filter: Toggleable selection (checkmark + label)
 * - Input: User-entered data with remove action (label + close)
 * - Suggestion: Dynamic suggestion (optional icon + label)
 *
 * Dimensions:
 * - Height: 32dp
 * - Corner radius: 8dp
 * - Icon size: 18dp
 * - Touch target: 48dp minimum
 */

/* Chip colors (outline only for outlined chips) */
typedef struct {
    uint32_t container, outline, text, icon;
} chip_style;

static chip_style chip_resolve_style(const iui_context *ctx,
                                     iui_chip_type_t type,
                                     bool selected)
{
    const iui_theme_t *c = &ctx->colors;
    switch (type) {
    case IUI_CHIP_FILTER:
        /* Selected: secondary container fill; unselected: outline only */
        if (selected)
            return (chip_style) {.container = c->secondary_container,
                                 .text = c->on_secondary_container,
                                 .icon = c->on_secondary_container};
        return (chip_style) {
            .outline = c->outline, .text = c->on_surface, .icon = c->primary};
    case IUI_CHIP_INPUT:
        return (chip_style) {.container = c->surface_container_low,
                             .outline = c->outline,
                             .text = c->on_surface_variant,
                             .icon = c->on_surface_variant};
    case IUI_CHIP_SUGGESTION:
        return (chip_style) {.container = c->surface_container_low,
                             .text = c->on_surface_variant,
                             .icon = c->primary};
    case IUI_CHIP_ASSIST:
    default:
        return (chip_style) {.container = c->surface_container_low,
                             .text = c->on_surface,
                             .icon = c->primary};
    }
}

/* Place a chip of @width: left-aligned in a box slot or the layout (which then
 * advances), or centered in a grid cell
 */
static iui_rect_t chip_place(iui_context *ctx, float width)
{
    float h = IUI_CHIP_HEIGHT;
    iui_rect_t rect = {ctx->layout.x, ctx->layout.y, width, h};
    if (ctx->box_depth > 0 || ctx->in_grid) {
        rect.y += (ctx->layout.height - h) * 0.5f;
        if (ctx->box_depth == 0)
            rect.x += (ctx->layout.width - width) * 0.5f;
    } else {
        ctx->layout.y += h + ctx->padding;
    }
    return rect;
}

iui_value_result iui_chip(iui_context *ctx,
                          const char *label,
                          iui_chip_type_t type,
                          const char *icon,
                          bool *value)
{
    iui_value_result result = {0};

    /* @value is the filter chip's selection or the input chip's removed flag;
     * the latter reports only this frame's remove click.
     */
    bool *selected = type == IUI_CHIP_FILTER ? value : NULL;
    bool *removed = type == IUI_CHIP_INPUT ? value : NULL;
    if (removed)
        *removed = false;

    if (!ctx || !label || !ctx->current_window)
        return result;

    float corner = IUI_SHAPE_CORNER(ctx, IUI_CHIP_CORNER_RADIUS, medium);
    float icon_size = IUI_CHIP_ICON_SIZE, gap = IUI_CHIP_ICON_LABEL_GAP;
    bool is_selected = selected && *selected;

    /* A selected filter chip leads with a checkmark; input chips trail with a
     * close icon. Each icon narrows its side's padding.
     */
    bool has_leading_icon = icon || is_selected;
    bool has_trailing_icon = type == IUI_CHIP_INPUT;
    float padding_start =
        has_leading_icon ? IUI_CHIP_PADDING_H_ICON : IUI_CHIP_PADDING_H;
    float padding_end =
        has_trailing_icon ? IUI_CHIP_PADDING_H_ICON : IUI_CHIP_PADDING_H;

    float text_width = iui_get_text_width(ctx, label);
    float content_width = text_width;
    if (has_leading_icon)
        content_width += icon_size + gap;
    if (has_trailing_icon)
        content_width += icon_size + gap;
    iui_rect_t chip_rect =
        chip_place(ctx, padding_start + content_width + padding_end);
    corner = iui_shape_fit(corner, chip_rect);
    float center_y = chip_rect.y + chip_rect.height * 0.5f;

    /* Expand touch target for accessibility (48dp minimum) */
    iui_rect_t touch_rect = chip_rect;
    iui_expand_touch_target_h(&touch_rect, IUI_CHIP_TOUCH_TARGET);

    /* The remove icon of an input chip is its own target. Use the component
     * state so an overlay above the chip blocks the remove action.
     */
    iui_rect_t trailing_rect = {
        chip_rect.x + chip_rect.width - padding_end - icon_size,
        chip_rect.y + (chip_rect.height - icon_size) * 0.5f, icon_size,
        icon_size};
    bool trailing_clicked =
        has_trailing_icon &&
        iui_get_component_state(ctx, trailing_rect, false) == IUI_STATE_PRESSED;
    if (trailing_clicked) {
        result.changed = result.committed = true;
        if (removed)
            *removed = true;
    }

    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* Only an unselected filter chip has no container; it and input chips are
     * outlined.
     */
    chip_style style = chip_resolve_style(ctx, type, is_selected);
    bool bare = type == IUI_CHIP_FILTER && !is_selected;
    bool outlined = bare || type == IUI_CHIP_INPUT;
    uint32_t fill = bare ? 0 : style.container;

    /* Without arcs the outline paints an opaque outline-colored shape over the
     * whole chip and insets the fill, which would hide the container.
     */
    bool outline_fills = outlined && fill && !ctx->renderer.draw_arc &&
                         (style.outline >> 24) == 0xFF;
    if (!bare && !outline_fills)
        iui_emit_box(ctx, chip_rect, corner, style.container);
    if (outlined)
        iui_draw_round_outline(ctx, chip_rect, corner, 1.f, style.outline,
                               fill);
    if (!trailing_clicked)
        iui_draw_hover_layer(ctx, chip_rect, corner, style.text, state);

    /* Leading icon, label, trailing close icon */
    float content_x = chip_rect.x + padding_start;
    if (has_leading_icon) {
        float icon_cx = content_x + icon_size * 0.5f;
        if (is_selected)
            iui_draw_icon(ctx, icon_cx, center_y, icon_size, "check",
                          style.icon);
        else
            iui_draw_icon(ctx, icon_cx, center_y, icon_size, icon, style.icon);
        content_x += icon_size + gap;
    }
    iui_internal_draw_text_w(ctx, content_x,
                             center_y - iui_text_line_height(ctx) * 0.5f, label,
                             text_width, style.text);
    if (has_trailing_icon)
        iui_draw_icon(ctx, trailing_rect.x + icon_size * 0.5f, center_y,
                      icon_size, "close", style.icon);

    /* A click outside the remove icon toggles a filter chip */
    if (state == IUI_STATE_PRESSED && !trailing_clicked) {
        result.activated = true;
        if (selected) {
            *selected = !*selected;
            result.changed = result.committed = true;
        }
    }

    /* MD3 runtime validation: track touch target (not visual bounds) */
    iui_md3_track(ctx, IUI_MD3_COMP_CHIP, touch_rect, corner);
    return result;
}
