/*
 * Fuzz harness for the frame API: begin/end sequences and the widgets between
 *
 * An input is a script of frames. The first byte selects how it is run:
 *
 *   well-formed  Every window, scroll region, clip, box, id scope and modal
 *                that the script opens is closed again, in order, before the
 *                frame ends. The widgets it calls take extreme arguments (NaN,
 *                infinities, huge sizes, empty labels), and input events of
 *                every kind arrive between frames. Oracle: no crash, no
 *                sanitizer report, no hang, and the frame leaves nothing open
 *                (no window, clip, scroll region, box or input layer) and
 *                reports no unbalanced-scope misuse.
 *   misuse       The same script, but a scroll region, a clip push, a modal
 *                layer or a window may be left open, and pops may come in
 *                excess. These are the mistakes iui_end_window() and
 *                iui_end_frame() promise to recover from (see iui_status in
 *                iui.h). Oracle: the same, plus the next frame, which is
 *                well-formed, reports no error at all.
 *
 * Out of scope, because the API does not promise to survive them: calling
 * iui_end_window(), iui_scroll_end(), iui_layout_end(), iui_pop_id() or
 * iui_overlay_end() with nothing to end, ending a scope other than the
 * innermost one, calling a widget outside a window, a NULL or freed context,
 * and an enum with a value that is not one of its constants. The script never
 * does these.
 *
 * The harness is built twice, with the library the test profiles use (the
 * validation define set: the debug build) and without it (the release build);
 * both must meet the same oracle.
 */

#include <stdio.h>
#include <stdlib.h>

#include "fuzz-input.h"
#include "fuzz-mock.h"
#include "internal.h"
#include "iui.h"

#define MAX_FRAMES 6
#define MAX_OPS 48
#define MAX_OPEN 12

static void fail(const char *what)
{
    fprintf(stderr, "fuzz-frame: %s\n", what);
    abort();
}

static void mock_draw_line(float x0,
                           float y0,
                           float x1,
                           float y1,
                           float width,
                           uint32_t color,
                           void *user)
{
    (void) x0, (void) y0, (void) x1, (void) y1, (void) width, (void) color;
    (void) user;
}

static void mock_draw_circle(float cx,
                             float cy,
                             float radius,
                             uint32_t fill,
                             uint32_t stroke,
                             float stroke_width,
                             void *user)
{
    (void) cx, (void) cy, (void) radius, (void) fill, (void) stroke;
    (void) stroke_width, (void) user;
}

static void mock_draw_arc(float cx,
                          float cy,
                          float radius,
                          float a0,
                          float a1,
                          float width,
                          uint32_t color,
                          void *user)
{
    (void) cx, (void) cy, (void) radius, (void) a0, (void) a1, (void) width;
    (void) color, (void) user;
}

/* What is open, innermost last */
typedef enum { S_WINDOW, S_SCROLL, S_CLIP, S_BOX, S_ID, S_MODAL } scope_t;

typedef struct {
    iui_context *ctx;
    scope_t open[MAX_OPEN];
    int depth;
    iui_scroll_state scroll[MAX_OPEN];
    int scroll_index[MAX_OPEN]; /* the state an S_SCROLL scope uses */
    iui_edit_state edit;
    char text[32];
    bool flag[4];
    iui_checkbox_state_t check[4];
    int radio;
    bool misuse;
    bool stop; /* a leaked scope ends the script for the frame */
} script_t;

static const char *const labels[] = {"",
                                     "OK",
                                     "A longer label than the box",
                                     "%d",
                                     "\xC3\xA9\xE2\x82\xAC",
                                     "\xFF\xC0"};

static const char *label(fz_in *in)
{
    return labels[fz_u8(in) % (sizeof(labels) / sizeof(*labels))];
}

static bool is_open(const script_t *s, scope_t what)
{
    for (int i = 0; i < s->depth; i++)
        if (s->open[i] == what)
            return true;
    return false;
}

static void push(script_t *s, scope_t what)
{
    if (s->depth < MAX_OPEN)
        s->open[s->depth++] = what;
}

static const iui_overlay_opts_t modal_opts = {.kind = IUI_OVERLAY_MODAL,
                                              .id = "modal"};

/* Close the innermost scope */
static void close_top(script_t *s)
{
    iui_context *ctx = s->ctx;
    switch (s->open[--s->depth]) {
    case S_WINDOW:
        iui_end_window(ctx);
        break;
    case S_SCROLL:
        iui_scroll_end(ctx, &s->scroll[s->scroll_index[s->depth]]);
        break;
    case S_CLIP:
        iui_pop_clip(ctx);
        break;
    case S_BOX:
        iui_layout_end(ctx);
        break;
    case S_ID:
        iui_pop_id(ctx);
        break;
    case S_MODAL:
        iui_overlay_end(ctx, &modal_opts);
        break;
    }
}

/* A scope that an end call of the window or the frame recovers from */
static bool recoverable(scope_t what)
{
    return what == S_SCROLL || what == S_CLIP || what == S_MODAL ||
           what == S_WINDOW;
}

