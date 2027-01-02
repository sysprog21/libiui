/*
 * Navigation component implementation
 *
 * Reference: https://m3.material.io/components/navigation-rail
 *            https://m3.material.io/components/navigation-bar
 *            https://m3.material.io/components/navigation-drawer
 */

#include "internal.h"

/* Flat (no shadow) FAB used inside navigation containers */
static bool nav_fab(iui_context *ctx,
                    iui_rect_t rect,
                    iui_fab_metrics_t fab,
                    const char *icon)
{
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    uint32_t content = iui_fab_container(ctx, rect, fab.corner, state);
    iui_draw_icon(ctx, rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f,
                  fab.icon, icon, content);
    return state == IUI_STATE_PRESSED;
}

/* Navigation Rail */

static void rail_begin(iui_context *ctx,
                       iui_nav_rail_state *state,
                       float x,
                       float y,
                       float height)
{
    if (!ctx || !state)
        return;

    state->x = x;
    state->y = y;
    state->height = height;
    state->item_count = 0;

    float width =
        state->expanded ? IUI_NAV_RAIL_EXPANDED_WIDTH : IUI_NAV_RAIL_WIDTH;

    /* Draw rail background */
    iui_rect_t rail_rect = {x, y, width, height};
    iui_emit_box(ctx, rail_rect, 0.f, ctx->colors.surface);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_NAV_RAIL, rail_rect, 0.f);

    /* Push clip for rail content; end pops only what was pushed */
    state->clipped = iui_push_clip(ctx, rail_rect);
}

static bool rail_fab(iui_context *ctx,
                     iui_nav_rail_state *state,
                     const char *icon)
{
    if (!ctx || !state || !icon)
        return false;

    float rail_width =
        state->expanded ? IUI_NAV_RAIL_EXPANDED_WIDTH : IUI_NAV_RAIL_WIDTH;
    iui_fab_metrics_t fab = iui_fab_metrics(IUI_FAB_STANDARD);
    iui_rect_t fab_rect = {state->x + (rail_width - fab.size) * 0.5f,
                           state->y + 16.f, fab.size, fab.size};
    return nav_fab(ctx, fab_rect, fab, icon);
}

