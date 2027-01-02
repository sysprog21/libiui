/*
 * FAB menu: a FAB that opens a stack of actions. Closed it is a standard FAB;
 * open it is a close button with a pill for each action above it, right aligned
 * with the button. The caller owns the open flag.
 */

#include "internal.h"

/* A press or activation key on a widget drawn at @rect; @state is for the fill.
 * A widget the clip hides takes no key either.
 */
static bool fab_menu_press(iui_context *ctx,
                           iui_rect_t rect,
                           uint32_t id,
                           iui_state_t *state)
{
    iui_rect_t touch = rect;
    iui_expand_touch_target(&touch, IUI_ICON_BUTTON_TOUCH_TARGET);
    *state = iui_get_component_state(ctx, touch, false);
    if (*state == IUI_STATE_PRESSED)
        return true;
    if (!iui_widget_is_focused(ctx, id))
        return false;
    iui_rect_t shown = iui_clip_visible(ctx, rect);
    return shown.width > 0.f && shown.height > 0.f && iui_activation_key(ctx);
}

bool btn_fab_menu(iui_context *ctx, const iui_button_options *o)
{
    if (!ctx || !ctx->current_window || !o->open || !o->items || !o->count ||
        o->count > IUI_FAB_MENU_MAX) {
        if (ctx && o->count > IUI_FAB_MENU_MAX)
            iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_SEGMENTS);
        return false;
    }
    const float size = IUI_FAB_SIZE, corner = IUI_FAB_CORNER_RADIUS;
    iui_rect_t fab = {o->x, o->y, size, size};
    /* One name for both states keeps the keyboard focus on the button */
    uint32_t fab_id =
        iui_widget_register(ctx, o->label ? o->label : "Menu", fab);
    bool fab_focused = iui_widget_is_focused(ctx, fab_id);

    if (!*o->open) {
        if (fab_focused)
            iui_draw_focus_ring(ctx, fab, corner);
        bool pressed = btn_fab(ctx, o->x, o->y, o->icon, IUI_FAB_STANDARD);
        if (fab_focused)
            iui_draw_focus_inner(ctx, fab, corner);
        iui_rect_t shown = iui_clip_visible(ctx, fab);
        bool key = fab_focused && shown.width > 0.f && shown.height > 0.f &&
                   iui_activation_key(ctx);
        if (pressed || key)
            *o->open = true;
        return false;
    }

    /* A menu that cannot be drawn closes, so the caller is not left with an
     * open, invisible one
     */
    for (uint32_t i = 0; i < o->count; i++) {
        if (!o->items[i]) {
            *o->open = false;
            return false;
        }
    }

    /* Escape and a press elsewhere dismiss the menu, unless a modal is up */
    bool free_input = ctx->modal.depth == 0;
    bool escape = free_input && ctx->key_pressed == IUI_KEY_ESCAPE;
    if (escape)
        ctx->key_pressed = IUI_KEY_NONE;
    iui_vec2 at = iui_hit_pos(ctx);
    bool press = free_input && (ctx->mouse_pressed & IUI_MOUSE_LEFT) &&
                 !iui_layer_blocks_point(ctx, at);

    /* The close button: the FAB turned into a primary circle */
    iui_state_t state;
    bool pressed = fab_menu_press(ctx, fab, fab_id, &state);
    float round = size * 0.5f;
    if (fab_focused)
        iui_draw_focus_ring(ctx, fab, round);
    iui_draw_shadow(ctx, fab, round, IUI_ELEVATION_3);
    iui_emit_box(ctx, fab, round, ctx->colors.primary);
    iui_draw_hover_layer(ctx, fab, round, ctx->colors.on_primary, state);
    if (fab_focused)
        iui_draw_focus_inner(ctx, fab, round);
    iui_draw_icon(ctx, fab.x + round, fab.y + round, IUI_FAB_ICON_SIZE, "close",
                  ctx->colors.on_primary);
    iui_md3_track(ctx, IUI_MD3_COMP_FAB, fab, round);
    bool closing = escape || pressed;
    bool over = in_rect(&fab, at); /* the press is on the button or an item */
    bool item_focused = false;

    /* The items, the last nearest the button */
    bool chose = false;
    float y = o->y - IUI_FAB_MENU_BUTTON_GAP;
    for (uint32_t i = o->count; i-- > 0;) {
        const char *icon = o->item_icons ? o->item_icons[i] : NULL;
        float text_w = iui_get_text_width(ctx, o->items[i]);
        float w = 2.f * IUI_FAB_MENU_PADDING + text_w;
        if (icon)
            w += IUI_FAB_ICON_SIZE + IUI_FAB_EXTENDED_GAP;
        iui_rect_t r = {o->x + size - w, y - IUI_FAB_MENU_ITEM_HEIGHT, w,
                        IUI_FAB_MENU_ITEM_HEIGHT};
        y = r.y - IUI_FAB_MENU_ITEM_GAP;

        uint32_t id = iui_widget_register(ctx, o->items[i], r);
        bool focused = iui_widget_is_focused(ctx, id);
        bool hit = fab_menu_press(ctx, r, id, &state) && !escape;
        over |= in_rect(&r, at);
        item_focused |= focused;
        float pill = r.height * 0.5f;
        if (focused)
            iui_draw_focus_ring(ctx, r, pill);
        iui_draw_shadow(ctx, r, pill, IUI_ELEVATION_3);
        uint32_t ink = iui_fab_container(
            ctx, r, pill,
            state == IUI_STATE_DEFAULT && focused ? IUI_STATE_FOCUSED : state);
        if (focused)
            iui_draw_focus_inner(ctx, r, pill);

        float x = r.x + IUI_FAB_MENU_PADDING, cy = r.y + r.height * 0.5f;
        if (icon) {
            iui_draw_icon(ctx, x + IUI_FAB_ICON_SIZE * 0.5f, cy,
                          IUI_FAB_ICON_SIZE, icon, ink);
            x += IUI_FAB_ICON_SIZE + IUI_FAB_EXTENDED_GAP;
        }
        iui_internal_draw_text_w(ctx, x, cy - iui_text_line_height(ctx) * 0.5f,
                                 o->items[i], text_w, ink);
        iui_md3_track(ctx, IUI_MD3_COMP_FAB_MENU_ITEM, r, pill);

        if (hit && !chose) {
            chose = true;
            if (o->chosen)
                *o->chosen = (int) i;
        }
    }

    if (closing || chose || (press && !over)) {
        *o->open = false;
        /* The focused item goes with the menu: the button takes the focus */
        if (item_focused)
            iui_widget_focus(ctx, fab_id);
    }
    return chose;
}
