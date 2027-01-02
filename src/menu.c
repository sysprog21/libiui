/* Menu component implementation */

#include "internal.h"

/* Menu system */

void ov_menu_open(iui_menu_state *menu, float x, float y)
{
    if (!menu)
        return;

    menu->open = true;
    menu->x = x;
    menu->y = y;
    /* Measured again by the items, from the first frame on */
    menu->width = 0.f;
    menu->height = 0.f;
    menu->content_width = 0.f;
}

void ov_menu_close(iui_menu_state *menu)
{
    if (!menu)
        return;

    menu->open = false;
}

bool ov_menu_begin(iui_context *ctx,
                   iui_menu_state *menu,
                   const iui_menu_options *options)
{
    if (!ctx || !menu)
        return false;

    /* Enable modal blocking for click-outside-to-close: this blocks input to
     * widgets rendered before the menu. A menu closed since the last frame
     * (e.g. by ov_menu_close()) drops its modal instead.
     */
    if (!iui_overlay_modal_enter(ctx, menu, menu->open))
        return false;

    /* Escape closes the menu */
    if (iui_overlay_escape_end(ctx, menu)) {
        ov_menu_close(menu);
        return false;
    }

    /* Get menu dimensions from options or use defaults */
    float min_width = (options && options->min_width > 0.f)
                          ? options->min_width
                          : IUI_MENU_MIN_WIDTH,
          max_width = (options && options->max_width > 0.f)
                          ? options->max_width
                          : IUI_MENU_MAX_WIDTH;

    /* Fit the widest item measured last frame, within the limits; the items
     * measure again for the next frame
     */
    menu->width = fmaxf(min_width, menu->content_width);
    if (menu->width > max_width)
        menu->width = max_width;
    menu->content_width = 0.f;

    /* The background is drawn before the items are known, so use this menu's
     * height from the previous frame (ov_menu_open() zeroes it), or estimate ~4
     * items on the first frame. Keeping it per menu avoids one menu inheriting
     * another menu's height when they are switched.
     */
    float bg_height =
        (menu->height > 0.f)
            ? menu->height
            : (IUI_MENU_PADDING_V * 2.f + IUI_MENU_ITEM_HEIGHT * 4);

    /* MD3 corner radius for menus */
    float corner = 4.f;

    /* Draw shadow first (elevation level 3 for menus per MD3) */
    iui_rect_t bg_rect = {
        .x = menu->x,
        .y = menu->y,
        .width = menu->width,
        .height = bg_height,
    };
    iui_draw_shadow(ctx, bg_rect, corner, IUI_ELEVATION_3);

    /* Draw menu background */
    iui_emit_box(ctx, bg_rect, corner, ctx->colors.surface_container);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_MENU, bg_rect, corner);

    /* Reset height counter for this frame (will be accumulated by items) */
    menu->height = IUI_MENU_PADDING_V;

    /* Register blocking region for input layer system */
    iui_register_blocking_region(ctx, bg_rect);

    return true;
}

/* Draw menu item text @text of width @w at (@x, @y), cut to the @avail px after
 * @x within the item @row.
 */
static void menu_text(iui_context *ctx,
                      float x,
                      float y,
                      const char *text,
                      float w,
                      float avail,
                      iui_rect_t row,
                      uint32_t color)
{
    if (w <= avail) {
        iui_internal_draw_text_w(ctx, x, y, text, w, color);
        return;
    }
    if (avail <= 0.f ||
        !iui_push_clip(ctx, (iui_rect_t) {x, row.y, avail, row.height}))
        return;
    iui_internal_draw_text_w(ctx, x, y, text, w, color);
    iui_pop_clip(ctx);
}

