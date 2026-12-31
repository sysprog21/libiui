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

bool iui_chip(iui_context *ctx,
              const char *label,
              iui_chip_type_t type,
              const char *icon,
              bool *value)
{
    /* @value is the filter chip's selection or the input chip's removed flag;
     * the latter reports only this frame's remove click.
     */
    bool *selected = type == IUI_CHIP_FILTER ? value : NULL;
    bool *removed = type == IUI_CHIP_INPUT ? value : NULL;
    if (removed)
        *removed = false;

    if (!ctx || !label)
        return false;
    if (!ctx->current_window)
        return false;

    /* Calculate chip dimensions */
    float chip_height = IUI_CHIP_HEIGHT;
    float corner_radius = IUI_CHIP_CORNER_RADIUS;
    float icon_size = IUI_CHIP_ICON_SIZE;

    /* Determine if a leading icon exists */
    bool has_leading_icon =
        icon || (type == IUI_CHIP_FILTER && selected && *selected);

    /* Determine if a trailing icon exists (input chips have close icon) */
    bool has_trailing_icon = (type == IUI_CHIP_INPUT);

    /* Calculate content width */
    float text_width = iui_get_text_width(ctx, label);
    float content_width = text_width;

    /* Add space for leading icon */
    float padding_start =
        has_leading_icon ? IUI_CHIP_PADDING_H_ICON : IUI_CHIP_PADDING_H;
    float padding_end =
        has_trailing_icon ? IUI_CHIP_PADDING_H_ICON : IUI_CHIP_PADDING_H;

    if (has_leading_icon)
        content_width += icon_size + IUI_CHIP_ICON_LABEL_GAP;
    if (has_trailing_icon)
        content_width += icon_size + IUI_CHIP_ICON_LABEL_GAP;

    float chip_width = padding_start + content_width + padding_end;

    /* Compute chip rect from layout */
    iui_rect_t chip_rect;

    if (ctx->box_depth > 0) {
        /* Box takes priority: left-aligned within box slot */
        chip_rect = (iui_rect_t) {
            .x = ctx->layout.x,
            .y = ctx->layout.y + (ctx->layout.height - chip_height) * 0.5f,
            .width = chip_width,
            .height = chip_height,
        };
    } else if (ctx->in_grid) {
        /* Grid without box: center chip in cell */
        chip_rect = (iui_rect_t) {
            .x = ctx->layout.x + (ctx->layout.width - chip_width) * 0.5f,
            .y = ctx->layout.y + (ctx->layout.height - chip_height) * 0.5f,
            .width = chip_width,
            .height = chip_height,
        };
    } else {
        /* Default: left-aligned in current layout position */
        chip_rect = (iui_rect_t) {
            .x = ctx->layout.x,
            .y = ctx->layout.y,
            .width = chip_width,
            .height = chip_height,
        };
        /* Advance layout cursor */
        ctx->layout.y += chip_height + ctx->padding;
    }

    /* Expand touch target for accessibility (48dp minimum) */
    iui_rect_t touch_rect = chip_rect;
    iui_expand_touch_target_h(&touch_rect, IUI_CHIP_TOUCH_TARGET);

    /* Trailing icon hit area (for input chips) */
    iui_rect_t trailing_icon_rect = {0};
    if (has_trailing_icon) {
        trailing_icon_rect = (iui_rect_t) {
            .x = chip_rect.x + chip_rect.width - padding_end - icon_size,
            .y = chip_rect.y + (chip_height - icon_size) * 0.5f,
            .width = icon_size,
            .height = icon_size,
        };
    }

    /* Check if trailing icon was clicked (for input chips). Use the component
     * state so an overlay above the chip blocks the remove action.
     */
    bool trailing_clicked = false;
    if (has_trailing_icon &&
        iui_get_component_state(ctx, trailing_icon_rect, false) ==
            IUI_STATE_PRESSED) {
        trailing_clicked = true;
        if (removed)
            *removed = true;
    }

    /* Get component state using touch target for interaction */
    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* Determine colors based on style and selected state */
    uint32_t container_color = 0;
    uint32_t text_color = 0;
    uint32_t outline_color = 0;
    uint32_t icon_color = 0;
    bool draw_container = false;
    bool draw_outline = false;

    bool is_selected = (type == IUI_CHIP_FILTER && selected && *selected);

    switch (type) {
    case IUI_CHIP_ASSIST:
        /* Assist: surface_container_low background */
        draw_container = true;
        container_color = ctx->colors.surface_container_low;
        text_color = ctx->colors.on_surface;
        icon_color = ctx->colors.primary;
        break;

    case IUI_CHIP_FILTER:
        if (is_selected) {
            /* Selected: secondary_container fill */
            draw_container = true;
            container_color = ctx->colors.secondary_container;
            text_color = ctx->colors.on_secondary_container;
            icon_color = ctx->colors.on_secondary_container;
        } else {
            /* Unselected: outline only, no fill */
            draw_outline = true;
            outline_color = ctx->colors.outline;
            text_color = ctx->colors.on_surface;
            icon_color = ctx->colors.primary;
        }
        break;

    case IUI_CHIP_INPUT:
        /* Input: surface_container_low + outline */
        draw_container = true;
        draw_outline = true;
        container_color = ctx->colors.surface_container_low;
        outline_color = ctx->colors.outline;
        text_color = ctx->colors.on_surface_variant;
        icon_color = ctx->colors.on_surface_variant;
        break;

    case IUI_CHIP_SUGGESTION:
        /* Suggestion: surface_container_low background */
        draw_container = true;
        container_color = ctx->colors.surface_container_low;
        text_color = ctx->colors.on_surface_variant;
        icon_color = ctx->colors.primary;
        break;
    }

    if (draw_container)
        iui_emit_box(ctx, chip_rect, corner_radius, container_color);

    if (draw_outline)
        iui_draw_round_outline(ctx, chip_rect, corner_radius, 1.f,
                               outline_color,
                               draw_container ? container_color : 0);

    /* Draw state layer for hover/press feedback */
    if (!trailing_clicked)
        iui_draw_hover_layer(ctx, chip_rect, corner_radius, text_color, state);

    /* Draw content */
    float content_x = chip_rect.x + padding_start;
    float center_y = chip_rect.y + chip_height * 0.5f;

    /* Draw leading icon */
    if (has_leading_icon) {
        float icon_cx = content_x + icon_size * 0.5f;
        float icon_cy = center_y;

        if (type == IUI_CHIP_FILTER && is_selected) {
            /* Draw checkmark for selected filter chip */
            iui_draw_icon_check(ctx, icon_cx, icon_cy, icon_size, icon_color);
        } else if (icon) {
            /* Draw custom icon */
            iui_draw_icon(ctx, icon_cx, icon_cy, icon_size, icon, icon_color);
        }
        content_x += icon_size + IUI_CHIP_ICON_LABEL_GAP;
    }

    /* Draw label */
    float text_y = center_y - ctx->font_height * 0.5f;
    iui_internal_draw_text_w(ctx, content_x, text_y, label, text_width,
                             text_color);

    /* Draw trailing icon (close X for input chips) */
    if (has_trailing_icon) {
        float trailing_cx = trailing_icon_rect.x + icon_size * 0.5f;
        float trailing_cy = center_y;
        iui_draw_icon(ctx, trailing_cx, trailing_cy, icon_size, "close",
                      icon_color);
    }

    /* Handle click */
    bool clicked = (state == IUI_STATE_PRESSED && !trailing_clicked);

    /* Toggle state on click for filter chips */
    if (clicked && type == IUI_CHIP_FILTER && selected)
        *selected = !*selected;

    /* MD3 runtime validation: track touch target (not visual bounds) */
    iui_md3_track(IUI_MD3_COMP_CHIP, touch_rect, corner_radius);

    return clicked;
}
