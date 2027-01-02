/* The recipes of docs/customization.md. Each returns what its test checks. */

#ifndef CONFIG_FEATURE_ACCESSIBILITY
/* Without the accessibility feature there is no contrast validator: the recipe
 * still installs its theme, and only the check is skipped
 */
#define iui_theme_validate_contrast(theme) ((void) (theme), 0)
#endif

static int recipe_theme(iui_context *ctx)
{
    /* example: recipe-theme */
    /* Start from a built-in theme, change the roles, check the contrast and
     * install the result. iui_set_theme() copies it.
     */
    iui_theme_t brand = *iui_theme_dark();
    brand.primary = 0xff7fd6a2;
    brand.on_primary = 0xff003822;
    brand.primary_container = 0xff005234;
    brand.on_primary_container = 0xff9af3bd;
    int failures = iui_theme_validate_contrast(&brand);
    if (failures == 0)
        iui_set_theme(ctx, &brand);
    /* end */
    return failures;
}

static void recipe_type(iui_context *ctx)
{
    /* example: recipe-type */
    /* Text in the roles of the type scale: each role has a fixed size, and the
     * layout moves down by 1.2 times that size.
     */
    iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT, "Settings");
    iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT, "%d items", 3);
    iui_text_styled(ctx, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Updated today");
    /* end */
}

static iui_context *recipe_config(void *storage, float font_height)
{
    /* example: recipe-size */
    /* The font height of the config sets the base size: the row height
     * (1.5 times it) and the corner radius follow it. Pick it once, at init.
     */
    iui_config_t config = {
        .buffer = storage,
        .buffer_size = iui_min_memory_size(),
        .font_height = font_height, /* 14 for a dense UI, 20 for a large one */
        .renderer = {.draw_box = host_draw_box,
                     .draw_text = host_draw_text,
                     .set_clip_rect = host_set_clip,
                     .text_width = host_text_width},
    };
    iui_context *ctx = iui_init(&config);
    /* end */
    return ctx;
}

#if defined(CONFIG_MODULE_BASIC)
static void recipe_restyle(iui_context *ctx, float *first, float *second)
{
    /* example: recipe-restyle */
    /* Options restyle one instance; the next widget keeps the theme's look. */
    iui_slider_options warm = {
        .active_track_color = 0xffd9822b,
        .handle_color = 0xffd9822b,
    };
    iui_slider(ctx, first, 0.f, 100.f, 1.f, &warm);
    iui_slider(ctx, second, 0.f, 100.f, 1.f, NULL);
    iui_button(ctx, &(iui_button_options) {.label = "Save",
                                           .style = IUI_BUTTON_FILLED});
    /* end */
}
#endif

static bool recipe_style(iui_context *ctx)
{
    /* example: recipe-style */
    /* A denser type scale and tighter gaps for this context. Tables that the
     * descriptor leaves NULL keep their values, and other contexts are not
     * touched. Call it once, not per frame.
     */
    iui_typography_scale dense = {
        .headline_small = 20.f, .title_large = 18.f,  .title_medium = 14.f,
        .title_small = 12.f,    .body_large = 14.f,   .body_medium = 12.f,
        .body_small = 11.f,     .label_large = 12.f,  .label_medium = 11.f,
        .label_small = 10.f,
    };
    iui_spacing_tokens tight = {0.f, 2.f, 4.f, 6.f, 8.f, 12.f, 16.f, 24.f};
    bool ok = iui_set_style(ctx, &(iui_style) {.version = IUI_STYLE_VERSION,
                                               .size = sizeof(iui_style),
                                               .typography = &dense,
                                               .spacing = &tight});
    /* end */
    return ok;
}
