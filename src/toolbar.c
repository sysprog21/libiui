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
    uint32_t fill = state->vibrant ? ctx->colors.primary_container
                                   : ctx->colors.surface_container;

    if (state->floating) {
        /* As wide as its actions, centered in @width */
        state->cell = box + IUI_TOOLBAR_ITEM_GAP;
        bar.width = 2.f * IUI_TOOLBAR_PADDING + (float) n * state->cell -
                    (n ? IUI_TOOLBAR_ITEM_GAP : 0.f);
        bar.width = fminf(bar.width, width);
        bar.x = x + (width - bar.width) * 0.5f;
        state->x = bar.x + IUI_TOOLBAR_PADDING;
        iui_draw_shadow(ctx, bar, h * 0.5f, IUI_ELEVATION_3);
        iui_emit_box(ctx, bar, h * 0.5f, fill);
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
        iui_emit_box(ctx, bar, 0.f, fill);
        iui_md3_track(ctx, IUI_MD3_COMP_TOOLBAR_DOCKED, bar, 0.f);
    }
    state->y = y + (h - box) * 0.5f;
    state->bar = bar;
    state->action_count = 0;

    /* The content is clipped to the bar; end pops only what was pushed */
    state->clipped = iui_push_clip(ctx, bar);
}

/* One action of @rect: focusable in declaration order, pressed by a click or by
 * Enter or Space while focused. A label is drawn under the icon, cut at the
 * rect. The container is a circle, or a rounded rectangle when it is wider.
 */
static bool toolbar_action_at(iui_context *ctx,
                              const iui_toolbar_state *tb,
                              iui_rect_t rect,
                              const char *icon,
                              const char *label)
{
    bool vibrant = tb->vibrant;

    /* An action the bar itself cuts off entirely is neither drawn, focusable
     * nor pressable: Tab must not land on something that cannot be seen. It
     * still takes its ID, so an equal label after it keeps its own. The test
     * uses the bar, not the whole clip: an enclosing viewport is no reason to
     * drop an action from the focus order.
     */
    const char *name = label ? label : icon;
    const iui_rect_t *bar = &tb->bar;
    /* Written as comparisons so a NaN edge cuts the action off */
    if (!(rect.x < bar->x + bar->width && rect.x + rect.width > bar->x &&
          rect.y < bar->y + bar->height && rect.y + rect.height > bar->y)) {
        iui_widget_claim(ctx, name, rect, NULL);
        return false;
    }

    float corner = fminf(rect.width, rect.height) * 0.5f;
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    uint32_t id = iui_widget_register(ctx, name, rect);
    bool focused = iui_widget_is_focused(ctx, id);
    bool pressed =
        state == IUI_STATE_PRESSED || (focused && iui_activation_key(ctx));

    if (focused)
        iui_draw_focus_ring(ctx, rect, corner);

    /* The plain scheme's state layer is on_surface, as before the vibrant one
     */
    uint32_t ink = vibrant ? ctx->colors.on_primary_container
                           : ctx->colors.on_surface_variant;
    iui_draw_hover_layer(ctx, rect, corner,
                         vibrant ? ink : ctx->colors.on_surface, state);
    if (focused)
        iui_draw_focus_inner(ctx, rect, corner);

    float cx = rect.x + rect.width * 0.5f;
    float icon_y = label ? rect.y + IUI_TOOLBAR_LABEL_ICON_TOP +
                               IUI_TOOLBAR_ICON_SIZE * 0.5f
                         : rect.y + rect.height * 0.5f;
    iui_draw_icon(ctx, cx, icon_y, IUI_TOOLBAR_ICON_SIZE, icon, ink);
    /* Without a clip slot the label could spill into the next cell */
    if (label && iui_push_clip(ctx, rect)) {
        iui_draw_text_centered(
            ctx,
            (iui_rect_t) {
                rect.x,
                rect.y + IUI_TOOLBAR_LABEL_ICON_TOP + IUI_TOOLBAR_ICON_SIZE,
                rect.width,
                rect.height - IUI_TOOLBAR_LABEL_ICON_TOP -
                    IUI_TOOLBAR_ICON_SIZE},
            label, ink);
        iui_pop_clip(ctx);
    }
    return pressed;
}

/* The rect of the next action: 48dp square, or the whole cell when it has a
 * label, centered on the same point
 */
static iui_rect_t toolbar_next_rect(const iui_toolbar_state *state,
                                    bool labeled)
{
    float box = IUI_TOOLBAR_ICON_CONTAINER_SIZE;
    float cx =
        state->x + (float) state->action_count * state->cell + box * 0.5f;
    float w =
        labeled ? fmaxf(box, state->cell -
                                 (state->floating ? IUI_TOOLBAR_ITEM_GAP : 0.f))
                : box;
    return (iui_rect_t) {cx - w * 0.5f, state->y, w, box};
}

bool iui_toolbar_action(iui_context *ctx,
                        iui_toolbar_state *state,
                        const char *icon,
                        const char *label)
{
    if (!ctx || !state || !icon)
        return false;
    iui_rect_t rect = toolbar_next_rect(state, label != NULL);
    state->action_count++;
    return toolbar_action_at(ctx, state, rect, icon, label);
}

bool iui_toolbar_overflow(iui_context *ctx, iui_toolbar_state *state)
{
    if (!ctx || !state)
        return false;
    iui_rect_t rect = toolbar_next_rect(state, false);
    state->action_count++;
    bool pressed = toolbar_action_at(ctx, state, rect, "more_vert", NULL);
    if (pressed)
        state->overflow_open = !state->overflow_open;
    /* The menu opens under the action, its left edge at the action's */
    state->overflow_x = rect.x;
    state->overflow_y = rect.y + rect.height;
    return pressed;
}

void iui_toolbar_end(iui_context *ctx, iui_toolbar_state *state)
{
    if (!ctx || !state)
        return;
    if (state->clipped)
        iui_pop_clip(ctx);
    state->clipped = false;
}
