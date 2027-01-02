/* Host-contract examples copied into docs/embedding.md */

/* example: embed-keys */
/* Keys the host forwards as key events; everything else is text */
static bool host_is_navigation_key(int key)
{
    switch (key) {
    case IUI_KEY_ENTER:
    case IUI_KEY_BACKSPACE:
    case IUI_KEY_DELETE:
    case IUI_KEY_ESCAPE:
    case IUI_KEY_LEFT:
    case IUI_KEY_RIGHT:
    case IUI_KEY_UP:
    case IUI_KEY_DOWN:
    case IUI_KEY_HOME:
    case IUI_KEY_END:
        return true;
    default:
        return false;
    }
}

/* A key press and the text it types come from different host events; send each
 * one once. Enter, Backspace and the arrows are key events; printable text,
 * the space bar included, is a character event. A printable key sent as a key
 * is ignored by text fields, and Enter sent as a character is ignored too.
 */
static void host_on_key_down(iui_context *ctx, int key, bool shift)
{
    if (key == IUI_KEY_TAB) {
        if (shift)
            iui_focus_prev(ctx);
        else
            iui_focus_next(ctx);
    } else if (host_is_navigation_key(key)) {
        iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = key});
    } /* a printable key waits for its text event */
}

static void host_on_text(iui_context *ctx, uint32_t codepoint)
{
    /* One code point lands per frame: queue fast typing (ports/port.h has
     * iui_port_key_queue) and deliver the oldest each frame.
     */
    if (codepoint >= 32)
        iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = (int) codepoint});
}
/* end */

/* example: embed-flush */
/* A display with @pages framebuffers (1 or 2) shows, when a page is updated,
 * what was drawn @pages frames before. Flush the union of this frame's ink
 * bounds and those of the previous @pages frames, or pixels a shorter list no
 * longer covers stay on the screen.
 */
#define DISPLAY_PAGES 2

static iui_rect_t rect_union(iui_rect_t a, iui_rect_t b)
{
    if (a.width <= 0.f || a.height <= 0.f)
        return b;
    if (b.width <= 0.f || b.height <= 0.f)
        return a;
    float x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
    float x1 = a.x + a.width > b.x + b.width ? a.x + a.width : b.x + b.width;
    float y1 = a.y + a.height > b.y + b.height ? a.y + a.height : b.y + b.height;
    return (iui_rect_t) {x0, y0, x1 - x0, y1 - y0};
}

/* @history starts zeroed; @frame counts the frames flushed so far */
static iui_rect_t flush_region(iui_context *ctx,
                               iui_rect_t history[DISPLAY_PAGES],
                               unsigned *frame)
{
    iui_rect_t drawn = {0};
    iui_ink_bounds_get(ctx, &drawn); /* false: nothing visible was drawn */
    iui_rect_t region = drawn;
    for (int i = 0; i < DISPLAY_PAGES; i++)
        region = rect_union(region, history[i]);
    history[(*frame)++ % DISPLAY_PAGES] = drawn;
    return region; /* copy this rectangle to the display */
}
/* end */

/* Returns true when the last frame drew its text and the flush region has ink */
static bool api_example_embedding(void)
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
    iui_context *ctx = iui_init(&config);
    if (!ctx) {
        free(buffer);
        return false;
    }
    iui_ink_bounds_enable(ctx, true);
    iui_rect_t history[DISPLAY_PAGES] = {{0}};
    unsigned flushed = 0;
    float last_width = 0.f;
    host_watch = "Frame 3";
    host_watch_hits = 0;
    for (int frame = 0; frame < 4; frame++) {
        host_on_key_down(ctx, IUI_KEY_TAB, false);
        host_on_key_down(ctx, (int) ' ', false); /* printable: ignored here */
        host_on_text(ctx, ' ');
        iui_begin_frame(ctx, 1.f / 60.f);
        if (iui_begin_window(ctx, "W", 0, 0, 200, 100, IUI_WINDOW_PINNED)) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Frame %d", frame);
            iui_end_window(ctx);
        }
        iui_end_frame(ctx);
        iui_rect_t region = flush_region(ctx, history, &flushed);
        last_width = region.width;
    }
    host_watch = NULL;
    free(buffer);
    /* the last frame's text reached the renderer and the flush covers ink */
    return host_watch_hits == 1 && last_width > 0.f;
}