static bool rail_item(iui_context *ctx,
                      iui_nav_rail_state *state,
                      const char *icon,
                      const char *label,
                      int index)
{
    if (!ctx || !state || !icon)
        return false;

    float rail_width =
        state->expanded ? IUI_NAV_RAIL_EXPANDED_WIDTH : IUI_NAV_RAIL_WIDTH;

    /* FAB area: 16dp top margin + FAB height + 16dp gap below FAB */
    float fab_area_h = 16.f + IUI_FAB_SIZE + 16.f;
    float item_y =
        state->y + fab_area_h + state->item_count * IUI_NAV_RAIL_ITEM_HEIGHT;
    float item_height = IUI_NAV_RAIL_ITEM_HEIGHT;

    iui_rect_t item_rect = {state->x, item_y, rail_width, item_height};
    iui_state_t comp_state = iui_get_component_state(ctx, item_rect, false);

    bool selected = (state->selected == index);

    /* In collapsed mode the indicator sits at the top of the item (4dp margin)
     * so the label has room below. In expanded mode the label is inline (right
     * of the icon), so the indicator is centered.
     */
    float indicator_y;
    if (state->expanded)
        indicator_y =
            item_y + (item_height - IUI_NAV_RAIL_INDICATOR_HEIGHT) * 0.5f;
    else
        indicator_y = item_y + 4.f;

    /* Draw selection indicator (pill shape) */
    if (selected) {
        float indicator_x =
            state->x + (rail_width - IUI_NAV_RAIL_INDICATOR_WIDTH) * 0.5f;

        if (state->expanded) {
            indicator_x = state->x + 12.f;
            float text_width = label ? iui_get_text_width(ctx, label) : 0;

            /* icon column (68dp from indicator_x) + 12dp gap + label + 12dp
             * trailing = IUI_NAV_RAIL_WIDTH + text_width
             */
            float indicator_w = IUI_NAV_RAIL_WIDTH + text_width;
            iui_rect_t indicator_rect = {indicator_x, indicator_y, indicator_w,
                                         IUI_NAV_RAIL_INDICATOR_HEIGHT};
            iui_emit_box(ctx, indicator_rect, IUI_NAV_RAIL_CORNER_RADIUS,
                         ctx->colors.secondary_container);
            iui_md3_track(ctx, IUI_MD3_COMP_NAV_RAIL_INDICATOR, indicator_rect,
                          IUI_NAV_RAIL_CORNER_RADIUS);
        } else {
            iui_rect_t indicator_rect = {indicator_x, indicator_y,
                                         IUI_NAV_RAIL_INDICATOR_WIDTH,
                                         IUI_NAV_RAIL_INDICATOR_HEIGHT};
            iui_emit_box(ctx, indicator_rect, IUI_NAV_RAIL_CORNER_RADIUS,
                         ctx->colors.secondary_container);
            iui_md3_track(ctx, IUI_MD3_COMP_NAV_RAIL_INDICATOR, indicator_rect,
                          IUI_NAV_RAIL_CORNER_RADIUS);
        }
    }

    /* Draw state layer on hover/press */
    if (!selected) {
        iui_rect_t hover_rect = {
            state->x + (rail_width - IUI_NAV_RAIL_INDICATOR_WIDTH) * 0.5f,
            indicator_y, IUI_NAV_RAIL_INDICATOR_WIDTH,
            IUI_NAV_RAIL_INDICATOR_HEIGHT};
        iui_draw_hover_layer(ctx, hover_rect, IUI_NAV_RAIL_CORNER_RADIUS,
                             ctx->colors.on_surface, comp_state);
    }

    /* Draw icon — centered inside the indicator */
    float icon_cx, icon_cy;
    icon_cy = indicator_y + IUI_NAV_RAIL_INDICATOR_HEIGHT * 0.5f;
    if (state->expanded)
        icon_cx = state->x + IUI_NAV_RAIL_WIDTH * 0.5f;
    else
        icon_cx = state->x + rail_width * 0.5f;

    uint32_t icon_color = selected ? ctx->colors.on_secondary_container
                                   : ctx->colors.on_surface_variant;
    iui_draw_icon(ctx, icon_cx, icon_cy, IUI_NAV_RAIL_ICON_SIZE, icon,
                  icon_color);

    /* Draw label */
    if (label) {
        uint32_t label_color = selected ? ctx->colors.on_secondary_container
                                        : ctx->colors.on_surface_variant;
        if (state->expanded) {
            /* Label starts after the icon column (IUI_NAV_RAIL_WIDTH wide) */
            float label_x = state->x + IUI_NAV_RAIL_WIDTH;
            float label_y =
                item_y + (item_height - iui_text_line_height(ctx)) * 0.5f;
            iui_internal_draw_text(ctx, label_x, label_y, label, label_color);
        } else {
            /* 4dp gap below the indicator bottom */
            float label_y = indicator_y + IUI_NAV_RAIL_INDICATOR_HEIGHT + 4.f;
            iui_draw_text_centered(ctx,
                                   (iui_rect_t) {state->x, label_y, rail_width,
                                                 iui_text_line_height(ctx)},
                                   label, label_color);
        }
    }

    state->item_count++;

    if (comp_state == IUI_STATE_PRESSED) {
        state->selected = index;
        return true;
    }
    return false;
}

static void rail_end(iui_context *ctx, iui_nav_rail_state *state)
{
    if (!ctx || !state)
        return;

    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;
}

/* Navigation Bar */

static void bar_begin(iui_context *ctx,
                      iui_nav_bar_state *state,
                      float x,
                      float y,
                      float width,
                      int total_items)
{
    if (!ctx || !state)
        return;

    state->x = x;
    state->y = y;
    state->width = width;
    state->item_count = 0;
    state->total_items = (total_items > 0) ? total_items : 5; /* default 5 */

    /* Draw bar background */
    iui_rect_t bar_rect = {x, y, width, IUI_NAV_BAR_HEIGHT};
    iui_emit_box(ctx, bar_rect, 0.f, ctx->colors.surface_container);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_NAV_BAR, bar_rect, 0.f);

    /* Push clip for bar content; end pops only what was pushed */
    state->clipped = iui_push_clip(ctx, bar_rect);
}

