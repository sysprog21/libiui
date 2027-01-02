/*
 * Vector text bounds at another font scale
 *
 * Built by make check-unit with IUI_FONT_UNITS_PER_EM overridden, against the
 * library sources: the recorded extent of a vector text must still contain
 * every glyph point, and each widget that lays out a line of text must do so by
 * the rows of the glyphs (iui_text_line_height()), not by the font height.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vtext-bound.h"

static float dummy_text_width(const char *text, void *user)
{
    (void) text, (void) user;
    return 1.f;
}

/* The rows of a line of text, which the layout of the text field, the list and
 * the centering helper take from iui_text_line_height(): the raster text's font
 * height, and the height of the vector glyphs, which is not the font height at
 * this scale.
 */
static bool line_height_holds(void)
{
    static iui_context ctx;
    ctx.font_height = 16.f;

    /* No renderer text callbacks: the vector font */
    if (iui_text_line_height(&ctx) != iui_text_height_vec(16.f))
        return false;
    if (IUI_FONT_UNITS_PER_EM != 64.f &&
        iui_text_line_height(&ctx) == ctx.font_height)
        return false;

    /* Raster callbacks: the text box is a font height tall */
    ctx.renderer.text_width = dummy_text_width;
    if (iui_text_line_height(&ctx) != 16.f)
        return false;

    /* The vector font again, selected over the raster callbacks */
    static const iui_vector_t vec;
    ctx.vector = &vec;
    ctx.renderer_caps = IUI_RENDERER_CAP_VECTOR_TEXT;
    return iui_text_line_height(&ctx) == iui_text_height_vec(16.f);
}

/* What the renderer was asked to draw: the vector texts, where their boxes
 * start, and the boxes
 */
#define MAX_TEXTS 32
#define MAX_BOXES 64

static struct {
    float y;
    char text[16];
} g_text[MAX_TEXTS];
static int g_texts;

static struct {
    iui_rect_t rect;
    uint32_t color;
} g_box[MAX_BOXES];
static int g_boxes;

static void record_text(float x,
                        float y,
                        const char *text,
                        float font_height,
                        int ascent,
                        uint32_t color,
                        void *user)
{
    (void) x, (void) font_height, (void) ascent, (void) color, (void) user;
    if (g_texts < MAX_TEXTS) {
        g_text[g_texts].y = y;
        snprintf(g_text[g_texts].text, sizeof(g_text[0].text), "%s", text);
        g_texts++;
    }
}

static void record_box(iui_rect_t rect,
                       float corner,
                       uint32_t color,
                       void *user)
{
    (void) corner, (void) user;
    if (g_boxes < MAX_BOXES) {
        g_box[g_boxes].rect = rect;
        g_box[g_boxes].color = color;
        g_boxes++;
    }
}

static void noop_clip(uint16_t a,
                      uint16_t b,
                      uint16_t c,
                      uint16_t d,
                      void *user)
{
    (void) a, (void) b, (void) c, (void) d, (void) user;
}

static void noop_move(float x, float y, void *user)
{
    (void) x, (void) y, (void) user;
}

static void
noop_curve(float a, float b, float c, float d, float e, float f, void *user)
{
    (void) a, (void) b, (void) c, (void) d, (void) e, (void) f, (void) user;
}

static void noop_stroke(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
}

static bool near(float a, float b)
{
    return fabsf(a - b) < 0.01f;
}

/* Where the text @text was drawn, or a value no layout gives */
static float text_y(const char *text)
{
    for (int i = 0; i < g_texts; i++) {
        if (!strcmp(g_text[i].text, text))
            return g_text[i].y;
    }
    return -1e9f;
}

/* The first box drawn in @color, or NULL */
static const iui_rect_t *box_of(uint32_t color)
{
    for (int i = 0; i < g_boxes; i++) {
        if (g_box[i].color == color)
            return &g_box[i].rect;
    }
    return NULL;
}

/* The last box drawn in @color, or NULL */
static const iui_rect_t *last_box_of(uint32_t color)
{
    for (int i = g_boxes; i-- > 0;) {
        if (g_box[i].color == color)
            return &g_box[i].rect;
    }
    return NULL;
}

