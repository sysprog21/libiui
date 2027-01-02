/* Text editing core shared by the text field and the search widgets */

#include "internal.h"

static bool edit_has_selection(const iui_edit_state *state)
{
    return state->selection_start != state->selection_end;
}

/* Collapse the selection onto the cursor */
static void edit_collapse(iui_edit_state *state)
{
    state->selection_start = state->selection_end = state->cursor;
}

void iui_edit_normalize(iui_edit_state *state)
{
    if (state->selection_start > state->selection_end) {
        size_t tmp = state->selection_start;
        state->selection_start = state->selection_end;
        state->selection_end = tmp;
    }
}

void iui_edit_clamp(const char *buffer, size_t len, iui_edit_state *state)
{
    state->cursor = iui_utf8_clamp_pos(buffer, state->cursor, len);
    state->selection_start =
        iui_utf8_clamp_pos(buffer, state->selection_start, len);
    state->selection_end =
        iui_utf8_clamp_pos(buffer, state->selection_end, len);
    state->last_click_pos =
        iui_utf8_clamp_pos(buffer, state->last_click_pos, len);
}

/* Remove the bytes in [start, end) */
static void edit_erase(char *buffer, size_t len, size_t start, size_t end)
{
    memmove(buffer + start, buffer + end, len - end + 1);
}

/* Delete the selected text; returns false if nothing is selected */
static bool edit_delete_selection(char *buffer,
                                  size_t len,
                                  iui_edit_state *state)
{
    iui_edit_normalize(state);
    if (!edit_has_selection(state))
        return false;
    edit_erase(buffer, len, state->selection_start, state->selection_end);
    state->cursor = state->selection_start;
    edit_collapse(state);
    return true;
}

/* Replace a span whose endpoints are UTF-8 boundaries. @same is set when the
 * span already held the inserted character, so the text is the same as before;
 * it is written only when the insert succeeds.
 */
static size_t edit_insert(char *buffer,
                          size_t size,
                          size_t len,
                          size_t start,
                          size_t end,
                          uint32_t codepoint,
                          bool *same)
{
    char encoded[4];
    size_t count = iui_utf8_encode(codepoint, encoded);
    if (count >= size - (len - (end - start)))
        return 0;

    *same = count == end - start && !memcmp(buffer + start, encoded, count);
    memmove(buffer + start + count, buffer + end, len - end + 1);
    memcpy(buffer + start, encoded, count);
    return count;
}

static bool edit_is_space(uint32_t cp)
{
    return cp == ' ' || cp == '\t';
}

/* Cursor one code point left, or with @word to the start of the previous word
 * (skipping the blanks before it).
 */
static size_t edit_left(const char *buffer, size_t len, size_t pos, bool word)
{
    if (!word)
        return iui_utf8_prev(buffer, pos);
    while (pos > 0) {
        size_t prev = iui_utf8_prev(buffer, pos);
        if (!edit_is_space(iui_utf8_decode(buffer, prev, len)))
            break;
        pos = prev;
    }
    return iui_utf8_word_start(buffer, len, pos);
}

/* Cursor one code point right, or with @word past the current word and the
 * blanks after it.
 */
static size_t edit_right(const char *buffer, size_t len, size_t pos, bool word)
{
    if (!word)
        return iui_utf8_next(buffer, pos, len);
    pos = iui_utf8_word_end(buffer, len, pos);
    while (pos < len && edit_is_space(iui_utf8_decode(buffer, pos, len)))
        pos = iui_utf8_next(buffer, pos, len);
    return pos;
}

/* The fixed end of the selection that Shift extends: the edge the cursor is not
 * on, or the cursor itself when nothing is selected
 */
static size_t edit_anchor(iui_edit_state *state)
{
    if (!edit_has_selection(state))
        return state->cursor;
    iui_edit_normalize(state);
    return state->cursor == state->selection_start ? state->selection_end
                                                   : state->selection_start;
}

/* Arrow, Home and End keys. Without Shift they collapse the selection (an arrow
 * first jumps to the selection edge in its direction); with Shift the cursor
 * moves and the selection spans from the anchor to it, whichever side of the
 * anchor it lands on.
 */