static bool bar_item(iui_context *ctx,
                     iui_nav_bar_state *state,
                     const char *icon,
                     const char *label,
                     int index)
{
    if (!ctx || !state || !icon)
        return false;

    /* Items share the bar width evenly. A bar too narrow for the expected items
     * squeezes them rather than pushing the last ones past its end, where they
     * would be cut off.
     */
    int n = (state->total_items > 0) ? state->total_items : 5;
    float item_width = state->width / (float) n;

    float item_x = state->x + state->item_count * item_width;
    float item_y = state->y;

    iui_rect_t item_rect = {item_x, item_y, item_width, IUI_NAV_BAR_HEIGHT};
    iui_state_t comp_state = iui_get_component_state(ctx, item_rect, false);

    bool selected = (state->selected == index);

    /* Calculate vertical positions */
    float indicator_y = item_y + 12.f;
    float icon_cy = indicator_y + IUI_NAV_BAR_INDICATOR_HEIGHT * 0.5f;

    /* Draw selection indicator */
    if (selected) {
        float indicator_x =
            item_x + (item_width - IUI_NAV_BAR_INDICATOR_WIDTH) * 0.5f;
        iui_rect_t indicator_rect = {indicator_x, indicator_y,
                                     IUI_NAV_BAR_INDICATOR_WIDTH,
                                     IUI_NAV_BAR_INDICATOR_HEIGHT};
        iui_emit_box(ctx, indicator_rect, IUI_NAV_BAR_INDICATOR_HEIGHT * 0.5f,
                     ctx->colors.secondary_container);
    }

    /* Draw state layer on hover/press */
    if (!selected) {
        iui_rect_t hover_rect = {
            item_x + (item_width - IUI_NAV_BAR_INDICATOR_WIDTH) * 0.5f,
            indicator_y, IUI_NAV_BAR_INDICATOR_WIDTH,
            IUI_NAV_BAR_INDICATOR_HEIGHT};
        iui_draw_hover_layer(ctx, hover_rect,
                             IUI_NAV_BAR_INDICATOR_HEIGHT * 0.5f,
                             ctx->colors.on_surface, comp_state);
    }

    /* Draw icon */
    float icon_cx = item_x + item_width * 0.5f;
    uint32_t icon_color = selected ? ctx->colors.on_secondary_container
                                   : ctx->colors.on_surface_variant;
    iui_draw_icon(ctx, icon_cx, icon_cy, IUI_NAV_BAR_ICON_SIZE, icon,
                  icon_color);

    /* Draw label */
    if (label) {
        float label_y = item_y + 12.f + IUI_NAV_BAR_INDICATOR_HEIGHT +
                        IUI_NAV_BAR_LABEL_GAP;
        uint32_t label_color =
            selected ? ctx->colors.on_surface : ctx->colors.on_surface_variant;
        iui_draw_text_centered(ctx,
                               (iui_rect_t) {item_x, label_y, item_width,
                                             iui_text_line_height(ctx)},
                               label, label_color);
    }

    state->item_count++;

    if (comp_state == IUI_STATE_PRESSED) {
        state->selected = index;
        return true;
    }
    return false;
}

static void bar_end(iui_context *ctx, iui_nav_bar_state *state)
{
    if (!ctx || !state)
        return;

    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;
}

/* Navigation Drawer */

void ov_nav_drawer_open(iui_nav_drawer_state *state)
{
    if (state)
        state->open = true;
}

void ov_nav_drawer_close(iui_nav_drawer_state *state)
{
    if (state)
        state->open = false;
}