static void widget(script_t *s, fz_in *in)
{
    iui_context *ctx = s->ctx;
    switch (fz_u8(in) % 16) {
    case 0:
        iui_text(ctx, (iui_text_alignment_t) (fz_u8(in) % 3), "%s", label(in));
        break;
    case 1:
        iui_newline(ctx);
        break;
    case 2:
        iui_divider(ctx);
        break;
    case 3:
        iui_button(ctx, &(iui_button_options) {.label = label(in),
                                               .alignment = fz_u8(in) % 3});
        break;
    case 4:
        iui_checkbox(ctx, label(in), &s->check[fz_u8(in) % 4]);
        break;
    case 5:
        iui_switch(ctx, label(in), &s->flag[fz_u8(in) % 4], NULL, NULL);
        break;
    case 6:
        iui_radio(ctx, label(in), &s->radio, (int) (fz_u8(in) % 3));
        break;
    case 7: {
        float v = fz_float(in), lo = fz_float(in), hi = fz_float(in);
        iui_slider(ctx, &v, lo, hi, fz_float(in), NULL);
        break;
    }
    case 8: {
        float v = fz_float(in), max = fz_float(in);
        iui_progress_linear(ctx, v, max, fz_u8(in) & 1);
        break;
    }
    case 9:
        iui_textfield(ctx, s->text, sizeof(s->text), &s->edit, NULL);
        break;
    case 10:
        iui_list_item(ctx, &(iui_list_item_options) {.headline = label(in)});
        break;
    case 11: {
        float a = fz_float(in), b = fz_float(in), c = fz_float(in),
              d = fz_float(in);
        iui_draw_line(ctx, a, b, c, d, fz_float(in), fz_u32(in));
        break;
    }
    case 12: {
        float a = fz_float(in), b = fz_float(in), c = fz_float(in);
        iui_draw_circle(ctx, a, b, c, fz_u32(in), fz_u32(in), fz_float(in));
        break;
    }
    case 13: {
        float a = fz_float(in), b = fz_float(in), c = fz_float(in),
              d = fz_float(in), e = fz_float(in);
        iui_draw_arc(ctx, a, b, c, d, e, fz_float(in), fz_u32(in));
        break;
    }
    case 14:
        iui_card_begin(ctx, fz_float(in), fz_float(in), fz_float(in),
                       fz_float(in), (iui_card_style_t) 0);
        break;
    default:
        iui_tooltip(ctx, label(in));
    }
}

/* One op of the script: open a scope, close one, or call a widget */
static void op(script_t *s, fz_in *in)
{
    iui_context *ctx = s->ctx;
    if (s->stop)
        return;
    uint8_t k = fz_u8(in) % 12;
    bool window = is_open(s, S_WINDOW);
    switch (k) {
    case 0:
        if (!window && s->depth < MAX_OPEN &&
            iui_begin_window(ctx, "w", fz_float(in), fz_float(in), fz_float(in),
                             fz_float(in), fz_u8(in) & 15))
            push(s, S_WINDOW);
        break;
    case 1:
        if (window && !is_open(s, S_SCROLL) && s->depth < MAX_OPEN) {
            int index = fz_u8(in) % MAX_OPEN;

            /* Begun when the library says so, whatever rect it returns: a
             * viewport of no height is begun and empty
             */
            iui_scroll_begin(ctx, &s->scroll[index], fz_float(in),
                             fz_float(in));
            if (ctx->active_scroll == &s->scroll[index]) {
                s->scroll_index[s->depth] = index;
                push(s, S_SCROLL);
            }
        }
        break;
    case 2:
        if (window && s->depth < MAX_OPEN) {
            iui_rect_t r = {fz_float(in), fz_float(in), fz_float(in),
                            fz_float(in)};
            if (iui_push_clip(ctx, r))
                push(s, S_CLIP);
        }
        break;
    case 3:
        if (window && s->depth < MAX_OPEN) {
            iui_sizing_t sizes[3] = {IUI_FIXED(fz_float(in)),
                                     IUI_GROW(fz_float(in)),
                                     IUI_PERCENT(fz_float(in))};
            iui_layout_opts_t box = {.kind = IUI_LAYOUT_BOX,
                                     .direction = fz_u8(in) & 1,
                                     .child_count = (int) (fz_u8(in) % 5) - 1,
                                     .sizes = sizes,
                                     .cross = fz_float(in),
                                     .gap = fz_float(in)};
            if (box.child_count > 3)
                box.sizes = NULL;
            if (iui_layout_begin(ctx, &box)) {
                push(s, S_BOX);
                iui_layout_next(ctx, NULL);
            }
        }
        break;
    case 4:
        if (window && s->depth < MAX_OPEN) {
            uint8_t id[2] = {fz_u8(in), fz_u8(in)};
            if (iui_push_id(ctx, id, sizeof(id)))
                push(s, S_ID);
        }
        break;
    case 5:
        if (!window && !is_open(s, S_MODAL) && s->depth < MAX_OPEN) {
            iui_overlay_open(ctx, &modal_opts);
            if (iui_overlay_begin(ctx, &modal_opts) == 1)
                push(s, S_MODAL);
        }
        break;
    case 6: /* close the innermost scope, or forget to: that is the misuse */
        if (s->depth > 0) {
            scope_t top = s->open[s->depth - 1];
            if (!s->misuse || !recoverable(top) || (fz_u8(in) & 3)) {
                close_top(s);
            } else {
                s->depth--;

                /* A window, modal or scroll region left open ends the script:
                 * what follows would nest it, which is not promised
                 */
                s->stop = top != S_CLIP;
            }
        }
        break;
    case 7: /* an extra pop: ignored below the window's own clip */
        if (s->misuse && window && !is_open(s, S_CLIP))
            iui_pop_clip(ctx);
        break;
    default:
        if (window)
            widget(s, in);
    }
}

