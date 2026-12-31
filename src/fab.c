/* FAB (Floating Action Button) and Icon Button implementation */

#include "internal.h"

/* Floating Action Button (FAB) */

/* Draw a FAB at (@x, @y). @label selects the extended (pill) variant, whose
 * width follows its content; otherwise @size gives the square dimensions.
 */
static bool fab_draw(iui_context *ctx,
                     float x,
                     float y,
                     iui_fab_size_t size,
                     const char *icon,
                     const char *label)
{
    if (!ctx)
        return false;

    iui_fab_metrics_t fab = iui_fab_metrics(size);
    float fab_w = fab.size, fab_h = fab.size;
    float corner_radius = fab.corner, icon_size = fab.icon;

    /* Extended FAB: width from content, pill shape */
    if (label) {
        fab_w = IUI_FAB_EXTENDED_PADDING * 2.f + iui_get_text_width(ctx, label);
        if (icon)
            fab_w += icon_size + IUI_FAB_EXTENDED_GAP;
        fab_h = IUI_FAB_EXTENDED_HEIGHT;
        corner_radius = fab_h * 0.5f;
    }

    iui_rect_t fab_rect = {x, y, fab_w, fab_h};

    /* Expand touch target to meet 48dp minimum for accessibility */
    iui_rect_t touch_rect = fab_rect;
    iui_expand_touch_target(&touch_rect, IUI_ICON_BUTTON_TOUCH_TARGET);
    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* MD3 FAB: primary_container at elevation 3 */
    uint32_t content_color = ctx->colors.on_primary_container;
    iui_draw_shadow(ctx, fab_rect, corner_radius, IUI_ELEVATION_3);
    iui_emit_box(ctx, fab_rect, corner_radius, ctx->colors.primary_container);
    iui_draw_hover_layer(ctx, fab_rect, corner_radius, content_color, state);

    float center_y = y + fab_h * 0.5f;
    if (label) {
        /* Extended FAB: optional icon, then label */
        float content_x = x + IUI_FAB_EXTENDED_PADDING;
        if (icon) {
            iui_draw_icon(ctx, content_x + icon_size * 0.5f, center_y,
                          icon_size, icon, content_color);
            content_x += icon_size + IUI_FAB_EXTENDED_GAP;
        }
        iui_internal_draw_text(ctx, content_x,
                               center_y - ctx->font_height * 0.5f, label,
                               content_color);
    } else if (icon) {
        iui_draw_icon(ctx, x + fab_w * 0.5f, center_y, icon_size, icon,
                      content_color);
    }

    /* MD3 runtime validation: track rendered FAB dimensions */
    if (label)
        iui_md3_track(IUI_MD3_COMP_BUTTON, fab_rect, corner_radius);
    else if (size == IUI_FAB_LARGE)
        iui_md3_track(IUI_MD3_COMP_FAB_LARGE, fab_rect, corner_radius);
    else if (size == IUI_FAB_SMALL)
        iui_md3_track(IUI_MD3_COMP_FAB_SMALL, fab_rect, corner_radius);
    else
        iui_md3_track(IUI_MD3_COMP_FAB, fab_rect, corner_radius);

    return state == IUI_STATE_PRESSED;
}

bool iui_fab(iui_context *ctx,
             float x,
             float y,
             const char *icon,
             iui_fab_size_t size)
{
    return fab_draw(ctx, x, y, size, icon, NULL);
}

/* Extended FAB with label */
bool iui_fab_extended(iui_context *ctx,
                      float x,
                      float y,
                      const char *icon,
                      const char *label)
{
    if (!label)
        return false; /* Extended FAB requires a label */
    return fab_draw(ctx, x, y, IUI_FAB_STANDARD, icon, label);
}

/* Icon buttons */