static bool drawer_begin(iui_context *ctx,
                         iui_nav_drawer_state *state,
                         float x,
                         float y,
                         float height)
{
    if (!ctx || !state)
        return false;

    iui_anim_step(&state->anim_progress, state->open, ctx->delta_time);

    /* A modal drawer owns a modal (blocking everything behind its scrim,
     * including during the closing animation); a standard drawer pushes an
     * input layer so only widgets underneath its surface are blocked. A fully
     * closed drawer is not rendered.
     */
    bool shown = state->anim_progress > 0.0f || state->open;
    bool drawing = iui_overlay_modal_enter(ctx, state, shown && state->modal);
    if (!shown || (state->modal && !drawing))
        return false;

    /* Escape closes the drawer (it animates out) */
    if (state->open && iui_surface_escape(ctx, state, state->modal))
        ov_nav_drawer_close(state);

    state->x = x;
    state->y = y;
    state->height = height;
    state->content_h = 0.f;

    float drawer_width = IUI_NAV_DRAWER_WIDTH;
    float animated_x = x - drawer_width * (1.0f - state->anim_progress);
    iui_rect_t drawer_rect = {animated_x, y, drawer_width, height};

    /* The scrim and surface are drawn over the screen, not clipped to a window
     * the drawer is begun in.
     */
    bool screen_clipped = iui_push_screen_clip(ctx);
    if (state->modal) {
        /* The drawer's modal blocks the whole screen, so scrim everything from
         * the top down to the drawer's bottom edge, also above a drawer placed
         * below y = 0. The screen width is not known here: reach past the right
         * edge of any screen.
         */
        iui_draw_scrim(ctx, (iui_rect_t) {0, 0, 10000.f, y + height},
                       state->anim_progress);
    } else {
        iui_push_layer(ctx, &state->layer_id);
    }

    /* Draw drawer background */
    iui_emit_box(ctx, drawer_rect, 0.f, ctx->colors.surface);
    if (screen_clipped)
        iui_pop_clip(ctx);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_NAV_DRAWER, drawer_rect, 0.f);

    /* Register blocking region */
    iui_register_blocking_region(ctx, drawer_rect);

    /* Clip drawer content to the drawer, not to a window it is begun in */
    state->clipped = iui_push_edge_clip(ctx, drawer_rect);

    /* A left press on the scrim closes a modal drawer and is consumed so it
     * does not reach the content behind it.
     */
    if (state->modal && state->open &&
        iui_overlay_pressed_outside(ctx, state, drawer_rect, (iui_rect_t) {0}))
        state->open = false;

    /* Store animated x for items */
    state->x = animated_x;

    return true;
}

static bool drawer_item(iui_context *ctx,
                        iui_nav_drawer_state *state,
                        const char *icon,
                        const char *label,
                        int index)
{
    if (!ctx || !state)
        return false;

    float item_y = state->y + IUI_NAV_DRAWER_PADDING_H + state->content_h;
    float item_width = IUI_NAV_DRAWER_WIDTH - IUI_NAV_DRAWER_PADDING_H * 2;
    float item_x = state->x + IUI_NAV_DRAWER_PADDING_H;

    iui_rect_t item_rect = {item_x, item_y, item_width,
                            IUI_NAV_DRAWER_ITEM_HEIGHT};
    iui_state_t comp_state = iui_get_component_state(ctx, item_rect, false);

    bool selected = (state->selected == index);

    /* Draw selection or hover background */
    if (selected)
        iui_emit_box(ctx, item_rect, 28.f, ctx->colors.secondary_container);
    else
        iui_draw_hover_layer(ctx, item_rect, 28.f, ctx->colors.on_surface,
                             comp_state);

    /* Draw icon */
    if (icon) {
        float icon_x =
            item_x + IUI_NAV_DRAWER_PADDING_H + IUI_LIST_ICON_SIZE * 0.5f;
        float icon_cy = item_y + IUI_NAV_DRAWER_ITEM_HEIGHT * 0.5f;
        uint32_t icon_color = selected ? ctx->colors.on_secondary_container
                                       : ctx->colors.on_surface_variant;
        iui_draw_icon(ctx, icon_x, icon_cy, IUI_LIST_ICON_SIZE, icon,
                      icon_color);
    }

    /* Draw label */
    if (label) {
        float label_x = item_x + IUI_NAV_DRAWER_PADDING_H + IUI_LIST_ICON_SIZE +
                        IUI_NAV_DRAWER_ICON_GAP;
        float label_y =
            item_y +
            (IUI_NAV_DRAWER_ITEM_HEIGHT - iui_text_line_height(ctx)) * 0.5f;
        uint32_t label_color = selected ? ctx->colors.on_secondary_container
                                        : ctx->colors.on_surface;
        iui_internal_draw_text(ctx, label_x, label_y, label, label_color);
    }

    state->content_h += IUI_NAV_DRAWER_ITEM_HEIGHT;

    if (comp_state == IUI_STATE_PRESSED) {
        state->selected = index;
        if (state->modal)
            state->open = false;
        return true;
    }
    return false;
}