static float mid(iui_rect_t r)
{
    return r.y + r.height * 0.5f;
}

/* One check of a case, naming the case when it fails */
static bool expect(bool cond, const char *what, float got, float want)
{
    if (!cond)
        fprintf(stderr, "vtext-scale: %s: %g, want %g\n", what, (double) got,
                (double) want);
    return cond;
}

/* The text @text is drawn with the rows of its glyphs centered on @center */
static bool centered(const char *what, const char *text, float center, float lh)
{
    float y = text_y(text);
    return expect(near(y + lh * 0.5f, center), what, y + lh * 0.5f, center);
}

/* The pointer at (@x, @y), with the left button pressed when @press */
static void pointer_at(iui_context *ctx, float x, float y, bool press)
{
    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y});
    if (press)
        iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                       .pressed = IUI_MOUSE_LEFT});
}

typedef bool (*scene_fn)(iui_context *ctx, float lh);

/* Run @fn in a frame of a context that draws vector text at font height 16,
 * where a line of text is not 16 tall
 */
static bool run_scene(scene_fn fn)
{
    static iui_vector_t vec = {.path_move = noop_move,
                               .path_line = noop_move,
                               .path_curve = noop_curve,
                               .path_stroke = noop_stroke};
    static iui_renderer_ext_t ext = {.size = sizeof(ext),
                                     .version = IUI_RENDERER_EXT_VERSION,
                                     .draw_text_vec = record_text};
    size_t size = iui_min_memory_size();
    void *buffer = malloc(size);
    if (!buffer)
        return false;
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = size,
        .font_height = 16.f,
        .renderer = {.draw_box = record_box, .set_clip_rect = noop_clip},
        .vector = &vec};
    iui_context *ctx = iui_init(&config);
    bool ok = ctx && iui_set_renderer_ext(ctx, &ext);
    if (ok) {
        g_texts = g_boxes = 0;
        iui_begin_frame(ctx, 0.016f);
        ok = fn(ctx, iui_text_line_height(ctx));
        iui_end_frame(ctx);
    }
    free(buffer);
    return ok;
}

/* Begin the window the widget scenes draw in */
static void scene_window(iui_context *ctx)
{
    iui_begin_window(ctx, "w", 0, 0, 400, 400, 0);
    g_texts = g_boxes = 0;
}

/* The boxes of the text field and of the list items are a fixed height, and a
 * glyph is not font_height tall at this scale: text laid out by a widget starts
 * where the rows of the glyphs center in the widget.
 */
static bool textfield_scene(iui_context *ctx, float lh)
{
    static char buf[16];
    static iui_edit_state edit;
    scene_window(ctx);

    /* An empty field shows its placeholder at the text row */
    float field_y = ctx->layout.y;
    iui_textfield(ctx, buf, sizeof(buf), &edit,
                  &(iui_textfield_options) {.placeholder = "Hint"});
    bool ok = expect(
        near(text_y("Hint"), field_y + (IUI_TEXTFIELD_HEIGHT - lh) * 0.5f),
        "text field", text_y("Hint"), field_y);
    iui_end_window(ctx);
    return ok;
}

/* A two-line item: two lines and the gap between them are centered, a line and
 * a gap apart
 */
static bool list_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    float item_y = ctx->layout.y;
    iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_TWO_LINE,
                                                 .headline = "H",
                                                 .supporting = "S"});
    bool ok = expect(near(text_y("S") - text_y("H"), lh + 4.f), "list gap",
                     text_y("S") - text_y("H"), lh + 4.f) &&
              expect(near(text_y("H") + (lh * 2.f + 4.f) * 0.5f,
                          item_y + IUI_LIST_TWO_LINE_HEIGHT * 0.5f),
                     "list center", text_y("H"), item_y);
    iui_end_window(ctx);
    return ok;
}

