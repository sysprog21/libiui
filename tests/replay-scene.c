/*
 * Replay scene
 *
 * One window with a widget of each kind the replay scripts drive: a button, a
 * checkbox, a switch, a slider, a text field, a scroll area and a modal. The
 * window sits at a fractional position, a translucent drawing is clipped by a
 * fractional rectangle, and the text field takes UTF-8. Every widget reports
 * into the action log.
 */

#include <stdarg.h>
#include <string.h>

#include "replay.h"

/* The library's formatter: no printf, so a firmware that draws the scene links
 * none and the log line is the same on every port
 */
#include "internal.h"

enum { ITEM_COUNT = 24, TEXT_SIZE = 40 };

static struct {
    iui_checkbox_state_t checked;
    bool wifi, modal_open;
    float slider;
    char text[TEXT_SIZE];
    iui_edit_state edit;
    iui_scroll_state scroll;
    unsigned saves, picks, oks, cancels;

    /* What the last frame reported, for replay_scene_log() */
    struct {
        int save, open, chk, wifi, ok, cancel;
        bool value_changed, submitted;
        unsigned focus;
    } seen;
} S;

void replay_scene_reset(void)
{
    memset(&S, 0, sizeof(S));
    S.slider = 25.f;
    strcpy(S.text, "Hi");
}

void *replay_scene_state(size_t *size)
{
    *size = sizeof(S);
    return &S;
}

/* Appends formatted text to the log line, as much as fits */
static void put(char *line, size_t size, const char *fmt, ...)
{
    size_t len = strlen(line);
    if (len + 1 >= size)
        return;
    va_list ap;
    va_start(ap, fmt);
    iui_vformat(line + len, size - len, fmt, ap);
    va_end(ap);
}

/* Appends @a value with three decimals */
static void put_float(char *line, size_t size, float value)
{
    size_t len = strlen(line);
    if (len + 1 < size)
        iui_format_float(line + len, size - len, "%.3f", value);
}

/* The text field's content with characters outside 0x20..0x7e as \xNN, so the
 * log stays ASCII whatever was typed
 */
static void put_text(char *line, size_t size)
{
    put(line, size, " text=\"");
    for (const unsigned char *p = (const unsigned char *) S.text; *p; p++) {
        if (*p >= 0x20 && *p < 0x7f && *p != '"' && *p != '\\')
            put(line, size, "%c", *p);
        else
            put(line, size, "\\x%02x", *p);
    }
    put(line, size, "\"");
}

/* Translucent shapes under a fractional clip: alpha over alpha, a hairline and
 * a partially covered edge
 */
static void draw_art(iui_context *ui, iui_rect_t r)
{
    iui_draw_elevated_box(ui,
                          (iui_rect_t) {r.x + 0.5f, r.y + 0.25f, 40.5f, 26.75f},
                          6.f, IUI_ELEVATION_2, 0xFF3F51B5u);
    if (iui_push_clip(ui,
                      (iui_rect_t) {r.x + 20.5f, r.y + 2.25f, 52.75f, 23.5f})) {
        iui_draw_circle(ui, r.x + 40.25f, r.y + 14.5f, 16.5f, 0x80FF5722u,
                        0xC0000000u, 1.5f);
        iui_draw_circle(ui, r.x + 58.75f, r.y + 13.25f, 14.f, 0x6000BCD4u, 0u,
                        0.f);
        iui_draw_line(ui, r.x + 18.5f, r.y + 24.25f, r.x + 78.f, r.y + 3.5f,
                      1.25f, 0xFF212121u);
        iui_pop_clip(ui);
    }
    iui_draw_line(ui, r.x + 82.f, r.y + 2.f, r.x + 82.f, r.y + 26.f, 1.f,
                  0x80000000u);
}

