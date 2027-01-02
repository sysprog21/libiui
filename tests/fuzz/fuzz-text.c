/*
 * Fuzz harness for text editing: iui_textfield() and iui_search_bar()
 *
 * Policy for malformed UTF-8
 *
 *   The library neither rejects nor rewrites malformed bytes that are already
 *   in a caller's buffer. It splits the text into units as iui_utf8_next()
 *   does: a lead byte takes the continuation bytes that follow it, at most as
 *   many as it claims, and any other byte (a stray continuation byte, a byte
 *   that can lead nothing, a lead cut short by the next non-continuation byte)
 *   is a unit of one. A unit that is not a valid code point is measured and
 *   drawn as U+FFFD. The caret and the selection edges always sit between
 *   units, whatever the caller stored in iui_edit_state: the field snaps them
 *   back to one at the start of every call. Backspace and Delete remove whole
 *   units, and a word is a run of valid word characters, so a unit that is
 *   malformed never joins one.
 *
 *   Typed text is always valid: a CHAR event with a surrogate or a value past
 *   U+10FFFF inserts U+FFFD, and a control character inserts nothing. So an
 *   edit never makes a buffer less valid than it was, and a buffer that was
 *   valid UTF-8 stays valid. A buffer with no terminator inside its size is the
 *   one input that is rejected: the widget does nothing and draws nothing.
 *
 * Oracle. After every call, and for every input: the buffer is terminated
 * inside its size and nothing is written past it (it is a heap block of exactly
 * that size, so AddressSanitizer sees the write); the cursor and the selection
 * satisfy cursor <= len and selection_start <= selection_end <= len, on unit
 * boundaries; a buffer that was valid UTF-8 is still valid; the text changes
 * only when value_changed says so, and never in a read-only or disabled field
 * or when nothing has the focus.
 */

#include <stdio.h>
#include <stdlib.h>

#include "fuzz-input.h"
#include "fuzz-mock.h"
#include "internal.h"
#include "iui.h"

#define MAX_FRAMES 16
#define MAX_SIZE 64

static void fail(const char *what)
{
    fprintf(stderr, "fuzz-text: %s\n", what);
    abort();
}

/* Whether @a pos is between two units of @a buffer, the way the library splits
 * it (pos == len is the end)
 */
static bool on_boundary(const char *buffer, size_t len, size_t pos)
{
    size_t i = 0;
    while (i < pos && i < len)
        i = iui_utf8_next(buffer, i, len);
    return i == pos;
}

/* Strictly valid UTF-8: no overlong forms, surrogates or values past U+10FFFF
 */
static bool valid_utf8(const char *buffer, size_t len)
{
    for (size_t i = 0; i < len;) {
        size_t n = iui_utf8_codepoint_len((unsigned char) buffer[i]);
        if (iui_utf8_decode(buffer, i, len) == 0xFFFD &&
            !(n == 3 && i + 3 <= len &&
              memcmp(buffer + i, "\xEF\xBF\xBD", 3) == 0))
            return false;
        i += n;
    }
    return true;
}

static void check_state(const char *buffer,
                        size_t size,
                        const iui_edit_state *state,
                        size_t cursor)
{
    const char *nul = memchr(buffer, '\0', size);
    if (!nul)
        fail("the buffer lost its terminator");
    size_t len = (size_t) (nul - buffer);
    if (cursor > len || !on_boundary(buffer, len, cursor))
        fail("the cursor is past the text or inside a unit");
    if (state) {
        if (state->selection_start > state->selection_end ||
            state->selection_end > len)
            fail("the selection is not ordered inside the text");
        if (!on_boundary(buffer, len, state->selection_start) ||
            !on_boundary(buffer, len, state->selection_end))
            fail("the selection edge is inside a unit");
        if (!isfinite(state->scroll_offset) || state->scroll_offset < 0.f)
            fail("the scroll offset is not a finite distance");
    }
}

static void send_event(iui_context *ctx, fz_in *in)
{
    static const int keys[] = {
        IUI_KEY_NONE,   IUI_KEY_BACKSPACE, IUI_KEY_TAB,  IUI_KEY_ENTER,
        IUI_KEY_ESCAPE, IUI_KEY_DELETE,    IUI_KEY_LEFT, IUI_KEY_RIGHT,
        IUI_KEY_UP,     IUI_KEY_DOWN,      IUI_KEY_HOME, IUI_KEY_END,
    };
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
        e.key = fz_u8(in) & 0x80
                    ? fz_int(in)
                    : keys[fz_u8(in) % (sizeof(keys) / sizeof(*keys))];
        break;
    case 3:
        e.type = IUI_INPUT_CHAR;
        e.codepoint = fz_u8(in) & 0x80 ? fz_int(in) : 32 + fz_u8(in) % 95;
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

static void click(iui_context *ctx, float x, float y)
{
    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y});
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                   .pressed = IUI_MOUSE_LEFT});
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                   .released = IUI_MOUSE_LEFT});
}