static bool appbar_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    float y0 = ctx->layout.y;
    bool ok = true;

    /* A small and a center-aligned bar center the title; a medium one sits it
     * on the bottom margin, and collapses it to the row of the small bar
     */
    iui_top_app_bar(ctx, "Small", IUI_APPBAR_SMALL, 0.f);
    ok = centered("small app bar", "Small", y0 + (ctx->layout.y - y0) * 0.5f,
                  lh) &&
         ok;

    y0 = ctx->layout.y;
    iui_top_app_bar(ctx, "Center", IUI_APPBAR_CENTER, 0.f);
    ok = centered("center app bar", "Center", y0 + (ctx->layout.y - y0) * 0.5f,
                  lh) &&
         ok;

    y0 = ctx->layout.y;
    iui_top_app_bar(ctx, "Medium", IUI_APPBAR_MEDIUM, 0.f);
    float bottom = y0 + (ctx->layout.y - y0) - IUI_APPBAR_TITLE_MARGIN_BOTTOM;
    ok = expect(near(text_y("Medium") + lh, bottom), "medium app bar",
                text_y("Medium") + lh, bottom) &&
         ok;

    y0 = ctx->layout.y;
    iui_top_app_bar(ctx, "Fold", IUI_APPBAR_MEDIUM, 1e6f);
    ok = centered("collapsed app bar", "Fold",
                  y0 + IUI_APPBAR_COLLAPSED_HEIGHT * 0.5f, lh) &&
         ok;
    iui_end_window(ctx);
    return ok;
}

static bool dialog_scene(iui_context *ctx, float lh)
{
    static iui_dialog_state dialog;
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_DIALOG,
                            .state = &dialog,
                            .title = "Title",
                            .message = "Msg",
                            .buttons = "OK",
                            .screen_w = 400.f,
                            .screen_h = 400.f};
    iui_overlay_open(ctx, &o);
    g_texts = g_boxes = 0;
    iui_overlay_begin(ctx, &o);

    /* The title takes one and a half lines and the message one; the dialog is
     * as tall as its rows and centered on the screen
     */
    float advance = text_y("Msg") - text_y("Title");
    float h = IUI_DIALOG_PADDING * 2.f + lh * 2.5f +
              IUI_DIALOG_CONTENT_SPACING * 2.f + IUI_DIALOG_BUTTON_HEIGHT;
    float top = (400.f - h) * 0.5f;
    return expect(near(advance, lh * 1.5f + IUI_DIALOG_CONTENT_SPACING),
                  "dialog title", advance,
                  lh * 1.5f + IUI_DIALOG_CONTENT_SPACING) &&
           expect(near(text_y("Title"), top + IUI_DIALOG_PADDING),
                  "dialog height", text_y("Title"), top + IUI_DIALOG_PADDING);
}

static bool fullscreen_scene(iui_context *ctx, float lh)
{
    static iui_fullscreen_dialog_state dialog;
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                            .state = &dialog,
                            .title = "Title",
                            .screen_w = 400.f,
                            .screen_h = 400.f};
    iui_overlay_open(ctx, &o);
    g_texts = g_boxes = 0;
    iui_overlay_begin(ctx, &o);
    return centered("full-screen dialog title", "Title",
                    IUI_FULLSCREEN_DIALOG_HEADER_HEIGHT * 0.5f, lh);
}

static bool snackbar_scene(iui_context *ctx, float lh)
{
    static iui_snackbar_state snackbar;
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SNACKBAR,
                            .state = &snackbar,
                            .message = "Msg",
                            .buttons = "Undo",
                            .duration = 5.f,
                            .screen_w = 400.f,
                            .screen_h = 400.f};
    iui_overlay_open(ctx, &o);
    g_texts = g_boxes = 0;
    iui_overlay_begin(ctx, &o);

    /* Its message and its action are centered in the 48 tall bar */
    float center = 400.f - ctx->spacing.md - 24.f;
    bool ok = centered("snackbar message", "Msg", center, lh) &&
              centered("snackbar action", "Undo", center, lh);

    /* The action button under the pointer is a row and its padding tall,
     * centered in the bar
     */
    float want = lh + ctx->spacing.xs * 2.f;
    pointer_at(ctx, 322.f, center, false);
    g_boxes = 0;
    iui_overlay_begin(ctx, &o);
    return ok && g_boxes > 1 &&
           expect(near(g_box[g_boxes - 1].rect.height, want),
                  "snackbar action button", g_box[g_boxes - 1].rect.height,
                  want) &&
           expect(near(mid(g_box[g_boxes - 1].rect), center),
                  "snackbar action button center", mid(g_box[g_boxes - 1].rect),
                  center);
}

