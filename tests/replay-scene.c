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

/* The widgets a script can aim at by name (`move @save`): the rectangle each
 * took in the last frame. The index is what a packed script carries.
 */
static const char *const target_names[REPLAY_TARGET_COUNT] = {
    "save",  "open", "agree", "wifi", "slider",
    "field", "list", "modal", "no",   "yes",
};
_Static_assert(sizeof(target_names) / sizeof(target_names[0]) ==
                   REPLAY_TARGET_COUNT,
               "a name for every target");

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

/* The layout of the last frame: where each target was drawn, and whether it was
 * drawn at all. Every pass of a frame records the same, so a port that draws in
 * bands need not save it with the state.
 */
static iui_rect_t target_rect[REPLAY_TARGET_COUNT];
static bool target_drawn[REPLAY_TARGET_COUNT];

/* The widget identities seen with the keyboard focus, in the order they first
 * had it. A widget's identity mixes in its position, so a log that held the raw
 * value would change with the layout; the order it held it in does not. Every
 * pass of a frame sees the same, so this is not saved with the state.
 */
enum { FOCUS_SEEN_MAX = 8 };
static uint32_t focus_seen[FOCUS_SEEN_MAX];

/* Moves the scene's windows and pushes the widgets below Open down a row: the
 * layout of a frame changes, what a script sees must not. Not part of the
 * scene's state.
 */
static float shift_x, shift_y;

void replay_scene_reset(void)
{
    memset(&S, 0, sizeof(S));
    memset(target_drawn, 0, sizeof(target_drawn));
    memset(focus_seen, 0, sizeof(focus_seen));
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

/* @v to the nearest whole pixel, halves away from zero */
static float round_pixel(float v)
{
    return (float) (int) (v < 0.f ? v - .5f : v + .5f);
}

/* Records where @target is, as the whole pixel of its corner: the integer
 * positions a port reports
 */
static void mark_at(replay_target target, iui_rect_t r)
{
    target_rect[target] =
        (iui_rect_t) {round_pixel(r.x), round_pixel(r.y), r.width, r.height};
    target_drawn[target] = true;
}

/* Records where the next widget goes, before it is drawn */
static void mark(const iui_context *ui, replay_target target)
{
    mark_at(target, iui_get_layout_rect(ui));
}

int replay_scene_target(const char *name)
{
    for (int i = 0; i < REPLAY_TARGET_COUNT; i++)
        if (!strcmp(name, target_names[i]))
            return i;
    return -1;
}

bool replay_scene_resolve(replay_event *ev)
{
    if (ev->type != REPLAY_MOVE_TO)
        return true;
    if (ev->target < 0 || ev->target >= REPLAY_TARGET_COUNT ||
        !target_drawn[ev->target])
        return false;

    const iui_rect_t *r = &target_rect[ev->target];
    ev->type = REPLAY_MOVE;
    ev->x += r->x;
    ev->y += r->y;
    return true;
}

void replay_scene_shift(float dx, float dy)
{
    shift_x = dx;
    shift_y = dy;
}

/* 0 for no focus, else the order in which @id first had it (1 to 8), or 99 when
 * more widgets than that have
 */
static unsigned focus_order(uint32_t id)
{
    if (!id)
        return 0;
    for (unsigned i = 0; i < FOCUS_SEEN_MAX; i++) {
        if (focus_seen[i] == id)
            return i + 1;
        if (!focus_seen[i]) {
            focus_seen[i] = id;
            return i + 1;
        }
    }
    return 99;
}

void replay_scene_frame(iui_context *ui)
{
    bool save = false, chk = false, wifi = false, open = false;
    iui_textfield_result field = {0};

    memset(target_drawn, 0, sizeof(target_drawn));
    if (iui_begin_window(ui, "Replay", 3.5f + shift_x, 2.25f + shift_y,
                         REPLAY_WIDTH - 7.f,
                         REPLAY_HEIGHT - 4.5f + (shift_y > 0.f ? 40.f : 0.f),
                         IUI_WINDOW_PINNED)) {
        mark(ui, REPLAY_TARGET_SAVE);
        save = iui_button(ui, &(iui_button_options) {.label = "Save"});
        iui_newline(ui);
        mark(ui, REPLAY_TARGET_OPEN);
        open = iui_button(ui, &(iui_button_options) {.label = "Open"});
        iui_newline(ui);
        if (shift_y > 0.f)
            iui_newline(ui); /* a row of its own between Open and the rest */
        mark(ui, REPLAY_TARGET_AGREE);
        chk = iui_checkbox(ui, "Agree", &S.checked).changed;
        mark(ui, REPLAY_TARGET_WIFI);
        wifi = iui_switch(ui, "Wi-Fi", &S.wifi, NULL, NULL).changed;
        mark(ui, REPLAY_TARGET_SLIDER);
        iui_slider(ui, &S.slider, 0.f, 100.f, 0.5f, NULL);
        mark(ui, REPLAY_TARGET_FIELD);
        field = iui_textfield(ui, S.text, sizeof(S.text), &S.edit,
                              &(iui_textfield_options) {.placeholder = "Name"});

        draw_art(ui, iui_get_layout_rect(ui));
        iui_newline(ui);

        mark(ui, REPLAY_TARGET_LIST);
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
            if (iui_begin_window(ui, "Confirm", 20.25f + shift_x,
                                 40.5f + shift_y, 280.f, 140.f,
                                 IUI_WINDOW_PINNED)) {
                mark_at(REPLAY_TARGET_MODAL, iui_get_window_rect(ui));
                iui_text(ui, IUI_ALIGN_LEFT, "Sure?");
                iui_newline(ui);
                mark(ui, REPLAY_TARGET_NO);
                cancel = iui_button(ui, &(iui_button_options) {.label = "No"});
                iui_newline(ui);
                mark(ui, REPLAY_TARGET_YES);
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
    S.seen.focus = focus_order(iui_get_focused_id(ui));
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