/* The entry point libFuzzer calls */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t length);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t length)
{
    fz_in in = {data, length};
    uint8_t cfg = fz_u8(&in);
    bool search = cfg & 1, terminated = !(cfg & 2);
    size_t size = 1 + fz_u8(&in) % MAX_SIZE;

    /* The buffer holds the input bytes up to its size, exactly allocated */
    char *buffer = malloc(size), *before = malloc(size);
    void *memory = malloc(iui_min_memory_size());
    if (!buffer || !before || !memory)
        abort();
    size_t fill = fz_left(&in) < size ? fz_left(&in) : size;
    for (size_t i = 0; i < fill; i++)
        buffer[i] = (char) fz_u8(&in);
    for (size_t i = fill; i < size; i++)
        buffer[i] = 0;
    if (terminated)
        buffer[size - 1] = '\0';
    else
        for (size_t i = 0; i < size; i++)
            if (!buffer[i])
                buffer[i] = 'x';
    const char *nul0 = memchr(buffer, '\0', size);
    bool was_valid = nul0 && valid_utf8(buffer, (size_t) (nul0 - buffer));

    iui_config_t config = {
        .buffer = memory,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = {.draw_box = mock_draw_box,
                     .draw_text = mock_draw_text,
                     .set_clip_rect = mock_set_clip,
                     .text_width = mock_text_width},
    };
    iui_context *ctx = iui_init(&config);
    if (!ctx)
        abort();

    /* The caller-owned state starts anywhere: the API lets the caller move the
     * caret by writing it
     */
    iui_edit_state state;
    memset(&state, 0, sizeof(state));
    size_t cursor = 0;
    if (fz_u8(&in) & 1) {
        state.cursor =
            (size_t) fz_u8(&in) * (fz_u8(&in) & 1 ? SIZE_MAX / 255 : 1);
        state.selection_start = (size_t) fz_u8(&in);
        state.selection_end =
            (size_t) fz_u8(&in) * (fz_u8(&in) & 1 ? SIZE_MAX / 255 : 1);
        state.last_click_pos = (size_t) fz_u8(&in);
        state.scroll_offset = fz_float(&in);
        state.last_click_time = fz_float(&in);
        state.last_click_count = fz_int(&in);
        state.is_dragging = fz_u8(&in) & 1;
        cursor = state.cursor;
    }

    for (int frame = 0; frame < MAX_FRAMES && fz_left(&in) > 0; frame++) {
        uint8_t mode = fz_u8(&in);
        bool read_only = mode & 1, disabled = mode & 2, password = mode & 4;
        memcpy(before, buffer, size);

        float dt = mode & 8 ? fz_float(&in) : 0.016f;
        iui_begin_frame(ctx, dt);
        if (iui_begin_window(ctx, "w", 0.f, 0.f, 320.f, 240.f, 0)) {
            /* Most frames click the field first, so it has the focus */
            iui_rect_t at = iui_get_layout_rect(ctx);
            if (mode & 16)
                click(ctx, at.x + (float) (fz_u8(&in) % 200),
                      at.y + (float) (fz_u8(&in) % 60));
            int events = fz_u8(&in) % 4;
            for (int e = 0; e < events; e++)
                send_event(ctx, &in);

            bool changed = false, has_focus;
            if (search) {
                size_t pos = cursor;
                iui_search_bar_result res =
                    iui_search_bar(ctx, buffer, size, &pos, NULL);
                changed = res.value_changed || res.cleared;
                cursor = pos;
                has_focus = iui_edit_has_focus(ctx, buffer);
            } else {
                iui_textfield_options opts = {
                    .style = mode & 32 ? IUI_TEXTFIELD_OUTLINED
                                       : IUI_TEXTFIELD_FILLED,
                    .password_mode = password,
                    .read_only = read_only,
                    .disabled = disabled,
                };

                /* Escape ends the editing in the frame that edited, so a field
                 * that was editing is not focused at the end of it
                 */
                bool escape = ctx->key_pressed == IUI_KEY_ESCAPE;
                iui_textfield_result res =
                    iui_textfield(ctx, buffer, size, &state, &opts);
                changed = res.value_changed;
                cursor = state.cursor;
                has_focus = escape || iui_edit_has_focus(ctx, buffer);
            }
            iui_end_window(ctx);

            bool differs = memcmp(before, buffer, size) != 0;

            /* A typed character and a Backspace in one frame leave the text as
             * it was yet report a change, so only this direction holds
             */
            if (differs && !changed)
                fail("the text changed without value_changed");
            if (differs &&
                ((!search && (read_only || disabled || !has_focus)) ||
                 !terminated))
                fail("a field that cannot edit changed the text");

            /* A search bar snaps the caret it is given only while it edits;
             * before that the caller's value is only clamped for drawing
             */
            if (terminated && (!search || has_focus))
                check_state(buffer, size, search ? NULL : &state, cursor);
        }
        iui_end_frame(ctx);

        if (!terminated && memcmp(before, buffer, size) != 0)
            fail("an unterminated buffer was written");
        if (was_valid) {
            const char *nul = memchr(buffer, '\0', size);
            if (nul && !valid_utf8(buffer, (size_t) (nul - buffer)))
                fail("editing made a valid buffer malformed");
        }
    }

    free(memory);
    free(before);
    free(buffer);
    return 0;
}