void replay_scene_frame(iui_context *ui)
{
    bool save = false, chk = false, wifi = false, open = false;
    iui_textfield_result field = {0};

    if (iui_begin_window(ui, "Replay", 3.5f, 2.25f, REPLAY_WIDTH - 7.f,
                         REPLAY_HEIGHT - 4.5f, IUI_WINDOW_PINNED)) {
        save = iui_button(ui, &(iui_button_options) {.label = "Save"});
        iui_newline(ui);
        open = iui_button(ui, &(iui_button_options) {.label = "Open"});
        iui_newline(ui);
        chk = iui_checkbox(ui, "Agree", &S.checked).changed;
        wifi = iui_switch(ui, "Wi-Fi", &S.wifi, NULL, NULL).changed;
        iui_slider(ui, &S.slider, 0.f, 100.f, 0.5f, NULL);
        field = iui_textfield(ui, S.text, sizeof(S.text), &S.edit,
                              &(iui_textfield_options) {.placeholder = "Name"});

        draw_art(ui, iui_get_layout_rect(ui));
        iui_newline(ui);

        iui_scroll_begin(ui, &S.scroll, iui_get_layout_rect(ui).width, 72.f,
                         NULL);
        for (int i = 0; i < ITEM_COUNT; i++) {
            if (iui_list_item(
                    ui, &(iui_list_item_options) {
                            .headline = (const char *[]) {
                                "Alpha", "Beta", "Gamma", "Delta"}[i % 4]}))
                S.picks++;
        }
        iui_scroll_end(ui, &S.scroll);
        iui_end_window(ui);
    }

    /* The modal is drawn after the background, which it then blocks */
    int ok = 0, cancel = 0;
    if (open)
        S.modal_open = true;
    if (S.modal_open) {
        iui_overlay_opts_t modal = {.kind = IUI_OVERLAY_MODAL, .id = "confirm"};
        if (open)
            iui_overlay_open(ui, &modal);
        if (iui_overlay_begin(ui, &modal)) {
            if (iui_begin_window(ui, "Confirm", 20.25f, 40.5f, 280.f, 140.f,
                                 IUI_WINDOW_PINNED)) {
                iui_text(ui, IUI_ALIGN_LEFT, "Sure?");
                iui_newline(ui);
                cancel = iui_button(ui, &(iui_button_options) {.label = "No"});
                iui_newline(ui);
                ok = iui_button(ui, &(iui_button_options) {.label = "Yes"});
                iui_end_window(ui);
            }
            iui_overlay_end(ui, &modal);
            if (ok || cancel || iui_overlay_dismissed(ui)) {
                iui_overlay_close(ui, &modal);
                S.modal_open = false;
            }
        }
    }

    S.saves += save;
    S.oks += ok;
    S.cancels += cancel;
    S.seen.save = save;
    S.seen.open = open;
    S.seen.chk = chk;
    S.seen.wifi = wifi;
    S.seen.ok = ok;
    S.seen.cancel = cancel;
    S.seen.value_changed = field.value_changed;
    S.seen.submitted = field.submitted;
    S.seen.focus = (unsigned) iui_get_focused_id(ui);
}

void replay_scene_log(unsigned frame, char *line, size_t line_size)
{
    iui_format(line, line_size, "F%03u", frame);
    put(line, line_size, " save=%d open=%d chk=%d/%d wifi=%d/%d", S.seen.save,
        S.seen.open, S.seen.chk, S.checked, S.seen.wifi, S.wifi);
    put(line, line_size, " slider=");
    put_float(line, line_size, S.slider);
    put(line, line_size, " changed=%d submitted=%d", S.seen.value_changed,
        S.seen.submitted);
    put_text(line, line_size);
    put(line, line_size, " scroll=");
    put_float(line, line_size, S.scroll.scroll_y);
    put(line, line_size, " picks=%u modal=%d ok=%d no=%d focus=%u", S.picks,
        S.modal_open, S.seen.ok, S.seen.cancel, S.seen.focus);
    put(line, line_size, " saves=%u oks=%u nos=%u", S.saves, S.oks, S.cancels);
}