static bool banner_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    float y0 = ctx->layout.y;
    iui_banner(ctx, &(iui_banner_options) {.message = "Msg", .action1 = "Act"});

    /* The banner is as tall as two rows; the message and the action button
     * center in it
     */
    float h = fmaxf(IUI_BANNER_MIN_HEIGHT, lh * 2.f + IUI_BANNER_PADDING * 2.f);
    bool ok = expect(near(ctx->layout.y - y0, h + ctx->padding),
                     "banner height", ctx->layout.y - y0, h + ctx->padding) &&
              centered("banner message", "Msg", y0 + h * 0.5f, lh) &&
              centered("banner action", "Act", y0 + h * 0.5f, lh);
    iui_end_window(ctx);
    return ok;
}

static bool tooltip_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    pointer_at(ctx, ctx->layout.x + 2.f, ctx->layout.y + 2.f, false);
    iui_tooltip(ctx, "Tip");
    const iui_rect_t *box = box_of(ctx->colors.inverse_surface);
    bool ok = box &&
              expect(near(box->height, fmaxf(IUI_TOOLTIP_MIN_HEIGHT,
                                             lh + IUI_TOOLTIP_PADDING * 2.f)),
                     "tooltip height", box->height, lh) &&
              centered("tooltip", "Tip", mid(*box), lh);
    iui_end_window(ctx);
    return ok;
}

static bool rich_tooltip_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    pointer_at(ctx, ctx->layout.x + 2.f, ctx->layout.y + 2.f, false);
    iui_tooltip_rich(ctx, "Head", "Body", "Act");
    const iui_rect_t *found = box_of(ctx->colors.inverse_surface);
    if (!found) {
        iui_end_window(ctx);
        return false;
    }
    iui_rect_t box = *found;
    float body_y = text_y("Body"), act_y = text_y("Act");

    /* A line, the gap, and the action row, in a box as tall as they are */
    float h = lh * 3.f + 4.f + 8.f + IUI_TOOLTIP_PADDING * 2.f;
    bool ok =
        expect(near(box.height, h), "rich tooltip height", box.height, h) &&
        expect(near(body_y - text_y("Head"), lh + 4.f), "rich tooltip title",
               body_y - text_y("Head"), lh + 4.f) &&
        expect(near(act_y - body_y, lh + 8.f), "rich tooltip action",
               act_y - body_y, lh + 8.f);

    /* The action button under the pointer is a row and its padding tall; the
     * tooltip stays while the pointer is on it
     */
    pointer_at(ctx, box.x + IUI_TOOLTIP_PADDING + 6.f, act_y + 2.f, false);
    g_boxes = 0;
    iui_tooltip_rich(ctx, "Head", "Body", "Act");
    iui_end_window(ctx);
    return ok && g_boxes > 1 &&
           expect(near(g_box[g_boxes - 1].rect.height, lh + 4.f),
                  "rich tooltip action button", g_box[g_boxes - 1].rect.height,
                  lh + 4.f);
}

static bool carousel_scene(iui_context *ctx, float lh)
{
    static iui_carousel_state carousel;
    scene_window(ctx);
    iui_carousel_begin(ctx, &carousel, 300.f, 100.f);
    iui_carousel_item(ctx, &carousel, "Img", "Title");
    const iui_rect_t *item = box_of(ctx->colors.surface_container);

    /* Each line is a text row tall, whose glyphs fill it */
    bool ok = item &&
              expect(near(text_y("Img"), item->y + item->height * 0.4f),
                     "carousel image", text_y("Img"),
                     item->y + item->height * 0.4f) &&
              expect(near(text_y("Title"), item->y + item->height * 0.8f),
                     "carousel title", text_y("Title"),
                     item->y + item->height * 0.8f);
    (void) lh;
    iui_carousel_end(ctx, &carousel);
    iui_end_window(ctx);
    return ok;
}