static void drawer_divider(iui_context *ctx, iui_nav_drawer_state *state)
{
    if (!ctx || !state)
        return;

    /* MD3 drawer divider: 1dp line with 8dp vertical padding on each side */
    float x = state->x + IUI_NAV_DRAWER_PADDING_H;
    float y = state->y + IUI_NAV_DRAWER_PADDING_H + state->content_h + 8.f;
    float w = IUI_NAV_DRAWER_WIDTH - 2 * IUI_NAV_DRAWER_PADDING_H;
    iui_emit_box(ctx, (iui_rect_t) {x, y, w, 1.f}, 0.f,
                 ctx->colors.outline_variant);
    state->content_h += 8.f + 1.f + 8.f;
}

static void drawer_end(iui_context *ctx, iui_nav_drawer_state *state)
{
    if (!ctx || !state)
        return;

    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;

    /* Remove this drawer's own layer (no-op for a modal drawer) */
    iui_remove_layer(ctx, state->layer_id);
    iui_overlay_modal_end(ctx, state, true);
}

/* Bottom App Bar
 *
 * Reference: https://m3.material.io/components/bottom-app-bar
 */

static void bottom_bar_begin(iui_context *ctx,
                             iui_bottom_app_bar_state *state,
                             float x,
                             float y,
                             float width)
{
    if (!ctx || !state)
        return;

    state->x = x;
    state->y = y;
    state->width = width;
    state->action_count = 0;

    /* Draw bar background */
    iui_rect_t bar_rect = {x, y, width, IUI_BOTTOM_APP_BAR_HEIGHT};
    iui_emit_box(ctx, bar_rect, 0.f, ctx->colors.surface_container);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_BOTTOM_APP_BAR, bar_rect, 0.f);

    /* Push clip for bar content; end pops only what was pushed */
    state->clipped = iui_push_clip(ctx, bar_rect);
}

static bool bottom_bar_action(iui_context *ctx,
                              iui_bottom_app_bar_state *state,
                              const char *icon)
{
    if (!ctx || !state || !icon)
        return false;

    /* Calculate action position (left side, with padding) */
    float container_size = IUI_BOTTOM_APP_BAR_ICON_CONTAINER_SIZE;
    float action_x = state->x + IUI_BOTTOM_APP_BAR_ICON_PADDING +
                     state->action_count *
                         (container_size + IUI_BOTTOM_APP_BAR_ICON_PADDING);
    float action_y =
        state->y + (IUI_BOTTOM_APP_BAR_HEIGHT - container_size) * 0.5f;

    iui_rect_t action_rect = {action_x, action_y, container_size,
                              container_size};
    iui_state_t comp_state =
        iui_icon_action(ctx, action_rect, icon, IUI_BOTTOM_APP_BAR_ICON_SIZE,
                        ctx->colors.on_surface, ctx->colors.on_surface_variant);

    state->action_count++;

    return comp_state == IUI_STATE_PRESSED;
}

static bool bottom_bar_fab(iui_context *ctx,
                           const iui_bottom_app_bar_state *state,
                           const char *icon,
                           iui_fab_size_t size)
{
    if (!ctx || !state || !icon)
        return false;

    /* FAB positioned on the right side */
    iui_fab_metrics_t fab = iui_fab_metrics(size);
    iui_rect_t fab_rect = {
        state->x + state->width - fab.size - IUI_BOTTOM_APP_BAR_FAB_OFFSET,
        state->y + (IUI_BOTTOM_APP_BAR_HEIGHT - fab.size) * 0.5f, fab.size,
        fab.size};
    return nav_fab(ctx, fab_rect, fab, icon);
}

static void bottom_bar_end(iui_context *ctx, iui_bottom_app_bar_state *state)
{
    if (!ctx || !state)
        return;

    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;
}

/* MD3 Side Sheet */

void ov_side_sheet_open(iui_side_sheet_state *state)
{
    if (state)
        state->open = true;
}

void ov_side_sheet_close(iui_side_sheet_state *state)
{
    if (state)
        state->open = false;
}

