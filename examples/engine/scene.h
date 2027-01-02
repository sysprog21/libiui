/*
 * The screen of the engine host and its scripted input
 *
 * One settings screen whose state the caller owns, drawn in three
 * presentations: a compact form, a desktop panel and a modal overlay. Each
 * presentation wraps the same body in the same ID scope, so what the library
 * remembers (focus, an edit in progress) carries over when the host swaps one
 * for another. examples/engine/host.c runs it; tests/host-compare.c draws it
 * again through the shared rasterizer to check what the host drew.
 *
 * Header only, core API only.
 */

#ifndef ENGINE_SCENE_H
#define ENGINE_SCENE_H

#include <string.h>

#include "iui.h"

#define SCENE_W 400.f
#define SCENE_H 300.f
#define SCENE_FRAMES 19u
/* Time per frame, in the host's clock ticks and in seconds */
#define SCENE_DT (1.f / 60.f)
/* The font both sides draw with: 5x7 dots of 2 logical pixels, 6 dots a cell */
#define SCENE_FONT_HEIGHT 14.f
#define SCENE_GLYPH_ADVANCE 12.f
/* The longest text the host's command stream carries, in bytes */
#define STREAM_TEXT_MAX 255

typedef enum { VIEW_COMPACT, VIEW_PANEL, VIEW_OVERLAY } scene_view;

typedef struct {
    /* What the user edits: owned by the host, independent of the view */
    bool wifi;
    char name[32];
    iui_edit_state edit;
    unsigned wifi_toggles, applies;
    /* Where the last frame drew two widgets, for the scripted clicks */
    iui_rect_t name_rect, wifi_rect, apply_rect;
    unsigned frame;
    bool overlay_open;
} scene_t;

/* The view of each frame: compact, panel, overlay, compact, panel, overlay,
 * swapped at frames 4, 7, 10, 13 and 15
 */
static inline scene_view scene_view_at(unsigned frame)
{
    static const unsigned swaps[] = {4, 7, 10, 13, 15};
    static const scene_view views[] = {VIEW_COMPACT, VIEW_PANEL, VIEW_OVERLAY,
                                       VIEW_COMPACT, VIEW_PANEL, VIEW_OVERLAY};
    unsigned i = 0;
    while (i < sizeof(swaps) / sizeof(swaps[0]) && frame >= swaps[i])
        i++;
    return views[i];
}

/* The body of the screen. The ID scope keeps the identity of its widgets the
 * same in every view, wherever the view places them.
 */
static inline void scene_body(iui_context *ctx, scene_t *s)
{
    static const char scope[] = "settings";
    bool scoped = iui_push_id(ctx, scope, sizeof(scope));
    s->wifi_rect = iui_get_layout_rect(ctx);
    if (iui_switch(ctx, "Wi-Fi", &s->wifi, NULL, NULL).changed)
        s->wifi_toggles++;
    s->name_rect = iui_get_layout_rect(ctx);
    iui_textfield(ctx, s->name, sizeof(s->name), &s->edit,
                  &(iui_textfield_options) {.placeholder = "Name"});
    s->apply_rect = iui_get_layout_rect(ctx);
    if (iui_button(ctx, &(iui_button_options) {.label = "Apply"}))
        s->applies++;
    if (scoped)
        iui_pop_id(ctx);
}

/* Draw the screen in the view of the current frame */
static inline void scene_draw(iui_context *ctx, scene_t *s)
{
    iui_overlay_opts_t modal = {.kind = IUI_OVERLAY_MODAL, .id = "settings"};
    scene_view view = scene_view_at(s->frame);
    if (view != VIEW_OVERLAY && s->overlay_open) {
        iui_overlay_close(ctx, &modal);
        s->overlay_open = false;
    }
    if (view == VIEW_COMPACT) {
        if (iui_begin_window(ctx, "form", 0, 0, 320, 240, IUI_WINDOW_PINNED)) {
            scene_body(ctx, s);
            iui_end_window(ctx);
        }
    } else if (view == VIEW_PANEL) {
        if (iui_begin_window(ctx, "panel", 60, 20, 300, 260,
                             IUI_WINDOW_PINNED)) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Settings");
            iui_newline(ctx);
            iui_divider(ctx);
            scene_body(ctx, s);
            iui_end_window(ctx);
        }
    } else {
        if (iui_begin_window(ctx, "home", 0, 0, SCENE_W, SCENE_H,
                             IUI_WINDOW_PINNED)) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Home");
            if (!s->overlay_open) {
                iui_overlay_open(ctx, &modal);
                s->overlay_open = true;
            }
            if (iui_overlay_begin(ctx, &modal)) {
                scene_body(ctx, s);
                iui_overlay_end(ctx, &modal);
            }
            iui_end_window(ctx);
        }
    }
}

static inline iui_input_t scene_click_step(float x, float y, int step)
{
    iui_input_t pos = {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y};
    iui_input_t press = {.type = IUI_INPUT_MOUSE_BUTTONS,
                         .pressed = IUI_MOUSE_LEFT};
    iui_input_t release = {.type = IUI_INPUT_MOUSE_BUTTONS,
                           .released = IUI_MOUSE_LEFT};
    return step == 0 ? pos : step == 1 ? press : release;
}

/* The input that arrives before frame @frame, into @out.
 *
 * Returns how many. The clicks aim at where the previous frame drew the widget:
 * the field's row, the switch's track at the right end of its row and the
 * button's left end. Typing ends before the first click outside the field,
 * which takes its focus.
 */
static inline unsigned scene_input(const scene_t *s, iui_input_t out[3])
{
    float x = 0.f, y = 0.f;
    int ch = 0;
    switch (s->frame) {
    case 1:
        x = s->name_rect.x + 40.f, y = s->name_rect.y + s->name_rect.height;
        break;
    case 2:
        ch = 'H';
        break;
    case 3:
        ch = 'i';
        break;
    case 5:
        ch = '!'; /* typed after the swap to the panel */
        break;
    case 8:
        ch = '?'; /* after the swap to the overlay */
        break;
    case 11:
        ch = '.'; /* and after the swap back to the compact form */
        break;
    case 12:
    case 14:
    case 16:
        x = s->wifi_rect.x + s->wifi_rect.width - 34.f;
        y = s->wifi_rect.y + s->wifi_rect.height / 2.f;
        break;
    case 17:
        x = s->apply_rect.x + 24.f, y = s->apply_rect.y + 12.f;
        break;
    default:
        break;
    }
    if (ch) {
        out[0] = (iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = ch};
        return 1;
    }
    if (x <= 0.f)
        return 0;
    for (int i = 0; i < 3; i++)
        out[i] = scene_click_step(x, y, i);
    return 3;
}

/* What the script must have done by its end; NULL if it did */
static inline const char *scene_verify(const scene_t *s)
{
    if (strcmp(s->name, "Hi!?.") != 0)
        return "the edit did not survive the swaps";
    if (s->wifi_toggles != 3 || !s->wifi)
        return "a switch action did not fire exactly once per click";
    if (s->applies != 1)
        return "the button action did not fire exactly once";
    return NULL;
}

#endif /* ENGINE_SCENE_H */