bool iui_icon_button(iui_context *ctx,
                     const char *icon,
                     iui_icon_button_style_t style,
                     bool *selected)
{
    if (!ctx || !icon)
        return false;
    if (!ctx->current_window)
        return false;

    /* Compute button rect from layout. Icon buttons participate in layout
     * unlike FAB.
     */
    float btn_size = IUI_ICON_BUTTON_SIZE;
    iui_rect_t button_rect;

    if (ctx->in_grid || ctx->box_depth > 0) {
        /* In grid/box mode, center the icon button within the layout cell */
        button_rect = (iui_rect_t) {
            .x = ctx->layout.x + (ctx->layout.width - btn_size) * 0.5f,
            .y = ctx->layout.y + (ctx->layout.height - btn_size) * 0.5f,
            .width = btn_size,
            .height = btn_size,
        };
    } else {
        /* Default: left-aligned in current layout position */
        button_rect = (iui_rect_t) {
            .x = ctx->layout.x,
            .y = ctx->layout.y,
            .width = btn_size,
            .height = btn_size,
        };
        /* Advance layout cursor */
        ctx->layout.y += btn_size + ctx->padding;
    }

    /* Expand touch target for accessibility (48dp minimum) */
    iui_rect_t touch_rect = button_rect;
    iui_expand_touch_target(&touch_rect, IUI_ICON_BUTTON_TOUCH_TARGET);

    /* Get component state using touch target for interaction */
    iui_state_t state = iui_get_component_state(ctx, touch_rect, false);

    /* Determine colors based on style and selected state */
    uint32_t container_color = 0;
    uint32_t icon_color = 0;
    uint32_t outline_color = 0;
    float corner_radius = IUI_ICON_BUTTON_CORNER_RADIUS;
    bool draw_container = false, draw_outline = false;

    /* Toggle buttons pass a state pointer; plain buttons pass NULL. Per MD3,
     * plain filled and tonal buttons use the same colors as a selected toggle;
     * the surface_container_highest colors are only for an unselected toggle.
     */
    bool is_selected = selected ? *selected
                                : (style == IUI_ICON_BUTTON_FILLED ||
                                   style == IUI_ICON_BUTTON_TONAL);

    switch (style) {
    case IUI_ICON_BUTTON_FILLED:
        draw_container = true;
        if (is_selected) {
            container_color = ctx->colors.primary;
            icon_color = ctx->colors.on_primary;
        } else {
            container_color = ctx->colors.surface_container_highest;
            icon_color = ctx->colors.primary;
        }
        break;

    case IUI_ICON_BUTTON_TONAL:
        draw_container = true;
        if (is_selected) {
            container_color = ctx->colors.secondary_container;
            icon_color = ctx->colors.on_secondary_container;
        } else {
            container_color = ctx->colors.surface_container_highest;
            icon_color = ctx->colors.on_surface_variant;
        }
        break;

    case IUI_ICON_BUTTON_OUTLINED:
        draw_outline = true;
        outline_color = ctx->colors.outline;
        if (is_selected) {
            draw_container = true;
            container_color = ctx->colors.inverse_surface;
            icon_color = ctx->colors.inverse_on_surface;
            outline_color = 0; /* No outline when selected */
            draw_outline = false;
        } else {
            icon_color = ctx->colors.on_surface_variant;
        }
        break;

    case IUI_ICON_BUTTON_STANDARD:
    default:
        /* No container for standard style */
        if (is_selected) {
            icon_color = ctx->colors.primary;
        } else {
            icon_color = ctx->colors.on_surface_variant;
        }
        break;
    }

    /* Draw container background (if applicable) */
    if (draw_container) {
        iui_emit_box(ctx, button_rect, corner_radius, container_color);
    }

    /* Draw outline (for outlined variant) */
    if (draw_outline)
        iui_draw_round_outline(ctx, button_rect, corner_radius, 1.f,
                               outline_color, 0);

    /* Draw state layer for hover/press */
    iui_draw_hover_layer(ctx, button_rect, corner_radius, icon_color, state);

    /* Draw icon centered in button */
    float icon_cx = button_rect.x + button_rect.width * 0.5f;
    float icon_cy = button_rect.y + button_rect.height * 0.5f;
    iui_draw_icon(ctx, icon_cx, icon_cy, IUI_ICON_BUTTON_ICON_SIZE, icon,
                  icon_color);

    /* Handle click */
    bool clicked = (state == IUI_STATE_PRESSED);

    /* Toggle state on click */
    if (clicked && selected)
        *selected = !*selected;

    return clicked;
}