static bool tabs_scene(iui_context *ctx, float lh)
{
    static const char *const labels[] = {"One", "Two"};
    static const char *const icons[] = {"home", "search"};
    int selected = 0;
    scene_window(ctx);
    float y0 = ctx->layout.y;

    /* Without icons the label centers in the tab; with them the icon, the gap
     * and the label are centered together
     */
    iui_tabs(ctx, &selected, 2, labels, NULL, IUI_TAB_PRIMARY);
    bool ok = centered("tab label", "One", y0 + IUI_TAB_HEIGHT * 0.5f, lh);

    g_texts = 0;
    y0 = ctx->layout.y;
    iui_tabs(ctx, &selected, 2, labels, icons, IUI_TAB_PRIMARY);
    float want =
        y0 +
        (IUI_TAB_HEIGHT - (IUI_TAB_ICON_SIZE + IUI_TAB_ICON_LABEL_GAP + lh)) *
            0.5f +
        IUI_TAB_ICON_SIZE + IUI_TAB_ICON_LABEL_GAP;
    ok = expect(near(text_y("One"), want), "tab icon label", text_y("One"),
                want) &&
         ok;
    iui_end_window(ctx);
    return ok;
}

static bool rail_collapsed_scene(iui_context *ctx, float lh)
{
    static iui_nav_rail_state rail;
    iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL,
                          .state = &rail,
                          .x = 0.f,
                          .y = 50.f,
                          .size = 300.f};
    scene_window(ctx);
    iui_nav_begin(ctx, &nav);
    iui_nav_item(
        ctx, &nav,
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_end(ctx, &nav);

    /* The label is a text row tall, below the indicator */
    const iui_rect_t *pill = box_of(ctx->colors.secondary_container);
    float want = pill ? pill->y + IUI_NAV_RAIL_INDICATOR_HEIGHT + 4.f : 0.f;
    (void) lh;
    iui_end_window(ctx);
    return pill && expect(near(text_y("Home"), want), "rail label",
                          text_y("Home"), want);
}

static bool rail_expanded_scene(iui_context *ctx, float lh)
{
    static iui_nav_rail_state rail = {.expanded = true};
    iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL,
                          .state = &rail,
                          .x = 0.f,
                          .y = 50.f,
                          .size = 300.f};
    scene_window(ctx);
    iui_nav_begin(ctx, &nav);
    iui_nav_item(
        ctx, &nav,
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_end(ctx, &nav);

    /* Beside the icon, the label centers on the indicator */
    const iui_rect_t *pill = box_of(ctx->colors.secondary_container);
    iui_end_window(ctx);
    return pill && centered("expanded rail label", "Home", mid(*pill), lh);
}

