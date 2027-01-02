/*
 * Toolbar: a 64dp bar of 48dp action containers, docked or floating. It is
 * drawn through the navigation dispatch (IUI_NAV_TOOLBAR).
 */

#include "internal.h"

void iui_toolbar_begin(iui_context *ctx,
                       iui_toolbar_state *state,
                       float x,
                       float y,
                       float width,
                       int total_items)
{
    if (!ctx || !state)
        return;

    float box = IUI_TOOLBAR_ICON_CONTAINER_SIZE;
    float h = IUI_TOOLBAR_HEIGHT;
    iui_rect_t bar = {x, y, width, h};
    int n = total_items > 0 ? total_items : 0;

    if (state->floating) {
        /* As wide as its actions, centered in @width */
        state->cell = box + IUI_TOOLBAR_ITEM_GAP;
        bar.width = 2.f * IUI_TOOLBAR_PADDING + (float) n * state->cell -
                    (n ? IUI_TOOLBAR_ITEM_GAP : 0.f);
        bar.width = fminf(bar.width, width);
        bar.x = x + (width - bar.width) * 0.5f;
        state->x = bar.x + IUI_TOOLBAR_PADDING;
        iui_draw_shadow(ctx, bar, h * 0.5f, IUI_ELEVATION_3);
        iui_emit_box(ctx, bar, h * 0.5f, ctx->colors.surface_container);
        iui_md3_track(ctx, IUI_MD3_COMP_TOOLBAR_FLOATING, bar, h * 0.5f);
    } else {
        /* Equal cells centered across the bar when the count is known, each
         * 48dp to a 48dp action and a wide gap; else packed at the left
         */
        float max_cell = box + IUI_TOOLBAR_DOCKED_MAX_GAP;
        state->cell = box + IUI_TOOLBAR_ITEM_GAP;
        state->x = x + IUI_TOOLBAR_DOCKED_PADDING;
        if (n) {
            state->cell = fminf(fmaxf(width / (float) n, box), max_cell);
            state->x =
                x +
                (width - (float) n * state->cell + state->cell - box) * 0.5f;
        }
        iui_emit_box(ctx, bar, 0.f, ctx->colors.surface_container);
        iui_md3_track(ctx, IUI_MD3_COMP_TOOLBAR_DOCKED, bar, 0.f);
    }
    state->y = y + (h - box) * 0.5f;
    state->action_count = 0;

    /* The content is clipped to the bar; end pops only what was pushed */
    state->clipped = iui_push_clip(ctx, bar);
}

bool iui_toolbar_action(iui_context *ctx,
                        iui_toolbar_state *state,
                        const char *icon)
{
    if (!ctx || !state || !icon)
        return false;

    float box = IUI_TOOLBAR_ICON_CONTAINER_SIZE;
    iui_rect_t rect = {state->x + (float) state->action_count * state->cell,
                       state->y, box, box};
    state->action_count++;
    return iui_icon_action(ctx, rect, icon, IUI_TOOLBAR_ICON_SIZE,
                           ctx->colors.on_surface,
                           ctx->colors.on_surface_variant) == IUI_STATE_PRESSED;
}

void iui_toolbar_end(iui_context *ctx, iui_toolbar_state *state)
{
    if (!ctx || !state)
        return;
    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;
}
