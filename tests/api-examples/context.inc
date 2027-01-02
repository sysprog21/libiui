/* Examples that run inside a window of a live frame: identity, theme, focus,
 * clipping, drawing and accessibility.
 */

static void api_example_context(iui_context *ctx)
{
    /* example: iui_push_id iui_pop_id */
    for (int i = 0; i < 3; i++) {
        /* rows with the same label stay distinct widgets, keyed by @i */
        if (iui_push_id(ctx, &i, sizeof(i))) {
            iui_button(ctx, &(iui_button_options) {.label = "Delete"});
            iui_pop_id(ctx);
        }
        iui_newline(ctx);
    }
    /* end */

    /* example: iui_get_theme iui_theme_dark iui_theme_light iui_set_theme */
    const iui_theme_t *current = iui_get_theme(ctx);
    iui_set_theme(ctx, iui_theme_dark());
    iui_set_theme(ctx, iui_theme_light());
    (void) current;
    /* end */

    /* example: iui_theme_from_seed */
    iui_theme_t seeded; /* rebuild on a seed or mode change, never per frame */
    if (iui_theme_from_seed(0xff6750a4, /* dark */ false, &seeded))
        iui_set_theme(ctx, &seeded);
    /* end */

#ifdef CONFIG_FEATURE_ACCESSIBILITY
    /* example: iui_relative_luminance iui_contrast_ratio iui_theme_validate_contrast */
    float luminance = iui_relative_luminance(0xff336699);
    float ratio = iui_contrast_ratio(0xff000000, 0xffffffff); /* 21:1 */
    int failures = iui_theme_validate_contrast(iui_theme_light());
    (void) luminance, (void) ratio, (void) failures;
    /* end */
#endif

    /* example: iui_set_focus iui_has_focus iui_get_focused_id iui_clear_focus */
    iui_set_focus(ctx, "Name"); /* by label, before or after drawing it */
    if (iui_has_focus(ctx, "Name"))
        printf("focused widget id %u\n", (unsigned) iui_get_focused_id(ctx));
    iui_clear_focus(ctx);
    /* end */

    /* example: iui_focus_next iui_focus_prev iui_focus_move */
    iui_focus_next(ctx);                 /* Tab */
    iui_focus_prev(ctx);                 /* Shift+Tab */
    iui_focus_move(ctx, IUI_FOCUS_DOWN); /* arrow key or D-pad */
    /* end */

    /* example: iui_push_clip iui_pop_clip */
    if (iui_push_clip(ctx, (iui_rect_t) {0.f, 0.f, 100.f, 40.f})) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Cut off at 100 by 40 pixels");
        iui_pop_clip(ctx);
    }
    /* end */

    /* example: iui_get_component_state */
    iui_rect_t box = {10.f, 10.f, 80.f, 24.f};
    iui_state_t state = iui_get_component_state(ctx, box, false);
    if (state == IUI_STATE_PRESSED)
        puts("pressed");
    /* end */

    /* example: iui_draw_shadow iui_draw_elevated_box */
    iui_draw_shadow(ctx, box, 8.f, IUI_ELEVATION_2);
    iui_draw_elevated_box(ctx, box, 8.f, IUI_ELEVATION_3, 0xffffffff);
    /* end */

    /* example: iui_draw_line iui_draw_circle iui_draw_arc iui_has_vector_primitives */
    /* each returns false when the renderer has no vector primitives */
    if (iui_has_vector_primitives(ctx)) {
        iui_draw_line(ctx, 0.f, 0.f, 50.f, 50.f, 2.f, 0xff000000);
        iui_draw_circle(ctx, 60.f, 30.f, 10.f, 0xff3366cc, 0xff000000, 1.f);
        iui_draw_arc(ctx, 60.f, 30.f, 16.f, 0.f, 3.14159f, 2.f, 0xffcc3333);
    }
    /* end */

#ifdef CONFIG_FEATURE_ANIMATION
    /* example: iui_ease iui_motion_progress */
    float eased = iui_ease(0.5f, IUI_EASING_STANDARD);
    iui_motion_config motion = {.enter_duration = 0.3f,
                                .exit_duration = 0.2f,
                                .enter_easing = IUI_EASING_EMPHASIZED_DECELERATE,
                                .exit_easing = IUI_EASING_EMPHASIZED_ACCELERATE};
    float progress = iui_motion_progress(0.15f, true, &motion);
    (void) eased, (void) progress;
    /* end */
#endif

    /* example: iui_spacing_snap */
    float gap = iui_spacing_snap(13.f); /* to the 4dp grid: 12 */
    /* end */
    (void) gap;

    /* example: iui_ink_bounds_enable iui_ink_bounds_get */
    iui_ink_bounds_enable(ctx, true);
    iui_rect_t drawn;
    if (iui_ink_bounds_get(ctx, &drawn))
        printf("flush %.0f,%.0f %.0fx%.0f\n", drawn.x, drawn.y, drawn.width, drawn.height);
    /* end */

#ifdef CONFIG_FEATURE_DAMAGE
    /* example: iui_damage_add iui_damage_get */
    /* The first frame is full damage; after it, mark what changes. A widget
     * that moves needs its old and its new extent. */
    iui_damage_add(ctx, (iui_rect_t) {20.f, 40.f, 100.f, 24.f}); /* old */
    iui_damage_add(ctx, (iui_rect_t) {60.f, 40.f, 100.f, 24.f}); /* new */
    iui_rect_t dirty[IUI_MAX_DAMAGE_RECTS];
    size_t dirty_count = iui_damage_get(ctx, dirty, IUI_MAX_DAMAGE_RECTS);
    for (size_t i = 0; i < dirty_count && i < IUI_MAX_DAMAGE_RECTS; i++)
        printf("flush %.0f,%.0f %.0fx%.0f\n", dirty[i].x, dirty[i].y,
               dirty[i].width, dirty[i].height);
    /* end */
#endif

#ifdef CONFIG_FEATURE_ACCESSIBILITY
    /* example: iui_set_a11y_callbacks iui_announce */
    iui_set_a11y_callbacks(ctx, &(iui_a11y_callbacks) {.announce = NULL});
    iui_announce(ctx, "Saved", IUI_A11Y_LIVE_POLITE); /* ignored without a callback */
    /* end */

    /* example: iui_a11y_notify iui_a11y_describe */
    iui_a11y_hint hint = {.label = "Volume",
                          .role = IUI_A11Y_ROLE_SLIDER,
                          .value_now = 40.f,
                          .value_min = 0.f,
                          .value_max = 100.f};
    iui_a11y_notify(ctx, &(iui_a11y_event_t) {.type = IUI_A11Y_EVENT_VALUE,
                                              .widget = &hint,
                                              .old_value = 40.f,
                                              .new_value = 50.f});
    char text[64];
    iui_a11y_describe(&hint, text, sizeof(text)); /* "Volume, slider, ..." */
    /* end */
#endif

    /* example: iui_set_style */
    /* Tighter gaps in this context only; NULL tables keep what they have */
    iui_spacing_tokens tight = {0.f, 2.f, 4.f, 6.f, 8.f, 12.f, 16.f, 24.f};
    iui_set_style(ctx, &(iui_style) {.version = IUI_STYLE_VERSION,
                                     .size = sizeof(iui_style),
                                     .spacing = &tight});
    /* end */
}