static bool nav_bar_scene(iui_context *ctx, float lh)
{
    static iui_nav_bar_state bar;
    iui_nav_opts_t nav = {.kind = IUI_NAV_BAR,
                          .state = &bar,
                          .x = 0.f,
                          .y = 100.f,
                          .size = 300.f,
                          .total_items = 3};
    scene_window(ctx);
    iui_nav_begin(ctx, &nav);
    iui_nav_item(
        ctx, &nav,
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_end(ctx, &nav);

    /* Below the indicator, a text row tall */
    float want =
        100.f + 12.f + IUI_NAV_BAR_INDICATOR_HEIGHT + IUI_NAV_BAR_LABEL_GAP;
    (void) lh;
    iui_end_window(ctx);
    return expect(near(text_y("Home"), want), "navigation bar label",
                  text_y("Home"), want);
}

static bool drawer_scene(iui_context *ctx, float lh)
{
    static iui_nav_drawer_state drawer = {.open = true, .anim_progress = 1.f};
    iui_nav_opts_t nav = {.kind = IUI_NAV_DRAWER,
                          .state = &drawer,
                          .x = 0.f,
                          .y = 0.f,
                          .size = 300.f};
    scene_window(ctx);
    iui_nav_begin(ctx, &nav);
    iui_nav_item(
        ctx, &nav,
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_end(ctx, &nav);

    /* Centered in the item, whose selected pill is a full item */
    const iui_rect_t *pill = box_of(ctx->colors.secondary_container);
    iui_end_window(ctx);
    return pill && centered("drawer label", "Home", mid(*pill), lh);
}

static bool menu_scene(iui_context *ctx, float lh)
{
    static iui_menu_state menu;
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_MENU,
                            .state = &menu,
                            .x = 20.f,
                            .y = 20.f,
                            .screen_w = 400.f,
                            .screen_h = 400.f};
    iui_overlay_open(ctx, &o);
    iui_overlay_begin(ctx, &o);
    float top = menu.y + menu.height;
    g_texts = 0;
    iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Item"});
    return centered("menu item", "Item", top + IUI_MENU_ITEM_HEIGHT * 0.5f, lh);
}

static bool search_bar_scene(iui_context *ctx, float lh)
{
    static char query[8];
    static size_t cursor;
    scene_window(ctx);
    ctx->focused_edit = query;
    iui_search_bar(ctx, query, sizeof(query), &cursor,
                   &(iui_search_bar_options) {.placeholder = "Find"});

    /* The hint centers in the bar, and the caret is a line tall */
    const iui_rect_t *bar = box_of(ctx->colors.surface_container_high);
    const iui_rect_t *caret = box_of(ctx->colors.primary);
    iui_end_window(ctx);
    return bar && caret && centered("search bar hint", "Find", mid(*bar), lh) &&
           expect(near(caret->height, lh), "search bar caret", caret->height,
                  lh);
}

static bool search_view_scene(iui_context *ctx, float lh)
{
    static iui_search_view_state view;
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SEARCH_VIEW,
                            .state = &view,
                            .placeholder = "Find",
                            .screen_w = 400.f,
                            .screen_h = 400.f};
    iui_overlay_open(ctx, &o);
    g_texts = g_boxes = 0;
    iui_overlay_begin(ctx, &o);
    const iui_rect_t *field = box_of(ctx->colors.surface_container_high);
    bool ok = field && centered("search view hint", "Find", mid(*field), lh);

    float top = view.suggestion_y;
    iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Sug"});
    return ok && centered("search suggestion", "Sug",
                          top + IUI_SEARCH_VIEW_SUGGESTION_HEIGHT * 0.5f, lh);
}

static bool fab_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB,
                                           .label = "Add",
                                           .x = 20.f,
                                           .y = 200.f});
    const iui_rect_t *fab = box_of(ctx->colors.primary_container);
    iui_end_window(ctx);
    return fab && centered("extended FAB label", "Add", mid(*fab), lh);
}

static bool fab_menu_scene(iui_context *ctx, float lh)
{
    static const char *const items[] = {"Mail"};
    bool open = true;
    int chosen = -1;
    scene_window(ctx);
    float y = 300.f;
    iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB_MENU,
                                           .x = 300.f,
                                           .y = y,
                                           .icon = "add",
                                           .items = items,
                                           .count = 1,
                                           .open = &open,
                                           .chosen = &chosen});

    /* The item is a pill above the button; its label centers in it */
    float center =
        y - IUI_FAB_MENU_BUTTON_GAP - IUI_FAB_MENU_ITEM_HEIGHT * 0.5f;
    iui_end_window(ctx);
    return centered("FAB menu item", "Mail", center, lh);
}

static bool chip_scene(iui_context *ctx, float lh)
{
    bool on = true;
    scene_window(ctx);
    iui_chip(ctx, "Tag", IUI_CHIP_FILTER, NULL, &on);
    iui_end_window(ctx);
    return g_boxes > 0 && centered("chip", "Tag", mid(g_box[0].rect), lh);
}

