/* Tabs component implementation */

#include "internal.h"

iui_value_result iui_tabs(iui_context *ctx,
                          int *selected_ptr,
                          int count,
                          const char *const *labels,
                          const char *const *icons,
                          iui_tab_style_t style)
{
    iui_value_result result = {0};
    if (!ctx || !ctx->current_window || !selected_ptr || !labels || count <= 0)
        return result;

    /* A selection outside the tabs is brought onto them, and reported */
    int selected = *selected_ptr;
    if (selected < 0)
        selected = 0;
    if (selected >= count)
        selected = count - 1;
    result.changed = selected != *selected_ptr;

    /* Calculate tab dimensions */
    float tab_height = IUI_TAB_HEIGHT;
    float container_width = ctx->layout.width;

    /* Tabs share the container width. Below the minimum tab width they are
     * squeezed to fit, not pushed past the container, and each tab clips its
     * content so labels do not run into their neighbors.
     */
    float tab_width = container_width / (float) count;
    bool squeezed = tab_width < IUI_TAB_MIN_WIDTH;

    /* Ask auto-sizing windows for the minimum width */
    float required_width = (float) count * IUI_TAB_MIN_WIDTH;
    iui_require_content_width(ctx, required_width);

    float tabs_x = ctx->layout.x, tabs_y = ctx->layout.y;

    /* Draw container background (surface color) */
    iui_rect_t container_rect = {tabs_x, tabs_y, container_width, tab_height};
    iui_emit_box(ctx, container_rect, 0.f, ctx->colors.surface);

    /* Track component for MD3 validation */
    iui_md3_track(ctx, IUI_MD3_COMP_TAB, container_rect, 0.f);

    /* Animation state for indicator sliding
     *
     * Use a unique ID based on the labels pointer address for animation
     * tracking
     */
    void *anim_id = (void *) ((uintptr_t) labels ^ 0x7AB5);

    /* Calculate indicator position with animation */
    float indicator_x;
    if (ctx->animation.widget == anim_id && ctx->animation.t < 1.f) {
        indicator_x =
            lerp_float(ctx->animation.value_key0, ctx->animation.value_key1,
                       ease_out_back(ctx->animation.t));
    } else {
        indicator_x = tabs_x + tab_width * selected;
    }

    /* Draw each tab; the indicator of this frame still follows the old choice
     */
    int chosen = selected;
    float tab_x = tabs_x;
    float selected_label_w = 0.f; /* for the primary indicator */

    for (int i = 0; i < count; i++) {
        if (!labels[i]) {
            tab_x += tab_width;
            continue;
        }

        bool is_selected = (i == selected);
        iui_rect_t tab_rect = {
            .x = tab_x,
            .y = tabs_y,
            .width = tab_width,
            .height = tab_height,
        };

        /* Get component state for hover/press */
        iui_state_t state = iui_get_component_state(ctx, tab_rect, false);

        /* Draw state layer for hover/press (only for non-selected tabs in
         * primary style)
         */
        if (!is_selected)
            iui_draw_hover_layer(ctx, tab_rect, 0.f, ctx->colors.on_surface,
                                 state);

        bool clipped = squeezed && iui_push_clip(ctx, tab_rect);

        /* Determine text/icon colors based on selection state */
        uint32_t content_color =
            is_selected ? ctx->colors.primary : ctx->colors.on_surface_variant;
        float label_w = iui_get_text_width(ctx, labels[i]);
        if (is_selected)
            selected_label_w = label_w;

        if (icons && icons[i]) {
            /* Tab with icon + label (stacked vertically) */
            float icon_size = IUI_TAB_ICON_SIZE;
            float total_height =
                icon_size + IUI_TAB_ICON_LABEL_GAP + iui_text_line_height(ctx);
            float content_start_y = tabs_y + (tab_height - total_height) * 0.5f;

            /* Draw icon */
            float icon_cx = tab_x + tab_width * 0.5f,
                  icon_cy = content_start_y + icon_size * 0.5f;
            iui_draw_icon(ctx, icon_cx, icon_cy, icon_size, icons[i],
                          content_color);

            /* Draw label below icon */
            iui_rect_t label_rect = {
                tab_x, content_start_y + icon_size + IUI_TAB_ICON_LABEL_GAP,
                tab_width, iui_text_line_height(ctx)};
            iui_draw_text_centered_w(ctx, label_rect, labels[i], label_w,
                                     content_color);
        } else {
            /* Label only (centered in the tab) */
            iui_draw_text_centered_w(ctx, tab_rect, labels[i], label_w,
                                     content_color);
        }
        if (clipped)
            iui_pop_clip(ctx);

        /* A press on a tab activates it; on another one it also chooses it */
        result.activated |= state == IUI_STATE_PRESSED;
        if (state == IUI_STATE_PRESSED && !is_selected) {
            /* Start animation for indicator sliding */
            ctx->animation = (iui_animation) {
                .value_key0 = tabs_x + tab_width * selected,
                .value_key1 = tabs_x + tab_width * i,
                .widget = anim_id,
                .t = 0.f,
            };
            chosen = i;
            result.changed = result.committed = true;
        }

        tab_x += tab_width;
    }

    /* Bottom divider (outline_variant) first, so the indicator lies on it */
    iui_rect_t divider_rect = {tabs_x, tabs_y + tab_height - 1.f,
                               container_width, 1.f};
    iui_emit_box(ctx, divider_rect, 0.f, ctx->colors.outline_variant);

    /* MD3 active indicator, in primary. Primary tabs: as wide as the selected
     * tab's content (at least IUI_TAB_INDICATOR_MIN_WIDTH), 3dp, rounded top
     * corners. Secondary tabs: the full tab width, 2dp, square.
     */
    bool primary = style == IUI_TAB_PRIMARY;
    float indicator_width = tab_width;
    float indicator_height = IUI_TAB_SECONDARY_INDICATOR_HEIGHT;
    if (primary) {
        float content_w = selected_label_w;
        if (icons && icons[selected])
            content_w = fmaxf(content_w, IUI_TAB_ICON_SIZE);
        indicator_width =
            fminf(tab_width, fmaxf(content_w, IUI_TAB_INDICATOR_MIN_WIDTH));
        indicator_x += (tab_width - indicator_width) * 0.5f;
        indicator_height = IUI_TAB_INDICATOR_HEIGHT;
    }
    float indicator_y = tabs_y + tab_height - indicator_height;
    iui_rect_t indicator_rect = {indicator_x, indicator_y, indicator_width,
                                 indicator_height};
    if (primary && iui_push_clip(ctx, indicator_rect)) {
        /* Round only the top: draw twice as tall and cut off the bottom */
        iui_rect_t rounded = indicator_rect;
        rounded.height *= 2.f;
        iui_emit_box(ctx, rounded, indicator_height, ctx->colors.primary);
        iui_pop_clip(ctx);
    } else {
        iui_emit_box(ctx, indicator_rect, 0.f, ctx->colors.primary);
    }

    /* Advance layout cursor */
    ctx->layout.y += tab_height + ctx->padding;

    *selected_ptr = chosen;
    return result;
}
