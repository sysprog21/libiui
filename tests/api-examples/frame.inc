/* Frame skeleton and context lifecycle examples.
 *
 * docs/api-map.md is generated from the marked blocks in these files: a line
 * "example: <symbol> ..." opens a block for the listed symbols, "skeleton"
 * opens the canonical frame, and "end" closes a block. Each block is compiled
 * and run by tests/test-api-examples.c, so it cannot drift from the API.
 */

/* Returns true when each of the 3 frames drew its label */
static bool api_example_frame(void)
{
    host_watch = "Clicked";
    host_watch_hits = 0;
    /* skeleton */
    /* 1. Init, once: the caller owns the buffer and frees it after the context */
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = {.draw_box = host_draw_box,
                     .draw_text = host_draw_text,
                     .set_clip_rect = host_set_clip,
                     .text_width = host_text_width},
    };
    iui_context *ctx = iui_init(&config); /* NULL: iui_init_result() says why */
    if (!ctx) {
        free(buffer);
        return false;
    }
    int clicks = 0;

    for (int frame = 0; frame < 3; frame++) {
        /* 2. Input: deliver the events the host collected since the last frame */
        iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = 40.f, .y = 30.f});

        /* 3. Begin the frame, then build the UI from widgets */
        iui_begin_frame(ctx, 1.f / 60.f);
        if (iui_begin_window(ctx, "Demo", 0, 0, 320, 240, IUI_WINDOW_PINNED)) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Clicked %d times", clicks);
            iui_newline(ctx);
            if (iui_button(ctx, &(iui_button_options) {.label = "Click me"}))
                clicks++;
            iui_end_window(ctx);
        }

        /* 4. End the frame, then read the status: errors are set, not thrown */
        iui_end_frame(ctx);
        if (iui_get_status(ctx) != IUI_OK)
            break;

        /* 5. Render: the callbacks drew into your framebuffer while the widgets
         * ran, so present it now (or flush the region iui_ink_bounds_get()
         * reports)
         */
    }
    free(buffer);
    /* end */
    host_watch = NULL;
    return host_watch_hits == 3; /* a status that stops the loop draws fewer */
}

/* Returns true when the calls behaved as their comments say */
static bool api_example_lifecycle(void)
{
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = {.draw_box = host_draw_box,
                     .draw_text = host_draw_text,
                     .set_clip_rect = host_set_clip,
                     .text_width = host_text_width},
    };

    /* example: iui_min_memory_size */
    size_t bytes = iui_min_memory_size(); /* size of the buffer to hand over */
    /* end */
    (void) bytes;

    /* example: iui_init_checked iui_init_result */
    /* iui_init(&config) is this call with the header's own signature */
    iui_context *ctx = iui_init_checked(&config, IUI_CONFIG_SIGNATURE);
    if (!ctx && iui_init_result() == IUI_INIT_ERR_MISMATCH)
        puts("library and client were built with different capacities");
    /* end */
    if (!ctx) {
        free(buffer);
        return false;
    }

    /* example: iui_set_renderer_ext */
    /* the library copies the extension; unknown bits and a newer version are
     * ignored, and NULL restores the defaults
     */
    iui_renderer_ext_t ext = {.size = sizeof(ext),
                              .version = IUI_RENDERER_EXT_VERSION,
                              .caps = 0};
    bool ext_accepted = iui_set_renderer_ext(ctx, &ext);
    if (!ext_accepted)
        puts("extension refused: size below the header");
    /* end */

    /* example: iui_get_memory_stats */
    /* after some frames: how full did the fixed tables get? */
    iui_memory_stats_t stats = {0};
    if (iui_get_memory_stats(ctx, &stats, false))
        printf("focusable widgets: peak %u of %u\n",
               (unsigned) stats.focus_widgets.peak,
               (unsigned) stats.focus_widgets.capacity);
    /* end */

    /* example: iui_begin_frame iui_end_frame iui_begin_window iui_end_window iui_get_status iui_get_status_detail */
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_begin_window(ctx, "Settings", 10, 10, 200, 120, IUI_WINDOW_PINNED)) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
    if (iui_get_status(ctx) != IUI_OK)
        printf("frame problem: detail %d\n", (int) iui_get_status_detail(ctx));
    /* end */

    /* example: iui_input */
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = 12.f, .y = 34.f});
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS, .pressed = IUI_MOUSE_LEFT});
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = IUI_KEY_ENTER});
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = 'a'});
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_SCROLL, .x = 0.f, .y = -1.f});
    /* end */
    bool ok = bytes > 0 && ext_accepted && iui_get_status(ctx) == IUI_OK &&
              stats.focus_widgets.capacity > 0;
    free(buffer);
    return ok;
}