static bool toggle_scene(iui_context *ctx, float lh)
{
    static iui_checkbox_state_t check;
    int group = 0;
    scene_window(ctx);

    /* A check box and a radio button are as tall as the touch target; their
     * labels center in it. A switch centers its label in the row.
     */
    float y0 = ctx->layout.y;
    float row = fmaxf(ctx->row_height, IUI_SELECTION_TOUCH_TARGET);
    iui_checkbox(ctx, "Box", &check);
    bool ok = centered("check box label", "Box", y0 + row * 0.5f, lh);

    y0 = ctx->layout.y;
    iui_radio(ctx, "Radio", &group, 0);
    ok = centered("radio label", "Radio", y0 + row * 0.5f, lh) && ok;

    bool on = true;
    y0 = ctx->layout.y;
    iui_switch(ctx, "Sw", &on, "I", "O");
    ok = centered("switch label", "Sw", y0 + ctx->row_height * 0.5f, lh) && ok;

    /* The icon in the thumb centers on the thumb, or fills it when taller */
    const iui_rect_t *thumb = last_box_of(ctx->colors.on_primary);
    ok = thumb &&
         expect(
             near(text_y("I"),
                  thumb->y + (thumb->height - fminf(thumb->height, lh)) * 0.5f),
             "switch icon", text_y("I"), thumb->y) &&
         ok;
    iui_end_window(ctx);
    return ok;
}

static bool dropdown_scene(iui_context *ctx, float lh)
{
    static const char *const options[] = {"One", "Two"};
    int selected = 0;
    iui_dropdown_options opts = {.options = options,
                                 .option_count = 2,
                                 .selected_index = &selected,
                                 .label = "Lab",
                                 .helper_text = "Help"};
    scene_window(ctx);
    float y0 = ctx->layout.y;
    iui_dropdown(ctx, &opts);
    const iui_rect_t *field = box_of(ctx->colors.surface_container_highest);

    /* The value sits a padding above the bottom of the field, and the helper
     * line takes a row below it
     */
    bool ok = field &&
              expect(near(text_y("One") + lh,
                          field->y + field->height - ctx->spacing.md),
                     "dropdown value", text_y("One") + lh,
                     field->y + field->height - ctx->spacing.md) &&
              expect(near(ctx->layout.y - y0,
                          field->height + lh + 4.f + ctx->padding),
                     "dropdown helper", ctx->layout.y - y0,
                     field->height + lh + 4.f + ctx->padding);

    if (!ok) {
        iui_end_window(ctx);
        return false;
    }

    /* A press on the field opens the menu, whose options center in their rows
     */
    pointer_at(ctx, field->x + 4.f, field->y + 4.f, true);
    ctx->layout.y = y0;
    g_texts = g_boxes = 0;
    iui_dropdown(ctx, &opts);
    const iui_rect_t *menu = box_of(ctx->colors.surface_container);
    ok = ok && menu &&
         centered("dropdown option", "Two",
                  menu->y + IUI_DROPDOWN_ITEM_HEIGHT * 1.5f, lh);
    iui_end_window(ctx);
    return ok;
}

static bool slider_scene(iui_context *ctx, float lh)
{
    float value = 50.f;
    scene_window(ctx);
    iui_rect_t row = iui_get_layout_rect(ctx);

    /* Holding the thumb shows its value in a pill, centered in it */
    pointer_at(ctx, row.x + row.width * 0.5f, row.y + 2.f, true);
    iui_slider(ctx, &value, 0.f, 100.f, 1.f,
               &(iui_slider_options) {.show_value_indicator = true});
    const iui_rect_t *bubble = NULL;
    for (int i = 0; i < g_boxes; i++)
        if (near(g_box[i].rect.height, IUI_SLIDER_VALUE_INDICATOR))
            bubble = &g_box[i].rect;
    iui_end_window(ctx);
    return bubble && centered("slider value", "50", mid(*bubble), lh);
}

static bool button_scene(iui_context *ctx, float lh)
{
    scene_window(ctx);
    float y0 = ctx->layout.y;
    iui_button(ctx, &(iui_button_options) {.label = "Go"});
    iui_end_window(ctx);
    return centered("button label", "Go", y0 + ctx->row_height * 0.5f, lh);
}