static void edit_move(const char *buffer,
                      size_t len,
                      iui_edit_state *state,
                      int key,
                      bool shift,
                      bool word)
{
    bool selected = edit_has_selection(state);
    if (shift) {
        size_t anchor = edit_anchor(state), pos = state->cursor;
        switch (key) {
        case IUI_KEY_LEFT:
            pos = edit_left(buffer, len, pos, word);
            break;
        case IUI_KEY_RIGHT:
            pos = edit_right(buffer, len, pos, word);
            break;
        case IUI_KEY_HOME:
            pos = 0;
            break;
        case IUI_KEY_END:
            pos = len;
            break;
        default:
            return;
        }
        state->cursor = pos;
        state->selection_start = pos < anchor ? pos : anchor;
        state->selection_end = pos < anchor ? anchor : pos;
        return;
    }

    switch (key) {
    case IUI_KEY_LEFT:
        if (selected) {
            iui_edit_normalize(state);
            state->cursor = state->selection_start;
        } else if (state->cursor > 0) {
            state->cursor = edit_left(buffer, len, state->cursor, word);
        }
        break;
    case IUI_KEY_RIGHT:
        if (selected) {
            iui_edit_normalize(state);
            state->cursor = state->selection_end;
        } else if (state->cursor < len) {
            state->cursor = edit_right(buffer, len, state->cursor, word);
        }
        break;
    case IUI_KEY_HOME:
        state->cursor = 0;
        break;
    case IUI_KEY_END:
        state->cursor = len;
        break;
    default:
        return;
    }
    edit_collapse(state);
}

bool iui_edit_process(iui_context *ctx,
                      char *buffer,
                      size_t size,
                      size_t *text_len,
                      iui_edit_state *state)
{
    bool modified = false;
    size_t len = *text_len;

    /* Typed text replaces the selection */
    if (ctx->char_input >= 32 && ctx->char_input != 127) {
        iui_edit_normalize(state);
        size_t start = state->selection_start, end = state->selection_end;
        if (start == end)
            start = end = state->cursor;
        bool same = false;
        size_t inserted =
            edit_insert(buffer, size, len, start, end, ctx->char_input, &same);
        if (inserted > 0) {
            len = len - (end - start) + inserted;
            state->cursor = start + inserted;
            edit_collapse(state);
            /* Typing the selected character over itself edits nothing */
            modified = !same;
        }
    }

    switch (ctx->key_pressed) {
    case IUI_KEY_LEFT:
    case IUI_KEY_RIGHT:
    case IUI_KEY_HOME:
    case IUI_KEY_END:
        edit_move(buffer, len, state, ctx->key_pressed,
                  (ctx->modifiers & IUI_MOD_SHIFT) != 0,
                  (ctx->modifiers & IUI_MOD_CTRL) != 0);
        break;
    case IUI_KEY_BACKSPACE:
        if (edit_delete_selection(buffer, len, state)) {
            modified = true;
        } else if (state->cursor > 0) {
            size_t prev = iui_utf8_prev(buffer, state->cursor);
            edit_erase(buffer, len, prev, state->cursor);
            state->cursor = prev;
            modified = true;
        }
        edit_collapse(state);
        break;
    case IUI_KEY_DELETE:
        if (edit_delete_selection(buffer, len, state)) {
            modified = true;
        } else if (state->cursor < len) {
            edit_erase(buffer, len, state->cursor,
                       iui_utf8_next(buffer, state->cursor, len));
            modified = true;
        }
        edit_collapse(state);
        break;
    default:
        break;
    }
    if (modified) {
        *text_len = strlen(buffer);

        /* Removing bytes can join a lead byte and the bytes after it into one
         * code point: the caret must not stay inside it
         */
        state->cursor = iui_utf8_clamp_pos(buffer, state->cursor, *text_len);
        edit_collapse(state);
    }
    return modified;
}

bool iui_edit_process_cursor(iui_context *ctx,
                             char *buffer,
                             size_t size,
                             size_t *cursor)
{
    size_t len = iui_edit_buffer_len(buffer, size);
    if (len == SIZE_MAX)
        return false;
    size_t pos = iui_utf8_clamp_pos(buffer, *cursor, len);
    iui_edit_state state = {
        .cursor = pos,
        .selection_start = pos,
        .selection_end = pos,
    };
    bool modified = iui_edit_process(ctx, buffer, size, &len, &state);
    *cursor = state.cursor;
    return modified;
}

void iui_edit_widths_to(iui_context *ctx,
                        const char *buffer,
                        size_t len,
                        bool masked,
                        const size_t *pos,
                        float *width,
                        int n)
{
    float star = masked ? iui_get_codepoint_width(ctx, '*') : 0.f;
    float w = 0.f;
    unsigned pending = (1u << n) - 1;
    for (size_t i = 0; pending; i = iui_utf8_next(buffer, i, len)) {
        for (int k = 0; k < n; k++) {
            if ((pending & (1u << k)) && (pos[k] <= i || i >= len)) {
                width[k] = w;
                pending &= ~(1u << k);
            }
        }
        if (pending)
            w += masked ? star
                        : iui_get_codepoint_width(
                              ctx, iui_utf8_decode(buffer, i, len));
    }
}