bool ov_menu_item(iui_context *ctx,
                  iui_menu_state *menu,
                  const iui_overlay_item_t *item)
{
    if (!ctx || !menu || !menu->open || !item ||
        !iui_overlay_modal_owns(ctx, menu))
        return false;

    /* Handle divider */
    if (item->is_divider) {
        float div_y = menu->y + menu->height, div_h = IUI_MENU_DIVIDER_HEIGHT;
        float line_y = div_y + div_h * 0.5f;
        iui_emit_box(ctx,
                     (iui_rect_t) {menu->x + IUI_MENU_PADDING_H, line_y - 0.5f,
                                   menu->width - IUI_MENU_PADDING_H * 2.f, 1.f},
                     0.f, ctx->colors.outline_variant);

        menu->height += div_h;
        return false; /* Dividers are not clickable */
    }

    /* Handle gap (spacing without line) */
    if (item->is_gap) {
        menu->height += IUI_MENU_GAP_HEIGHT;
        return false; /* Gaps are not clickable */
    }

    /* Regular menu item */
    float item_y = menu->y + menu->height, item_h = IUI_MENU_ITEM_HEIGHT;

    iui_rect_t item_rect = {
        .x = menu->x,
        .y = item_y,
        .width = menu->width,
        .height = item_h,
    };

    /* Hit-tested on the part not clipped away */
    iui_state_t state = iui_get_component_state(ctx, item_rect, item->disabled);

    /* Hover/press layer only: disabled items dim their content instead */
    iui_draw_hover_layer(ctx, item_rect, 0.f, ctx->colors.on_surface, state);

    /* Calculate text color based on state */
    uint32_t text_color =
        iui_dim_if_disabled(ctx->colors.on_surface, item->disabled);

    /* Layout positions */
    float content_x = menu->x + IUI_MENU_PADDING_H,
          content_y = item_y + (item_h - iui_text_line_height(ctx)) * 0.5f;

    /* An icon and its gap to the text */
    float icon_w = IUI_MENU_ICON_SIZE + IUI_MENU_PADDING_H * 0.5f;

    /* Draw leading icon if present */
    if (item->leading_icon) {
        float icon_x = content_x + IUI_MENU_ICON_SIZE * 0.5f,
              icon_y = item_y + item_h * 0.5f;
        iui_draw_icon(ctx, icon_x, icon_y, IUI_MENU_ICON_SIZE,
                      item->leading_icon, text_color);
        content_x += icon_w;
    }

    /* Width this item needs: padding, icons with their gaps, the label and, one
     * padding apart from it, the trailing text. The texts are measured once,
     * for this and for drawing them.
     */
    float text_width = item->text ? iui_get_text_width(ctx, item->text) : 0.f;
    float trailing_width = item->trailing_text
                               ? iui_get_text_width(ctx, item->trailing_text)
                               : 0.f;
    int icons = (item->leading_icon != NULL) + (item->trailing_icon != NULL);
    float need = IUI_MENU_PADDING_H * 2.f + icon_w * (float) icons + text_width;
    if (item->trailing_text)
        need += IUI_MENU_PADDING_H + trailing_width;
    menu->content_width = fmaxf(menu->content_width, need);

    /* The menu may be capped narrower than the item needs. The shortcut is
     * right-aligned before the trailing icon but starts no further left than
     * the label; the label gets what is left before it. Each is cut to its own
     * space.
     */
    float text_end = menu->x + menu->width - IUI_MENU_PADDING_H;
    if (item->trailing_icon)
        text_end -= icon_w;
    float label_end = text_end;

    /* Draw trailing text (shortcuts) if present */
    if (item->trailing_text) {
        float trailing_x = fmaxf(content_x, text_end - trailing_width);
        label_end = trailing_x - IUI_MENU_PADDING_H;
        /* Use muted color for shortcut text */
        uint32_t shortcut_color =
            iui_dim_if_disabled(ctx->colors.on_surface_variant, item->disabled);
        menu_text(ctx, trailing_x, content_y, item->trailing_text,
                  trailing_width, text_end - trailing_x, item_rect,
                  shortcut_color);
    }

    /* Draw text */
    if (item->text)
        menu_text(ctx, content_x, content_y, item->text, text_width,
                  label_end - content_x, item_rect, text_color);

    /* Draw trailing icon if present */
    if (item->trailing_icon) {
        float icon_x = menu->x + menu->width - IUI_MENU_PADDING_H -
                       IUI_MENU_ICON_SIZE * 0.5f;
        float icon_y = item_y + item_h * 0.5f;
        iui_draw_icon(ctx, icon_x, icon_y, IUI_MENU_ICON_SIZE,
                      item->trailing_icon, text_color);
    }

    menu->height += item_h;
    return iui_overlay_clicked(ctx, state);
}

void ov_menu_end(iui_context *ctx, iui_menu_state *menu)
{
    if (!ctx || !menu)
        return;

    if (menu->open && iui_overlay_modal_owns(ctx, menu)) {
        /* Add bottom padding to final height */
        menu->height += IUI_MENU_PADDING_V;

        /* A new press outside the visible menu closes it. Presses, not
         * releases, so the release of the press that opened the menu does not
         * close it.
         */
        iui_rect_t menu_rect = {menu->x, menu->y, menu->width, menu->height};
        if (iui_overlay_pressed_outside(ctx, menu, menu_rect, (iui_rect_t) {0}))
            ov_menu_close(menu);
    }

    /* End modal content, releasing it if the menu closed during this frame */
    iui_overlay_modal_end(ctx, menu, menu->open);
}