static bool table_scene(iui_context *ctx, float lh)
{
    static iui_table_state table;
    static const float widths[] = {-1.f};
    scene_window(ctx);
    float y0 = ctx->layout.y;
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                                .table = &table,
                                                .cols = 1,
                                                .widths = widths,
                                                .header = true});
    iui_layout_next(ctx, "Head");
    iui_layout_next(ctx, "Cell");
    iui_layout_end(ctx);
    iui_end_window(ctx);
    return centered("table header", "Head", y0 + IUI_TABLE_HEADER_HEIGHT * 0.5f,
                    lh) &&
           centered("table cell", "Cell",
                    y0 + IUI_TABLE_HEADER_HEIGHT + IUI_TABLE_ROW_HEIGHT * 0.5f,
                    lh);
}

static bool time_picker_scene(iui_context *ctx, float lh)
{
    static iui_time_picker_state picker;
    iui_overlay_opts_t o = {.kind = IUI_OVERLAY_TIME_PICKER,
                            .state = &picker,
                            .hour = 9,
                            .minute = 30,
                            .use_24h = true,
                            .screen_w = 400.f,
                            .screen_h = 400.f};
    iui_overlay_open(ctx, &o);
    g_texts = g_boxes = 0;
    iui_overlay_begin(ctx, &o);

    /* The colon between the boxes is on the row of the numbers */
    (void) lh;
    return expect(near(text_y(":"), text_y("09")), "time picker colon",
                  text_y(":"), text_y("09"));
}

#ifdef CONFIG_FEATURE_TYPOGRAPHY
/* A styled text advances the layout by one and a fifth of its own line */
static bool styled_text_scene(iui_context *ctx, float lh)
{
    (void) lh;
    scene_window(ctx);
    float y0 = ctx->layout.y;
    iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT, "Head");
    float want = iui_text_height_vec(24.f) * 1.2f;
    bool ok = expect(near(ctx->layout.y - y0, want), "styled text advance",
                     ctx->layout.y - y0, want);
    iui_end_window(ctx);
    return ok;
}
#endif

/*CASES*/

static const struct {
    const char *name;
    scene_fn fn;
} scenes[] = {
    {"text field", textfield_scene},
    {"list", list_scene},
    {"app bar", appbar_scene},
    {"dialog", dialog_scene},
    {"full-screen dialog", fullscreen_scene},
    {"snackbar", snackbar_scene},
    {"banner", banner_scene},
    {"tooltip", tooltip_scene},
    {"rich tooltip", rich_tooltip_scene},
    {"carousel", carousel_scene},
    {"tabs", tabs_scene},
    {"collapsed rail", rail_collapsed_scene},
    {"expanded rail", rail_expanded_scene},
    {"navigation bar", nav_bar_scene},
    {"navigation drawer", drawer_scene},
    {"menu", menu_scene},
    {"search bar", search_bar_scene},
    {"search view", search_view_scene},
    {"extended FAB", fab_scene},
    {"FAB menu", fab_menu_scene},
    {"chip", chip_scene},
    {"check box, radio and switch", toggle_scene},
    {"dropdown", dropdown_scene},
    {"slider", slider_scene},
    {"button", button_scene},
    {"table", table_scene},
    {"time picker", time_picker_scene},
#ifdef CONFIG_FEATURE_TYPOGRAPHY
    {"styled text", styled_text_scene},
#endif
    /*TABLE*/
};

int main(void)
{
    if (!line_height_holds()) {
        fprintf(stderr, "vtext-scale: a line of text has the wrong height\n");
        return 1;
    }
    for (size_t i = 0; i < sizeof(scenes) / sizeof(scenes[0]); i++) {
        if (!run_scene(scenes[i].fn)) {
            fprintf(stderr, "vtext-scale: %s lays text out by font height\n",
                    scenes[i].name);
            return 1;
        }
    }
    if (!vtext_bound_holds()) {
        fprintf(stderr, "vtext-scale: a glyph reaches past its extent\n");
        return 1;
    }
    printf("vtext-scale: extents hold at %g units per em\n",
           (double) IUI_FONT_UNITS_PER_EM);
    return 0;
}