bool ov_side_sheet_begin(iui_context *ctx,
                         iui_side_sheet_state *state,
                         float screen_width,
                         float screen_height)
{
    if (!ctx || !state)
        return false;

    iui_anim_step(&state->anim_progress, state->open, ctx->delta_time);

    /* Close if fully hidden. A visible modal sheet re-enters its modal each
     * frame so its content accepts input.
     */
    bool shown = state->open || state->anim_progress >= 0.01f;
    if (!shown)
        state->anim_progress = 0.0f;
    bool modal = state->modal && state->anim_progress > 0.0f;
    if (!iui_overlay_modal_enter(ctx, state, modal) && modal)
        return false;
    if (!shown)
        return false;

    /* Escape closes the sheet (it animates out) */
    if (state->open && iui_surface_escape(ctx, state, state->modal))
        ov_side_sheet_close(state);

    /* For standard (non-modal) sheets, push an input layer to block clicks to
     * widgets underneath
     */
    if (!state->modal)
        iui_push_layer(ctx, &state->layer_id);

    /* Dimensions */
    float sheet_width = state->width > 0 ? state->width : IUI_SIDE_SHEET_WIDTH;
    if (sheet_width > screen_width)
        sheet_width = screen_width;

    float sheet_height = screen_height;

    /* Animate from right edge */
    float animated_x = screen_width - (sheet_width * state->anim_progress);

    /* The scrim, border, shadow and surface are drawn over the screen, not
     * clipped to a window the sheet is begun in.
     */
    bool screen_clipped = iui_push_screen_clip(ctx);

    /* Draw scrim for modal sheet */
    bool scrim = state->modal && state->anim_progress > 0.01f;
    if (scrim)
        iui_draw_scrim(ctx, (iui_rect_t) {0, 0, screen_width, screen_height},
                       state->anim_progress);

    /* Draw sheet background (surface color, elevated slightly if standard) */
    iui_rect_t sheet_rect = {animated_x, 0, sheet_width, sheet_height};
    iui_elevation_t elevation =
        state->modal ? IUI_ELEVATION_2 : IUI_ELEVATION_1;

    /* Draw left border for standard sheets (outline variant) */
    if (!state->modal) {
        iui_rect_t border_rect = {animated_x - 1.f, 0, 1.f, sheet_height};
        iui_emit_box(ctx, border_rect, 0.f, ctx->colors.outline_variant);
    }

    iui_draw_elevated_box(ctx, sheet_rect, 0.f, elevation,
                          ctx->colors.surface_container_low);
    if (screen_clipped)
        iui_pop_clip(ctx);

    /* Register blocking region for both modal and standard sheets */
    iui_register_blocking_region(ctx, sheet_rect);

    /* Save caller layout to be restored in end() */
    state->saved_layout_x = ctx->layout.x;
    state->saved_layout_y = ctx->layout.y;
    state->saved_layout_w = ctx->layout.width;
    state->saved_layout_h = ctx->layout.height;

    /* Setup layout for sheet content */
    state->x = animated_x;
    state->y = 0;
    state->height = sheet_height;

    /* Using a fixed absolute layout for internal elements (you can also just
     * set ctx->layout)
     */
    ctx->layout.x = animated_x + IUI_SIDE_SHEET_PADDING;
    ctx->layout.y = IUI_SIDE_SHEET_PADDING;
    ctx->layout.width = sheet_width - IUI_SIDE_SHEET_PADDING * 2;
    ctx->layout.height = sheet_height - IUI_SIDE_SHEET_PADDING * 2;

    /* Clip sheet content to the sheet, not to a window it is begun in */
    state->clipped = iui_push_edge_clip(ctx, sheet_rect);

    /* A left press on the scrim closes the sheet and is consumed so it does not
     * reach the content behind it, as for the drawer and bottom sheet. Only the
     * top owner handles it: a menu open inside the sheet closes first.
     */
    if (scrim &&
        iui_overlay_pressed_outside(ctx, state, sheet_rect, (iui_rect_t) {0}))
        ov_side_sheet_close(state);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_SIDE_SHEET, sheet_rect, 0.f);

    return true;
}