static void send_event(iui_context *ctx, fz_in *in)
{
    iui_input_t e;
    memset(&e, 0, sizeof(e));
    switch (fz_u8(in) % 6) {
    case 0:
        e.type = IUI_INPUT_MOUSE_POS;
        e.x = fz_float(in);
        e.y = fz_float(in);
        break;
    case 1:
        e.type = IUI_INPUT_MOUSE_BUTTONS;
        e.pressed = fz_u8(in) & 7;
        e.released = fz_u8(in) & 7;
        break;
    case 2:
        e.type = IUI_INPUT_KEY;
        e.key = fz_int(in);
        break;
    case 3:
        e.type = IUI_INPUT_CHAR;
        e.codepoint = fz_int(in);
        break;
    case 4:
        e.type = IUI_INPUT_MODIFIERS;
        e.modifiers = fz_u8(in);
        break;
    default:
        e.type = IUI_INPUT_SCROLL;
        e.x = fz_float(in);
        e.y = fz_float(in);
    }
    iui_input(ctx, &e);
}

static bool unbalanced(iui_status_detail_t d)
{
    return d == IUI_DETAIL_UNBALANCED_SCROLL ||
           d == IUI_DETAIL_UNBALANCED_CLIP || d == IUI_DETAIL_UNBALANCED_LAYER;
}

/* After iui_end_frame(): nothing is left open */
static void check_closed(const iui_context *ctx)
{
    if (ctx->current_window || ctx->clip.depth != 0 ||
        ctx->input_layer.layer_depth != 0 || ctx->active_scroll ||
        ctx->box_depth != 0 || ctx->window_clip_depth != 0 ||
        ctx->modal.rendering != 0)
        fail("a frame left a window, clip, layer, scroll, box or modal open");
}

/* The entry point libFuzzer calls */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t length);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t length)
{
    fz_in in = {data, length};
    script_t *s = calloc(1, sizeof(*s));
    void *memory = malloc(iui_min_memory_size());
    if (!s || !memory)
        abort();
    s->misuse = fz_u8(&in) & 1;

    iui_config_t config = {
        .buffer = memory,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = {.draw_box = mock_draw_box,
                     .draw_text = mock_draw_text,
                     .set_clip_rect = mock_set_clip,
                     .text_width = mock_text_width,
                     .draw_line = mock_draw_line,
                     .draw_circle = mock_draw_circle,
                     .draw_arc = mock_draw_arc},
    };
    s->ctx = iui_init(&config);
    if (!s->ctx)
        abort();

    for (int frame = 0; frame < MAX_FRAMES && fz_left(&in) > 0; frame++) {
        int events = fz_u8(&in) % 4;
        for (int e = 0; e < events; e++)
            send_event(s->ctx, &in);

        iui_begin_frame(s->ctx, fz_float(&in));
        s->depth = 0;
        s->stop = false;
        for (int i = 0; i < MAX_OPS && fz_left(&in) > 0; i++)
            op(s, &in);

        /* Close what is still open; a misuse script may forget scopes and the
         * frame then recovers from them
         */
        while (s->depth > 0)
            close_top(s);
        iui_end_frame(s->ctx);

        check_closed(s->ctx);
        if (!s->misuse && unbalanced(iui_get_status_detail(s->ctx)))
            fail("a well-formed frame reported an unbalanced scope");

        /* What the misuse left behind must not reach the next frame: a clean
         * frame after it reports nothing
         */
        if (s->misuse) {
            iui_begin_frame(s->ctx, 0.016f);
            if (iui_begin_window(s->ctx, "probe", 0.f, 0.f, 200.f, 100.f, 0)) {
                iui_text(s->ctx, IUI_ALIGN_LEFT, "%s", "probe");
                iui_end_window(s->ctx);
            }
            iui_end_frame(s->ctx);
            check_closed(s->ctx);
            if (iui_get_status(s->ctx) != IUI_OK)
                fail("a clean frame after a misuse frame reported an error");
        }
    }

    free(memory);
    free(s);
    return 0;
}