void ov_side_sheet_end(iui_context *ctx, iui_side_sheet_state *state)
{
    if (!ctx || !state)
        return;

    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;

    /* Remove this sheet's own input layer (no-op for modal sheets) */
    iui_remove_layer(ctx, state->layer_id);

    /* Restore caller layout */
    ctx->layout.x = state->saved_layout_x;
    ctx->layout.y = state->saved_layout_y;
    ctx->layout.width = state->saved_layout_w;
    ctx->layout.height = state->saved_layout_h;

    /* Release the modal of a sheet closed and hidden during this frame */
    iui_overlay_modal_end(ctx, state,
                          state->open || state->anim_progress >= 0.01f);
}

/* Navigation dispatch: one lifecycle for the rail, bar, drawer and bottom app
 * bar (see iui_nav_kind_t)
 */

bool iui_nav_begin(iui_context *ctx, const iui_nav_opts_t *nav)
{
    if (!ctx || !nav || !nav->state)
        return false;
    switch (nav->kind) {
    case IUI_NAV_RAIL:
        rail_begin(ctx, nav->state, nav->x, nav->y, nav->size);
        return true;
    case IUI_NAV_BAR:
        bar_begin(ctx, nav->state, nav->x, nav->y, nav->size, nav->total_items);
        return true;
    case IUI_NAV_DRAWER:
        return drawer_begin(ctx, nav->state, nav->x, nav->y, nav->size);
    case IUI_NAV_BOTTOM_APP_BAR:
        bottom_bar_begin(ctx, nav->state, nav->x, nav->y, nav->size);
        return true;
    case IUI_NAV_TOOLBAR:
        iui_toolbar_begin(ctx, nav->state, nav->x, nav->y, nav->size,
                          nav->total_items);
        return true;
    }
    return false;
}

bool iui_nav_item(iui_context *ctx,
                  const iui_nav_opts_t *nav,
                  const iui_nav_item_t *item)
{
    if (!ctx || !nav || !nav->state || !item)
        return false;
    switch (nav->kind) {
    case IUI_NAV_RAIL:
        if (item->type == IUI_NAV_ITEM_FAB)
            return rail_fab(ctx, nav->state, item->icon);
        if (item->type == IUI_NAV_ITEM_DESTINATION)
            return rail_item(ctx, nav->state, item->icon, item->label,
                             item->index);
        return false;
    case IUI_NAV_BAR:
        return item->type == IUI_NAV_ITEM_DESTINATION &&
               bar_item(ctx, nav->state, item->icon, item->label, item->index);
    case IUI_NAV_DRAWER:
        if (item->type == IUI_NAV_ITEM_DIVIDER) {
            drawer_divider(ctx, nav->state);
            return false;
        }
        return item->type == IUI_NAV_ITEM_DESTINATION &&
               drawer_item(ctx, nav->state, item->icon, item->label,
                           item->index);
    case IUI_NAV_BOTTOM_APP_BAR:
        if (item->type == IUI_NAV_ITEM_FAB)
            return bottom_bar_fab(ctx, nav->state, item->icon, item->fab_size);
        return item->type == IUI_NAV_ITEM_DESTINATION &&
               bottom_bar_action(ctx, nav->state, item->icon);
    case IUI_NAV_TOOLBAR:
        if (item->type == IUI_NAV_ITEM_OVERFLOW)
            return iui_toolbar_overflow(ctx, nav->state);
        return item->type == IUI_NAV_ITEM_DESTINATION &&
               iui_toolbar_action(ctx, nav->state, item->icon, item->label);
    }
    return false;
}

void iui_nav_end(iui_context *ctx, const iui_nav_opts_t *nav)
{
    if (!ctx || !nav || !nav->state)
        return;
    switch (nav->kind) {
    case IUI_NAV_RAIL:
        rail_end(ctx, nav->state);
        break;
    case IUI_NAV_BAR:
        bar_end(ctx, nav->state);
        break;
    case IUI_NAV_DRAWER:
        drawer_end(ctx, nav->state);
        break;
    case IUI_NAV_BOTTOM_APP_BAR:
        bottom_bar_end(ctx, nav->state);
        break;
    case IUI_NAV_TOOLBAR:
        iui_toolbar_end(ctx, nav->state);
        break;
    }
}
