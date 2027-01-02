/*
 * MD3 Component Extensions Tests
 *
 * Tests for textfield variants, switch, card, progress, button styled,
 * typography scale, and shape tokens.
 */

#include "common.h"

/* TextField Variants Tests */

#if defined(CONFIG_MODULE_INPUT)
static void test_textfield_variants(void)
{
    TEST(textfield_variants);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static char buffer1[64] = "Test text";
    static iui_edit_state cursor1 = {.cursor = 9};

    iui_textfield_options opts1 = {
        .style = IUI_TEXTFIELD_FILLED,
        .placeholder = "Placeholder",
    };
    iui_textfield(ctx, buffer1, sizeof(buffer1), &cursor1, &opts1);

    static char buffer2[64] = "";
    static iui_edit_state cursor2 = {0};
    iui_textfield_options opts2 = {
        .style = IUI_TEXTFIELD_OUTLINED,
        .placeholder = "Enter text",
    };
    iui_textfield(ctx, buffer2, sizeof(buffer2), &cursor2, &opts2);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

/* Text drawn by the last textfield frame with its color and position */
typedef struct {
    char text[24];
    float x, y;
    uint32_t color;
} note_entry;
#if defined(CONFIG_MODULE_INPUT)
static note_entry g_notes[16];
static int g_note_count;

static void note_log_text(float x,
                          float y,
                          const char *text,
                          uint32_t color,
                          void *user)
{
    (void) user;
    if (g_note_count >= 16)
        return;
    note_entry *n = &g_notes[g_note_count++];
    snprintf(n->text, sizeof(n->text), "%s", text);
    n->x = x;
    n->y = y;
    n->color = color;
}

static const note_entry *find_note(const char *text)
{
    for (int i = 0; i < g_note_count; i++)
        if (!strcmp(g_notes[i].text, text))
            return &g_notes[i];
    return NULL;
}

/* One frame of a field with @opts holding @text; returns the field rect and the
 * layout advance through *@advance
 */
static iui_rect_t note_frame(iui_context *ctx,
                             const char *text,
                             const iui_textfield_options *opts,
                             float *advance)
{
    static char buf[64];
    static iui_edit_state edit;
    snprintf(buf, sizeof(buf), "%s", text);
    g_note_count = 0;
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_rect_t field = iui_get_layout_rect(ctx);
    iui_textfield(ctx, buf, sizeof(buf), &edit, opts);
    *advance = iui_get_layout_rect(ctx).y - field.y;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return field;
}

/* Supporting text, error text and the counter sit in one row below the field,
 * 4dp under it and 16dp in from its sides; the row is added to the layout only
 * when one of them is set, the error text replaces the supporting text, and an
 * error or a text over the counter's maximum draws the error color
 */
static void test_textfield_supporting_text(void)
{
    TEST(textfield_supporting_text);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = note_log_text;
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    float plain, advance;
    note_frame(ctx, "abc", &(iui_textfield_options) {0}, &plain);

    /* Supporting text: under the field, the layout grows by its row */
    iui_rect_t f = note_frame(
        ctx, "abc", &(iui_textfield_options) {.supporting_text = "Hint"},
        &advance);
    const note_entry *n = find_note("Hint");
    ASSERT_NOT_NULL(n);
    ASSERT_EQ(md3_check_textfield_supporting_padding_h((int) (n->x - f.x), 1.f),
              MD3_OK);
    ASSERT_NEAR(n->y, f.y + IUI_TEXTFIELD_HEIGHT + 4.f, 0.001f);
    ASSERT_EQ(md3_check_textfield_supporting_padding_v(
                  (int) (n->y - f.y - IUI_TEXTFIELD_HEIGHT), 1.f),
              MD3_OK);
    ASSERT_EQ(n->color, t->on_surface_variant);
    ASSERT_NEAR(advance - plain, 4.f + ctx->font_height, 0.001f);
    ASSERT_EQ(test_count_boxes_of(t->error), 0);

    /* Error text replaces it, in the error color, with an error border */
    note_frame(ctx, "abc",
               &(iui_textfield_options) {.supporting_text = "Hint",
                                         .error_text = "Required"},
               &advance);
    ASSERT_NULL(find_note("Hint"));
    n = find_note("Required");
    ASSERT_NOT_NULL(n);
    ASSERT_EQ(n->color, t->error);
    ASSERT_TRUE(test_count_boxes_of(t->error) > 0);

    /* Counter: code points, not bytes; "é" is two bytes and one code point */
    note_frame(ctx,
               "a\xC3\xA9"
               "b",
               &(iui_textfield_options) {.counter_max = 10}, &advance);
    n = find_note("3/10");
    ASSERT_NOT_NULL(n);
    ASSERT_EQ(n->color, t->on_surface_variant);
    ASSERT_NEAR(n->x + iui_get_text_width(ctx, "3/10"), f.x + f.width - 16.f,
                0.001f);
    ASSERT_EQ(test_count_boxes_of(t->error), 0);

    /* Over the maximum: the counter and the field turn to the error state */
    note_frame(
        ctx, "abcdefghijkl",
        &(iui_textfield_options) {.counter_max = 10, .supporting_text = "Hint"},
        &advance);
    n = find_note("12/10");
    ASSERT_NOT_NULL(n);
    ASSERT_EQ(n->color, t->error);
    ASSERT_NOT_NULL(find_note("Hint"));
    ASSERT_TRUE(test_count_boxes_of(t->error) > 0);

    /* An empty error text is no error, and a disabled field shows none */
    note_frame(ctx, "abc", &(iui_textfield_options) {.error_text = ""},
               &advance);
    ASSERT_NEAR(advance, plain, 0.001f);
    ASSERT_EQ(test_count_boxes_of(t->error), 0);
    note_frame(
        ctx, "abc",
        &(iui_textfield_options) {.error_text = "Required", .disabled = true},
        &advance);
    ASSERT_NOT_NULL(find_note("Required"));
    ASSERT_EQ(test_count_boxes_of(t->error), 0);

    free(buffer);
    PASS();
}
#endif

/* Switch Component Tests */

#if defined(CONFIG_MODULE_INPUT)
/* Text drawn by one frame of a switch whose icons are "+" (on) and "-" (off) */
static const char *switch_icon_frame(iui_context *ctx, bool *value)
{
    g_text_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_switch(ctx, "Sw", value, "+", "-");
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return test_find_logged_text("+")   ? "+"
           : test_find_logged_text("-") ? "-"
                                        : "";
}

static void test_switch_component(void)
{
    TEST(switch_component);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    /* The icon follows the state: the on icon in the thumb when on, the off
     * icon when off, and none when the caller gives no icons
     */
    bool on = true, off = false;
    ASSERT_STR_EQ(switch_icon_frame(ctx, &on), "+");
    ASSERT_NULL(test_find_logged_text("-"));
    ASSERT_STR_EQ(switch_icon_frame(ctx, &off), "-");
    ASSERT_NULL(test_find_logged_text("+"));

    /* The track is the primary color when on and a surface color when off */
    g_box_log_count = 0;
    g_text_log_count = 0;
    bool plain_on = true;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_switch(ctx, "Sw", &plain_on, NULL, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(test_count_boxes_of(t->primary) > 0);
    ASSERT_TRUE(test_find_logged_text("+") == NULL);
    ASSERT_TRUE(test_find_logged_text("-") == NULL);

    g_box_log_count = 0;
    bool plain_off = false;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_switch(ctx, "Sw", &plain_off, NULL, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(test_count_boxes_of(t->primary), 0);

    free(buffer);
    PASS();
}
#endif

/* Card Components Tests */

static void test_card_components(void)
{
    TEST(card_components);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 600, 400, 0);

    iui_card_begin(ctx, 10, 10, 200, 100, IUI_CARD_ELEVATED);
    iui_text(ctx, IUI_ALIGN_LEFT, "Elevated card content");

    iui_card_begin(ctx, 220, 10, 200, 100, IUI_CARD_FILLED);
    iui_text(ctx, IUI_ALIGN_LEFT, "Filled card content");

    iui_card_begin(ctx, 10, 120, 200, 100, IUI_CARD_OUTLINED);
    iui_text(ctx, IUI_ALIGN_LEFT, "Outlined card content");

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 3);

    free(buffer);
    PASS();
}

/* Progress Indicators Tests */

static void test_progress_indicators(void)
{
    TEST(progress_indicators);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_progress_linear(ctx, 50, 100, false);
    iui_progress_linear(ctx, 0, 100, true);

    if (iui_has_vector_primitives(ctx)) {
        iui_progress_circular(ctx, 75, 100, 50, false);
        iui_progress_circular(ctx, 0, 100, 50, true);
    }

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 2);

    if (iui_has_vector_primitives(ctx)) {
        ASSERT_TRUE(g_draw_arc_calls >= 1);
    }

    free(buffer);
    PASS();
}

/* Start angle of the last arc drawn */
static float g_arc_start;
static void capture_arc(float cx,
                        float cy,
                        float radius,
                        float start,
                        float end,
                        float width,
                        uint32_t color,
                        void *user)
{
    (void) cx, (void) cy, (void) radius, (void) end;
    (void) width, (void) color, (void) user;
    g_arc_start = start;
}

/* Draw one 1/10 s frame of an indeterminate circular indicator; returns the
 * start angle of its arc
 */
static float circular_frame(iui_context *ctx)
{
    g_arc_start = -1.f;
    iui_begin_frame(ctx, 0.1f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_progress_circular(ctx, 0, 100, 50, true);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return g_arc_start;
}

/* Indeterminate indicators run on their own clock: the circular arc rotates by
 * the same step every frame, and a keystroke (which restarts the caret blink)
 * does not move it back. The linear bar sits mid-track at half period.
 */
static void test_progress_indeterminate_clock(void)
{
    TEST(progress_indeterminate_clock);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_arc = capture_arc;

    float step = 2.f * IUI_PI * 0.1f / IUI_PROGRESS_CIRCULAR_PERIOD;
    float prev = circular_frame(ctx);
    ASSERT_NEAR(prev, step, 1e-3);
    for (int i = 0; i < 4; i++) {
        /* What typing in a text field does to the blink phase */
        ctx->cursor_blink = 0.f;
        float now = circular_frame(ctx);
        ASSERT_NEAR(now - prev, step, 1e-3);
        prev = now;
    }

    /* Linear: half a period in, the bar is centered on the track */
    void *buffer2 = malloc(iui_min_memory_size());
    iui_context *ctx2 = create_test_context(buffer2, false);
    ASSERT_NOT_NULL(ctx2);
    iui_begin_frame(ctx2, IUI_PROGRESS_LINEAR_PERIOD * 0.5f);
    iui_begin_window(ctx2, "Test", 0, 0, 400, 300, 0);
    float x = ctx2->layout.x, w = ctx2->layout.width;
    iui_progress_linear(ctx2, 0, 100, true);
    iui_end_window(ctx2);
    iui_end_frame(ctx2);
    ASSERT_NEAR(g_last_box_w, w * 0.3f, 0.5f);
    ASSERT_NEAR(g_last_box_x + g_last_box_w * 0.5f, x + w * 0.5f, 0.5f);

    free(buffer2);
    free(buffer);
    PASS();
}

/* A circular indicator too small for its stroke draws no circle or arc with a
 * negative radius, but still takes its space
 */
static void test_progress_circular_tiny(void)
{
    TEST(progress_circular_tiny);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    float y = ctx->layout.y;
    iui_progress_circular(ctx, 50, 100, 2.f, false);
    iui_progress_circular(ctx, 0, 100, 4.f, true);
    float advance = ctx->layout.y - y;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(g_draw_circle_calls, 0);
    ASSERT_EQ(g_draw_arc_calls, 0);
    ASSERT_NEAR(advance, 6.f, 0.001f);

    free(buffer);
    PASS();
}

/* Button Styled Variants Tests */

#if defined(CONFIG_MODULE_BASIC)
static void test_button_styled_variants(void)
{
    TEST(button_styled_variants);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    bool clicked;

    clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Tonal",
                                               .alignment = IUI_ALIGN_CENTER,
                                               .style = IUI_BUTTON_TONAL});
    (void) clicked;
    iui_newline(ctx);

    clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Filled",
                                               .alignment = IUI_ALIGN_CENTER,
                                               .style = IUI_BUTTON_FILLED});
    (void) clicked;
    iui_newline(ctx);

    clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Outlined",
                                               .alignment = IUI_ALIGN_CENTER,
                                               .style = IUI_BUTTON_OUTLINED});
    (void) clicked;
    iui_newline(ctx);

    clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Text",
                                               .alignment = IUI_ALIGN_CENTER,
                                               .style = IUI_BUTTON_TEXT});
    (void) clicked;
    iui_newline(ctx);

    clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Elevated",
                                               .alignment = IUI_ALIGN_CENTER,
                                               .style = IUI_BUTTON_ELEVATED});
    (void) clicked;

    iui_newline(ctx);
    clicked =
        iui_button(ctx, &(iui_button_options) {.label = "Macro Filled",
                                               .alignment = IUI_ALIGN_LEFT,
                                               .style = IUI_BUTTON_FILLED});
    (void) clicked;

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 5);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_ACTION) && defined(CONFIG_MODULE_BASIC)
/* Outlined buttons and cards follow their rounded shape: with arc support the
 * outline corners are arcs, not the square corners of a rectangle outline.
 */
static void test_outlined_buttons_round_corners(void)
{
    TEST(outlined_buttons_round_corners);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    reset_counters();
    iui_button(ctx, &(iui_button_options) {.label = "Outlined",
                                           .alignment = IUI_ALIGN_LEFT,
                                           .style = IUI_BUTTON_OUTLINED});
    ASSERT_EQ(g_draw_arc_calls, 4);
    iui_newline(ctx);
    reset_counters();
    iui_button(ctx,
               &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                      .icon = "add",
                                      .icon_style = IUI_ICON_BUTTON_OUTLINED});
    ASSERT_EQ(g_draw_arc_calls, 4);
    reset_counters();
    iui_card_begin(ctx, 10, 150, 200, 100, IUI_CARD_OUTLINED);
    ASSERT_EQ(g_draw_arc_calls, 4);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Boxes drawn by one button of @style, the mouse away from it */
static void style_button_frame(iui_context *ctx, iui_button_style_t style)
{
    test_mouse_pos(ctx, 790.f, 590.f);
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_button(ctx,
               &(iui_button_options) {
                   .label = "Go", .alignment = IUI_ALIGN_LEFT, .style = style});
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Each button style draws its own container: filled the primary color, tonal
 * the surface container, elevated the high surface container; outlined and text
 * buttons have none at rest.
 */
static void test_button_style_containers(void)
{
    TEST(button_style_containers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    style_button_frame(ctx, IUI_BUTTON_FILLED);
    ASSERT_EQ(test_count_boxes_of(t->primary), 1);

    style_button_frame(ctx, IUI_BUTTON_TONAL);
    ASSERT_EQ(test_count_boxes_of(t->surface_container), 1);
    ASSERT_EQ(test_count_boxes_of(t->primary), 0);

    style_button_frame(ctx, IUI_BUTTON_ELEVATED);
    /* The window body shares this color, so the button is the second box */
    ASSERT_EQ(test_count_boxes_of(t->surface_container_high), 2);

    style_button_frame(ctx, IUI_BUTTON_TEXT);
    ASSERT_EQ(test_count_boxes_of(t->primary), 0);
    ASSERT_EQ(test_count_boxes_of(t->surface_container), 0);
    ASSERT_EQ(test_count_boxes_of(t->surface_container_high), 1);
    int text_boxes = g_box_log_count;

    /* Outlined adds only the outline to what a text button draws */
    style_button_frame(ctx, IUI_BUTTON_OUTLINED);
    ASSERT_EQ(test_count_boxes_of(t->primary), 0);
    ASSERT_EQ(test_count_boxes_of(t->surface_container), 0);
    ASSERT_EQ(test_count_boxes_of(t->surface_container_high), 1);
    ASSERT_TRUE(test_count_boxes_of(t->outline) > 0);
    ASSERT_TRUE(g_box_log_count > text_boxes);

    free(buffer);
    PASS();
}

/* An elevated button is lifted by a shadow drawn before its container; the
 * other styles cast none.
 */
static void test_button_elevated_shadow(void)
{
    TEST(button_elevated_shadow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);
    uint32_t shadow = t->shadow & 0x00FFFFFFu;

    style_button_frame(ctx, IUI_BUTTON_ELEVATED);
    int container = -1, shadows = 0;
    for (int i = 0; i < g_box_log_count; i++) {
        if (g_box_log[i].color == t->surface_container_high)
            container = i; /* the window body first, then the button */
    }
    ASSERT_TRUE(container > 1);
    iui_rect_t c = g_box_log[container].rect;
    bool around = false;
    for (int i = 0; i < g_box_log_count; i++) {
        if ((g_box_log[i].color & 0x00FFFFFFu) != shadow)
            continue;
        shadows++;
        ASSERT_TRUE(i < container);
        iui_rect_t r = g_box_log[i].rect;
        around |= r.x <= c.x + c.width * .5f &&
                  c.x + c.width * .5f <= r.x + r.width &&
                  r.y <= c.y + c.height * .5f &&
                  c.y + c.height * .5f <= r.y + r.height;
    }
    ASSERT_TRUE(around || shadows == 0);
#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_TRUE(shadows > 0);
#else
    ASSERT_EQ(shadows, 0);
#endif

    const iui_button_style_t flat[] = {IUI_BUTTON_FILLED, IUI_BUTTON_TONAL,
                                       IUI_BUTTON_OUTLINED, IUI_BUTTON_TEXT};
    for (size_t i = 0; i < sizeof(flat) / sizeof(flat[0]); i++) {
        style_button_frame(ctx, flat[i]);
        for (int j = 0; j < g_box_log_count; j++)
            ASSERT_TRUE((g_box_log[j].color & 0x00FFFFFFu) != shadow);
    }

    free(buffer);
    PASS();
}
#endif

/* Typography Scale Tests */

static void test_typography_scale(void)
{
    TEST(typography_scale);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    reset_counters();
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 500, 0);

    iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT,
                    "Headline Small");
    iui_text_styled(ctx, IUI_TEXT_TITLE_LARGE, IUI_ALIGN_LEFT, "Title Large");
    iui_text_styled(ctx, IUI_TEXT_TITLE_MEDIUM, IUI_ALIGN_LEFT, "Title Medium");
    iui_text_styled(ctx, IUI_TEXT_TITLE_SMALL, IUI_ALIGN_LEFT, "Title Small");
    iui_text_styled(ctx, IUI_TEXT_BODY_LARGE, IUI_ALIGN_LEFT, "Body Large");
    iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT, "Body Medium");
    iui_text_styled(ctx, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Body Small");
    iui_text_styled(ctx, IUI_TEXT_LABEL_LARGE, IUI_ALIGN_LEFT, "Label Large");
    iui_text_styled(ctx, IUI_TEXT_LABEL_MEDIUM, IUI_ALIGN_LEFT, "Label Medium");
    iui_text_styled(ctx, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Label Small");

    iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_CENTER, "Value: %d",
                    42);
    iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_RIGHT, "Float: %.2f",
                    3.14f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_TRUE(g_draw_box_calls >= 2);

    free(buffer);
    PASS();
}

/* Shape Tokens Tests */

static void test_shape_tokens(void)
{
    TEST(shape_tokens);

    ASSERT_EQ(iui_shape_tokens_default.none, 0.f);
    ASSERT_EQ(iui_shape_tokens_default.extra_small, 2.f);
    ASSERT_EQ(iui_shape_tokens_default.small, 4.f);
    ASSERT_EQ(iui_shape_tokens_default.medium, 8.f);
    ASSERT_EQ(iui_shape_tokens_default.large, 12.f);
    ASSERT_EQ(iui_shape_tokens_default.extra_large, 16.f);

    ASSERT_EQ(iui_shape_tokens_compact.none, 0.f);
    ASSERT_EQ(iui_shape_tokens_compact.small, 2.f);
    ASSERT_EQ(iui_shape_tokens_compact.medium, 4.f);

    PASS();
}

static void test_typography_scale_values(void)
{
    TEST(typography_scale_values);

    ASSERT_EQ(iui_typography_scale_default.headline_small, 24.f);
    ASSERT_EQ(iui_typography_scale_default.title_large, 22.f);
    ASSERT_EQ(iui_typography_scale_default.title_medium, 16.f);
    ASSERT_EQ(iui_typography_scale_default.title_small, 14.f);
    ASSERT_EQ(iui_typography_scale_default.body_large, 16.f);
    ASSERT_EQ(iui_typography_scale_default.body_medium, 14.f);
    ASSERT_EQ(iui_typography_scale_default.body_small, 12.f);
    ASSERT_EQ(iui_typography_scale_default.label_large, 14.f);
    ASSERT_EQ(iui_typography_scale_default.label_medium, 12.f);
    ASSERT_EQ(iui_typography_scale_default.label_small, 11.f);

    ASSERT_TRUE(iui_typography_scale_dense.headline_small <
                iui_typography_scale_default.headline_small);
    ASSERT_TRUE(iui_typography_scale_dense.body_medium <
                iui_typography_scale_default.body_medium);

    PASS();
}

#if defined(CONFIG_MODULE_ACTION)
/* Render one FAB in its own frame and return the rect it was tracked with.
 * @label selects an extended FAB; *@clicked receives the return value.
 */
static iui_md3_tracked_t fab_frame(iui_context *ctx,
                                   iui_fab_size_t size,
                                   const char *label,
                                   bool *clicked)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    bool hit =
        label ? iui_button(
                    ctx,
                    &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB,
                                           .x = 100,
                                           .y = 100,
                                           .icon = "add",
                                           .label = label})
              : iui_button(ctx,
                           &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB,
                                                  .x = 100,
                                                  .y = 100,
                                                  .icon = "add",
                                                  .fab_size = size});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    if (clicked)
        *clicked = hit;
    iui_md3_tracked_t none = {0};
    return ctx->md3.count > 0 ? ctx->md3.components[0] : none;
}
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Segmented buttons render at 40dp and accept presses across the 48dp touch
 * target, so MD3 validation reports no violation.
 */
static void test_segmented_touch_target(void)
{
    TEST(segmented_touch_target);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    const char *labels[] = {"Day", "Week"};
    uint32_t selected = 0;
    float pill_y = 0.f;
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        iui_rect_t row = iui_get_layout_rect(ctx);
        pill_y = row.y + ctx->padding;
        /* Second frame: press the second segment just above its pill */
        if (frame == 1) {
            test_mouse_pos(ctx, row.x + row.width * 0.75f, pill_y - 3.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_segmented(ctx, labels, 2, &selected);
        iui_end_window(ctx);
        iui_end_frame(ctx);

        iui_md3_tracked_t t = ctx->md3.components[0];
        ASSERT_EQ(t.type, IUI_MD3_COMP_SEGMENTED);
        ASSERT_EQ(t.violations, MD3_OK);
        ASSERT_NEAR(t.bounds.height, IUI_SEGMENTED_TOUCH_TARGET, 0.001f);
    }
    ASSERT_EQ(selected, 1u);

    free(buffer);
    PASS();
}

/* Every segment's label sits on the pill's vertical center: the unselected ones
 * on the same line as the chosen one
 */
static void test_segmented_labels_centered(void)
{
    TEST(segmented_labels_centered);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    const char *labels[] = {"Day", "Week", "Month"};
    uint32_t selected = 1;
    g_text_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_rect_t row = iui_get_layout_rect(ctx);
    float pill_y = row.y + ctx->padding;
    iui_segmented(ctx, labels, 3, &selected);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    float want = pill_y + (IUI_SEGMENTED_HEIGHT - ctx->font_height) / 2.f;
    for (int i = 0; i < 3; i++) {
        const test_text_entry *e = test_find_logged_text(labels[i]);
        ASSERT_NOT_NULL(e);
        ASSERT_NEAR(e->y, want, 0.001f);
    }
    /* The unselected labels are also centered across their segments */
    float seg_w = row.width / 3.f, x0 = row.x;
    float day_w = mock_text_width("Day", NULL);
    ASSERT_NEAR(test_find_logged_text("Day")->x, x0 + (seg_w - day_w) / 2.f,
                0.5f);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_ACTION)
static void test_fab_sizes_and_clicks(void)
{
    TEST(fab_sizes_and_clicks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    test_mouse_pos(ctx, 399, 299);

    /* Each size renders at its MD3 dimensions and corner radius */
    bool clicked = true;
    iui_md3_tracked_t t = fab_frame(ctx, IUI_FAB_STANDARD, NULL, &clicked);
    ASSERT_FALSE(clicked);
    ASSERT_EQ(t.type, IUI_MD3_COMP_FAB);
    ASSERT_NEAR(t.bounds.x, 100.f, 0.001f);
    ASSERT_NEAR(t.bounds.y, 100.f, 0.001f);
    ASSERT_NEAR(t.bounds.width, IUI_FAB_SIZE, 0.001f);
    ASSERT_NEAR(t.bounds.height, IUI_FAB_SIZE, 0.001f);
    ASSERT_NEAR(t.corner_radius, IUI_FAB_CORNER_RADIUS, 0.001f);

    t = fab_frame(ctx, IUI_FAB_SMALL, NULL, &clicked);
    ASSERT_FALSE(clicked);
    ASSERT_EQ(t.type, IUI_MD3_COMP_FAB_SMALL);
    ASSERT_EQ(t.violations, MD3_OK);
    ASSERT_NEAR(t.bounds.width, IUI_FAB_SMALL_SIZE, 0.001f);
    ASSERT_NEAR(t.bounds.height, IUI_FAB_SMALL_SIZE, 0.001f);
    ASSERT_NEAR(t.corner_radius, IUI_FAB_SMALL_CORNER_RADIUS, 0.001f);

    t = fab_frame(ctx, IUI_FAB_LARGE, NULL, &clicked);
    ASSERT_FALSE(clicked);
    ASSERT_EQ(t.type, IUI_MD3_COMP_FAB_LARGE);
    ASSERT_NEAR(t.bounds.width, IUI_FAB_LARGE_SIZE, 0.001f);
    ASSERT_NEAR(t.bounds.height, IUI_FAB_LARGE_SIZE, 0.001f);
    ASSERT_NEAR(t.corner_radius, IUI_FAB_LARGE_CORNER_RADIUS, 0.001f);

    /* Extended FAB: pill whose width is padding + icon + gap + label */
    t = fab_frame(ctx, IUI_FAB_STANDARD, "Create", &clicked);
    ASSERT_FALSE(clicked);
    float expect_w = IUI_FAB_EXTENDED_PADDING * 2.f + IUI_FAB_ICON_SIZE +
                     IUI_FAB_EXTENDED_GAP + mock_text_width("Create", NULL);
    ASSERT_NEAR(t.bounds.width, expect_w, 0.001f);
    ASSERT_NEAR(t.bounds.height, IUI_FAB_EXTENDED_HEIGHT, 0.001f);
    ASSERT_NEAR(t.corner_radius, IUI_FAB_EXTENDED_HEIGHT * 0.5f, 0.001f);

    /* An extended FAB without a label is rejected */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    ASSERT_FALSE(iui_button(
        ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB,
                                    .x = 100,
                                    .y = 100,
                                    .icon = "add",
                                    .label = NULL}));
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Pressing inside a FAB reports a click */
    test_mouse_pos(ctx, 120, 120);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    fab_frame(ctx, IUI_FAB_STANDARD, NULL, &clicked);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_TRUE(clicked);

    /* The small FAB's touch target is expanded to 48dp: a press 3px outside its
     * 40dp container still hits, one 10px outside does not.
     */
    test_mouse_pos(ctx, 100 + IUI_FAB_SMALL_SIZE + 3.f, 120);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    fab_frame(ctx, IUI_FAB_SMALL, NULL, &clicked);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_TRUE(clicked);

    test_mouse_pos(ctx, 100 + IUI_FAB_SMALL_SIZE + 10.f, 120);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    fab_frame(ctx, IUI_FAB_SMALL, NULL, &clicked);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_FALSE(clicked);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_NAVIGATION)
static void test_tab_functions(void)
{
    TEST(tab_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    const char *labels[] = {"Tab 1", "Tab 2", "Tab 3"};
    const char *icons[] = {"home", "search", "settings"};

    /* Test primary tabs */
    int selected = 0;
    iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_PRIMARY);
    ASSERT_EQ(selected, 0);

    /* Test tabs with icons */
    selected = 0;
    iui_tabs(ctx, &selected, 3, labels, icons, IUI_TAB_PRIMARY);
    ASSERT_EQ(selected, 0);

    /* Test secondary tabs */
    selected = 0;
    iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_SECONDARY);
    ASSERT_EQ(selected, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_SEARCH)
static void test_search_bar_functions(void)
{
    TEST(search_bar_functions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    char search_buffer[64] = "";
    size_t cursor = 0;

    /* Test basic search bar */
    bool committed =
        iui_search_bar(ctx, search_buffer, sizeof(search_buffer), &cursor,
                       &(iui_search_bar_options) {.placeholder = "Search..."})
            .committed;
    ASSERT_FALSE(committed);

    /* Test extended search bar */
    iui_value_result result =
        iui_search_bar(ctx, search_buffer, sizeof(search_buffer), &cursor,
                       &(iui_search_bar_options) {.placeholder = "Search",
                                                  .leading_icon = "search",
                                                  .trailing_icon = "clear"});
    ASSERT_FALSE(result.changed);
    ASSERT_FALSE(result.committed);
    ASSERT_FALSE(result.activated);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A modal opened above the search bar must block its clear icon */
static void test_search_bar_clear_blocked_by_modal(void)
{
    TEST(search_bar_clear_blocked_by_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[64] = "query";
    size_t cursor = 5;

    /* Open a modal in a previous frame, then click the clear icon area */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "blocker"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_rect_t bar = iui_get_layout_rect(ctx);
    test_mouse_pos(ctx, bar.x + bar.width - 28.f, bar.y + 28.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_value_result r = iui_search_bar(ctx, text, sizeof(text), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(r.changed || r.committed || r.activated);
    ASSERT_STR_EQ(text, "query");

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    free(buffer);
    PASS();
}

/* One frame with a search bar under an optional user modal drawn before it,
 * typing @ch. Reports whether the bar left the character for others.
 */
static iui_value_result search_bar_type_frame(iui_context *ctx,
                                              char *text,
                                              size_t size,
                                              size_t *cursor,
                                              bool modal,
                                              int ch,
                                              bool *char_left)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    if (modal) {
        iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                      .id = "blocker"});
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    }
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (ch)
        test_char(ctx, ch);
    iui_value_result r = iui_search_bar(ctx, text, size, cursor, NULL);
    *char_left = ctx->char_input == ch;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* A focused search bar, or an open search view, covered by a modal opened later
 * must not edit its text or swallow the keys meant for the modal.
 */
static void test_search_keyboard_blocked_by_modal(void)
{
    TEST(search_keyboard_blocked_by_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[64] = "query";
    size_t cursor = 5;
    bool left = false;

    /* The bar has keyboard focus */
    ctx->focused_edit = text;
    search_bar_type_frame(ctx, text, sizeof(text), &cursor, false, 0, &left);
    ASSERT_TRUE(ctx->focused_edit == text);

    /* A modal opens programmatically: typing reaches the modal, not the bar */
    for (int i = 0; i < 2; i++) {
        iui_value_result r = search_bar_type_frame(ctx, text, sizeof(text),
                                                   &cursor, true, 'x', &left);
        ASSERT_FALSE(r.changed);
        ASSERT_TRUE(left);
        ASSERT_STR_EQ(text, "query");
    }

    /* Once it closes, the bar still has focus and edits again */
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_value_result r = search_bar_type_frame(ctx, text, sizeof(text), &cursor,
                                               false, 'y', &left);
    ASSERT_TRUE(r.changed);
    ASSERT_STR_EQ(text, "queryy");

    /* A search view under a user modal opened after it stays untouched */
    iui_search_view_state view = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {
                              .kind = IUI_OVERLAY_SEARCH_VIEW, .state = &view});
    for (int frame = 0; frame < 3; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        if (frame == 2)
            test_char(ctx, 'z');
        bool began = iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                        .state = &view,
                                        .screen_w = 400.f,
                                        .screen_h = 300.f,
                                        .placeholder = "Find"});
        bool char_left = ctx->char_input == (frame == 2 ? 'z' : 0);
        if (began)
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &view});
        if (frame >= 1) {
            iui_overlay_begin(ctx, &(iui_overlay_opts_t) {
                                       .kind = IUI_OVERLAY_MODAL, .id = "top"});
            iui_overlay_end(ctx,
                            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
        }
        iui_end_frame(ctx);
        ASSERT_TRUE(began);
        ASSERT_TRUE(char_left);
        ASSERT_STR_EQ(view.query, "");
    }

    free(buffer);
    PASS();
}

/* A search bar handed a buffer with no terminator inside @size reads nothing
 * past it: the bar is skipped, like a text field with an invalid buffer.
 */
static void test_search_bar_unterminated_buffer(void)
{
    TEST(search_bar_unterminated_buffer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* "abcd" then a guard byte the bar must never reach */
    char storage[5] = {'a', 'b', 'c', 'd', 'X'};
    size_t cursor = 4;
    ctx->renderer.draw_text = test_log_draw_text;
    g_text_log_count = 0;
    ctx->focused_edit = storage;

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    float y = ctx->layout.y;
    iui_value_result r = iui_search_bar(ctx, storage, 4, &cursor, NULL);
    bool advanced = ctx->layout.y != y;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(r.changed);
    ASSERT_FALSE(advanced);
    ASSERT_NULL(test_find_logged_text("abcdX"));
    ASSERT_EQ(storage[4], 'X');

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_PICKER)
static void test_date_time_picker_functions(void)
{
    TEST(date_time_picker_functions);

    /* Test date picker state functions */
    iui_date_picker_state date_picker = {0};
    ASSERT_FALSE(date_picker.open);

    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                            .state = &date_picker,
                                            .year = 2023,
                                            .month = 12,
                                            .day = 25});
    ASSERT_TRUE(date_picker.open);
    ASSERT_EQ(date_picker.year, 2023);
    ASSERT_EQ(date_picker.month, 12);
    ASSERT_EQ(date_picker.day, 25);

    iui_overlay_close(NULL,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DATE_PICKER,
                                             .state = &date_picker});
    ASSERT_FALSE(date_picker.open);

    /* Test time picker state functions */
    iui_time_picker_state time_picker = {0};
    ASSERT_FALSE(time_picker.open);

    /* 14:30 in 12H format -> 2:30 PM */
    iui_overlay_open(NULL,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &time_picker,
                                            .hour = 14,
                                            .minute = 30,
                                            .use_24h = false});
    ASSERT_TRUE(time_picker.open);
    ASSERT_EQ(time_picker.hour, 2); /* 14 % 12 = 2 (2 PM in 12H format) */
    ASSERT_EQ(time_picker.minute, 30);
    ASSERT_FALSE(time_picker.use_24h);

    iui_overlay_close(NULL,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                             .state = &time_picker});
    ASSERT_FALSE(time_picker.open);

    PASS();
}

/* In 24H mode the dial has a single ring: picking a number must keep the
 * current half of the day instead of collapsing to 1-12.
 */
static void test_time_picker_24h_keeps_half_day(void)
{
    TEST(time_picker_24h_keeps_half_day);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    const float sw = 800.f, sh = 600.f;
    iui_time_picker_state picker = {0};
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                            .state = &picker,
                                            .hour = 15,
                                            .minute = 0,
                                            .use_24h = true});

    /* Frame 1: open protection frame */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_overlay_begin(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                             .state = &picker,
                                             .screen_w = sw,
                                             .screen_h = sh});
    iui_end_frame(ctx);

    /* Frame 2: click "15" on the inner 24H ring (3 o'clock) */
    float pad = IUI_TIME_PICKER_PADDING, dial = IUI_TIME_PICKER_DIAL_SIZE;
    float dialog_w = dial + pad * 2.f;
    float dialog_h = pad * 4.f + IUI_TIME_PICKER_HEADER_HEIGHT + dial + 40.f;
    float cx = (sw - dialog_w) * 0.5f + pad + dial * 0.5f;
    float cy = (sh - dialog_h) * 0.5f + pad * 2.f +
               IUI_TIME_PICKER_HEADER_HEIGHT + dial * 0.5f;
    test_mouse_pos(
        ctx, cx + dial * 0.5f * 0.75f - IUI_TIME_PICKER_SELECTOR_SIZE, cy);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_overlay_begin(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                             .state = &picker,
                                             .screen_w = sw,
                                             .screen_h = sh});
    iui_end_frame(ctx);

    ASSERT_EQ(picker.hour, 15);
    ASSERT_TRUE(picker.selecting_minute);

    iui_overlay_close(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                             .state = &picker});
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_overlay_begin(ctx,
                      &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_TIME_PICKER,
                                             .state = &picker,
                                             .screen_w = sw,
                                             .screen_h = sh});
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_LIST)
/* Box draws for one list item and one menu item, mouse away from both */
static int count_item_boxes(iui_context *ctx, bool disabled)
{
    iui_menu_state menu = {0};
    iui_overlay_open(
        ctx,
        &(iui_overlay_opts_t) {
            .kind = IUI_OVERLAY_MENU, .state = &menu, .x = 300.f, .y = 300.f});

    int boxes = 0;
    for (int frame = 0; frame < 2; frame++) {
        test_mouse_pos(ctx, 790.f, 590.f);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 280, 200, 0);
        reset_counters();
        iui_list_item(ctx, &(iui_list_item_options) {.headline = "Item",
                                                     .disabled = disabled});
        if (iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                                     .state = &menu})) {
            iui_overlay_item(
                ctx,
                &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU,
                                       .state = &menu},
                &(iui_overlay_item_t) {.text = "Item", .disabled = disabled});
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                     .kind = IUI_OVERLAY_MENU, .state = &menu});
        }
        boxes = g_draw_box_calls;
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    iui_overlay_close(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MENU, .state = &menu});
    iui_end_frame(ctx);
    return boxes;
}

/* Disabled list and menu items dim their content; they must not get a full-size
 * state layer painted over them.
 */
static void test_disabled_items_have_no_state_layer(void)
{
    TEST(disabled_items_have_no_state_layer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int enabled = count_item_boxes(ctx, false);
    int disabled = count_item_boxes(ctx, true);
    ASSERT_EQ(disabled, enabled);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_ACTION)
/* Container color drawn by one icon button, mouse away from it */
static uint32_t icon_button_container(iui_context *ctx,
                                      iui_icon_button_style_t style,
                                      bool *selected)
{
    test_mouse_pos(ctx, 790.f, 590.f);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 200, 200, 0);
    reset_counters();
    iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                           .icon = "add",
                                           .icon_style = style,
                                           .selected = selected});
    uint32_t color = g_draw_box_calls ? g_last_box_color : 0;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return color;
}

/* Plain filled/tonal icon buttons use the MD3 default container; the
 * surface_container_highest color is reserved for unselected toggles.
 */
static void test_icon_button_plain_container_colors(void)
{
    TEST(icon_button_plain_container_colors);
    void *buffer = malloc(iui_min_memory_size());
    /* Vector primitives keep the icon glyph out of the box draw calls */
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    const iui_theme_t *theme = iui_get_theme(ctx);

    ASSERT_EQ(icon_button_container(ctx, IUI_ICON_BUTTON_FILLED, NULL),
              theme->primary);
    ASSERT_EQ(icon_button_container(ctx, IUI_ICON_BUTTON_TONAL, NULL),
              theme->secondary_container);

    bool off = false, on = true;
    ASSERT_EQ(icon_button_container(ctx, IUI_ICON_BUTTON_FILLED, &off),
              theme->surface_container_highest);
    ASSERT_EQ(icon_button_container(ctx, IUI_ICON_BUTTON_FILLED, &on),
              theme->primary);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_ACTION) || defined(CONFIG_MODULE_INPUT) ||    \
    defined(CONFIG_MODULE_LIST) || defined(CONFIG_MODULE_NAVIGATION) || \
    defined(CONFIG_MODULE_SEARCH)
/* Press the left button at (@x, @y) for the next frame only */
static void press_at(iui_context *ctx, float x, float y)
{
    test_mouse_pos(ctx, x, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
}

static void release_away(iui_context *ctx)
{
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    test_mouse_pos(ctx, 790.f, 590.f);
}
#endif

#if defined(CONFIG_MODULE_ACTION)
/* One frame with a single icon button; @rect receives its layout origin */
static bool icon_button_frame(iui_context *ctx,
                              iui_icon_button_style_t style,
                              bool *selected,
                              iui_rect_t *rect)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 200, 200, 0);
    if (rect)
        *rect = iui_get_layout_rect(ctx);
    reset_counters();
    bool clicked =
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
                                               .icon = "add",
                                               .icon_style = style,
                                               .selected = selected});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

/* Standard and outlined icon buttons: container/outline drawing, clicks, and
 * the selected toggle.
 */
static void test_icon_button_styles_and_toggle(void)
{
    TEST(icon_button_styles_and_toggle);
    void *buffer = malloc(iui_min_memory_size());
    /* Vector primitives keep the icon glyph out of the box draw calls */
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    const iui_theme_t *theme = iui_get_theme(ctx);
    release_away(ctx);

    /* Standard style draws no container at all */
    iui_rect_t r;
    ASSERT_FALSE(icon_button_frame(ctx, IUI_ICON_BUTTON_STANDARD, NULL, &r));
    ASSERT_EQ(g_draw_box_calls, 0);

    /* Outlined: an outline when unselected, an inverse container when selected
     */
    bool sel = false;
    icon_button_frame(ctx, IUI_ICON_BUTTON_OUTLINED, &sel, NULL);
    ASSERT_TRUE(g_draw_box_calls > 0);
    ASSERT_EQ(g_last_box_color, theme->outline);
    sel = true;
    icon_button_frame(ctx, IUI_ICON_BUTTON_OUTLINED, &sel, NULL);
    ASSERT_EQ(g_draw_box_calls, 1);
    ASSERT_EQ(g_last_box_color, theme->inverse_surface);

    /* Pressing a toggle flips its state and reports a click */
    float cx = r.x + IUI_ICON_BUTTON_SIZE * 0.5f;
    float cy = r.y + IUI_ICON_BUTTON_SIZE * 0.5f;
    sel = false;
    press_at(ctx, cx, cy);
    ASSERT_TRUE(icon_button_frame(ctx, IUI_ICON_BUTTON_OUTLINED, &sel, NULL));
    release_away(ctx);
    ASSERT_TRUE(sel);
    press_at(ctx, cx, cy);
    ASSERT_TRUE(icon_button_frame(ctx, IUI_ICON_BUTTON_FILLED, &sel, NULL));
    release_away(ctx);
    ASSERT_FALSE(sel);

    /* A plain button clicks without a state to toggle */
    press_at(ctx, cx, cy);
    ASSERT_TRUE(icon_button_frame(ctx, IUI_ICON_BUTTON_STANDARD, NULL, NULL));
    release_away(ctx);

    /* A press well outside the 48dp touch target is ignored */
    press_at(ctx, r.x + IUI_ICON_BUTTON_SIZE + 30.f, cy);
    ASSERT_FALSE(icon_button_frame(ctx, IUI_ICON_BUTTON_OUTLINED, &sel, NULL));
    release_away(ctx);
    ASSERT_FALSE(sel);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_NAVIGATION)
/* One frame of five primary tabs in a 400px window, too narrow for five 90dp
 * tabs; @rect receives the tab row
 */
static int narrow_tabs_frame(iui_context *ctx, int selected, iui_rect_t *rect)
{
    static const char *labels[] = {"One", "Two", "Three", "Four", "Five"};
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    if (rect)
        *rect = iui_get_layout_rect(ctx);
    iui_tabs(ctx, &selected, 5, labels, NULL, IUI_TAB_PRIMARY);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return selected;
}

/* Tabs that do not fit at their minimum width share the container instead of
 * running past it: 70% across the row is the fourth tab
 */
static void test_tabs_squeeze_into_container(void)
{
    TEST(tabs_squeeze_into_container);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    narrow_tabs_frame(ctx, 0, &row);
    ASSERT_TRUE(row.width < 5.f * IUI_TAB_MIN_WIDTH);
    press_at(ctx, row.x + row.width * 0.7f, row.y + IUI_TAB_HEIGHT * 0.5f);
    ASSERT_EQ(narrow_tabs_frame(ctx, 0, NULL), 3);
    release_away(ctx);
    press_at(ctx, row.x + row.width - 2.f, row.y + IUI_TAB_HEIGHT * 0.5f);
    ASSERT_EQ(narrow_tabs_frame(ctx, 0, NULL), 4);
    release_away(ctx);

    free(buffer);
    PASS();
}

/* Clicking an icon tab selects it */
static void test_tabs_with_icons_click(void)
{
    TEST(tabs_with_icons_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    const char *labels[] = {"Home", "Find", "Prefs"};
    const char *icons[] = {"home", "search", "settings"};
    release_away(ctx);

    int selected = 0;
    iui_rect_t row = {0};
    for (int frame = 0; frame < 3; frame++) {
        if (frame == 1)
            press_at(ctx, row.x + row.width * (2.5f / 3.f),
                     row.y + IUI_TAB_HEIGHT * 0.5f);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        row = iui_get_layout_rect(ctx);
        iui_tabs(ctx, &selected, 3, labels, icons, IUI_TAB_PRIMARY);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        if (frame == 0)
            ASSERT_EQ(selected, 0);
        if (frame == 1)
            release_away(ctx);
    }
    ASSERT_EQ(selected, 2);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_SEARCH)
/* One frame with a search bar */
static iui_value_result search_frame(iui_context *ctx,
                                     char *text,
                                     size_t size,
                                     size_t *cursor,
                                     iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_value_result r = iui_search_bar(ctx, text, size, cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* Focus by click, type, submit with Enter, clear with the trailing icon */
static void test_search_bar_type_submit_clear(void)
{
    TEST(search_bar_type_submit_clear);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    char text[16] = "";
    size_t cursor = 0;
    iui_rect_t bar;
    release_away(ctx);

    /* Unfocused: typing goes nowhere */
    search_frame(ctx, text, sizeof(text), &cursor, &bar);
    test_char(ctx, 'x');
    iui_value_result r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_FALSE(r.changed);
    ASSERT_STR_EQ(text, "");

    /* Click the middle of the bar to focus it, then type */
    press_at(ctx, bar.x + bar.width * 0.5f,
             bar.y + IUI_SEARCH_BAR_HEIGHT * 0.5f);
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    /* A press on the bar only focuses it */
    ASSERT_FALSE(r.changed || r.committed || r.activated);
    release_away(ctx);
    test_char(ctx, 'h');
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_TRUE(r.changed);
    test_char(ctx, 'i');
    search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_STR_EQ(text, "hi");
    ASSERT_EQ(cursor, 2);

    /* Enter submits without changing the text */
    test_key(ctx, IUI_KEY_ENTER);
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_TRUE(r.committed && r.activated);
    ASSERT_FALSE(r.changed);
    ASSERT_STR_EQ(text, "hi");

    /* The clear icon at the trailing edge empties the buffer */
    press_at(ctx,
             bar.x + bar.width - IUI_SEARCH_BAR_PADDING_H -
                 IUI_SEARCH_BAR_ICON_SIZE * 0.5f,
             bar.y + IUI_SEARCH_BAR_HEIGHT * 0.5f);
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    release_away(ctx);
    ASSERT_TRUE(r.changed && r.activated);
    ASSERT_FALSE(r.committed);
    ASSERT_STR_EQ(text, "");
    ASSERT_EQ(cursor, 0);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_LIST)
/* Render one list item; returns its click result and how far it advanced the
 * layout cursor.
 */
static bool list_item_frame(iui_context *ctx,
                            iui_list_type_t type,
                            const iui_list_item_options *item,
                            float *advance,
                            iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_rect_t before = iui_get_layout_rect(ctx);
    iui_list_item_options typed;
    if (item) {
        typed = *item;
        typed.type = type;
    }
    bool clicked = iui_list_item(ctx, item ? &typed : NULL);
    if (advance)
        *advance = iui_get_layout_rect(ctx).y - before.y;
    if (row)
        *row = before;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return clicked;
}

static void test_list_item_heights_clicks_controls(void)
{
    TEST(list_item_heights_clicks_controls);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    release_away(ctx);

    /* Each type advances the layout by its MD3 height */
    iui_list_item_options item = {.headline = "Item", .supporting = "Sub"};
    float adv = 0.f;
    iui_rect_t row;
    list_item_frame(ctx, IUI_LIST_ONE_LINE, &item, &adv, &row);
    ASSERT_NEAR(adv, IUI_LIST_ONE_LINE_HEIGHT, 0.001f);
    list_item_frame(ctx, IUI_LIST_TWO_LINE, &item, &adv, NULL);
    ASSERT_NEAR(adv, IUI_LIST_TWO_LINE_HEIGHT, 0.001f);
    list_item_frame(ctx, IUI_LIST_THREE_LINE, &item, &adv, NULL);
    ASSERT_NEAR(adv, IUI_LIST_THREE_LINE_HEIGHT, 0.001f);

    /* NULL options or a missing headline draw nothing */
    ASSERT_FALSE(list_item_frame(ctx, IUI_LIST_ONE_LINE, NULL, &adv, NULL));
    ASSERT_NEAR(adv, 0.f, 0.001f);
    iui_list_item_options no_headline = {.supporting = "Sub"};
    ASSERT_FALSE(
        list_item_frame(ctx, IUI_LIST_ONE_LINE, &no_headline, &adv, NULL));
    ASSERT_NEAR(adv, 0.f, 0.001f);

    /* A press on the item body is a click, unless the item is disabled */
    float cy = row.y + IUI_LIST_ONE_LINE_HEIGHT * 0.5f;
    press_at(ctx, row.x + row.width * 0.5f, cy);
    ASSERT_TRUE(list_item_frame(ctx, IUI_LIST_ONE_LINE, &item, NULL, NULL));
    release_away(ctx);
    iui_list_item_options disabled = {.headline = "Off", .disabled = true};
    press_at(ctx, row.x + row.width * 0.5f, cy);
    ASSERT_FALSE(
        list_item_frame(ctx, IUI_LIST_ONE_LINE, &disabled, NULL, NULL));
    release_away(ctx);

    /* A press on the trailing switch toggles it, without an item click */
    bool on = false;
    iui_list_item_options sw = {
        .headline = "Wi-Fi",
        .trailing_type = IUI_LIST_TRAILING_SWITCH,
        .checkbox_value = &on,
    };
    float sw_x = row.x + row.width - IUI_LIST_PADDING_H -
                 IUI_SWITCH_TRACK_WIDTH * 0.8f * 0.5f;
    press_at(ctx, sw_x, cy);
    ASSERT_FALSE(list_item_frame(ctx, IUI_LIST_ONE_LINE, &sw, NULL, NULL));
    release_away(ctx);
    ASSERT_TRUE(on);

    /* Same for the leading checkbox */
    bool checked = false;
    iui_list_item_options cb = {
        .headline = "Agree",
        .leading_type = IUI_LIST_LEADING_CHECKBOX,
        .checkbox_value = &checked,
    };
    press_at(ctx, row.x + IUI_LIST_PADDING_H + IUI_LIST_ICON_SIZE * 0.5f, cy);
    ASSERT_FALSE(list_item_frame(ctx, IUI_LIST_ONE_LINE, &cb, NULL, NULL));
    release_away(ctx);
    ASSERT_TRUE(checked);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_NAVIGATION)
/* A scrolled medium app bar draws its elevation shadow under the bar, not over
 * it: no shadow box follows the bar background
 */
static void test_top_app_bar_shadow_under_bar(void)
{
    TEST(top_app_bar_shadow_under_bar);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    float bar_y = ctx->layout.y;
    int first = g_box_log_count;
    iui_top_app_bar(ctx, "Title", IUI_APPBAR_MEDIUM, 1000.f);
    int last = g_box_log_count;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    uint32_t shadow = ctx->colors.shadow & 0x00FFFFFFu;
    int bar = -1, shadows = 0;
    for (int i = first; i < last; i++) {
        iui_rect_t r = g_box_log[i].rect;
        if (bar < 0 && r.y == bar_y && r.height == IUI_APPBAR_COLLAPSED_HEIGHT)
            bar = i;
        if ((g_box_log[i].color & 0x00FFFFFFu) == shadow) {
            shadows++;
            ASSERT_TRUE(bar < 0);
        }
    }
    ASSERT_TRUE(bar >= 0);
    /* Fully scrolled, the bar has moved from surface to its container tone */
    ASSERT_EQ(g_box_log[bar].color, ctx->colors.surface_container);
#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_TRUE(shadows > 0);
#else
    ASSERT_EQ(shadows, 0);
#endif

    free(buffer);
    PASS();
}

/* Indicator of three tabs ("A", "Three", "C") with "Three" selected: the last
 * primary-colored box, which must come after the divider
 */
static test_box_entry tab_indicator(iui_context *ctx,
                                    iui_tab_style_t style,
                                    float *tab_w)
{
    static const char *labels[] = {"A", "Three", "C"};
    test_box_entry found = {{0}, 0};
    int divider = -1, at = -1;
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    *tab_w = ctx->layout.width / 3.f;
    int tab_sel = 1;
    iui_tabs(ctx, &tab_sel, 3, labels, NULL, style);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    for (int i = 0; i < g_box_log_count; i++) {
        if (g_box_log[i].color == ctx->colors.outline_variant)
            divider = i;
        if (g_box_log[i].color == ctx->colors.primary) {
            found = g_box_log[i];
            at = i;
        }
    }
    if (at < divider)
        found.color = 0; /* divider drawn over the indicator */
    return found;
}

/* MD3 tab indicators: primary tabs get a 3dp indicator as wide as the label,
 * secondary tabs a 2dp one across the whole tab, both above the divider
 */
static void test_tab_indicator_styles(void)
{
    TEST(tab_indicator_styles);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    float tab_w = 0.f;
    test_box_entry ind = tab_indicator(ctx, IUI_TAB_PRIMARY, &tab_w);
    ASSERT_EQ(ind.color, ctx->colors.primary);
    ASSERT_NEAR(ind.rect.width, mock_text_width("Three", NULL), 0.01f);
    /* Drawn twice as tall under a clip, to round only its top corners */
    ASSERT_NEAR(ind.rect.height, IUI_TAB_INDICATOR_HEIGHT * 2.f, 0.01f);

    ind = tab_indicator(ctx, IUI_TAB_SECONDARY, &tab_w);
    ASSERT_EQ(ind.color, ctx->colors.primary);
    ASSERT_NEAR(ind.rect.width, tab_w, 0.01f);
    ASSERT_NEAR(ind.rect.height, IUI_TAB_SECONDARY_INDICATOR_HEIGHT, 0.01f);

    free(buffer);
    PASS();
}
#endif

/* App bars, badges, tooltips, tables and list dividers */

#if defined(CONFIG_MODULE_NAVIGATION)
/* One frame of a window holding a top app bar with two actions.
 *
 * Returns the navigation result; @actions receives the two action results and
 * @after the layout row after the bar.
 */
static bool top_app_bar_frame(iui_context *ctx,
                              iui_appbar_size_t size,
                              float scroll,
                              bool actions[2],
                              iui_rect_t *before,
                              iui_rect_t *after)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Bar", 0, 0, 400, 300, IUI_WINDOW_PINNED);
    *before = iui_get_layout_rect(ctx);
    bool nav = iui_top_app_bar(ctx, "Title", size, scroll);
    actions[0] = iui_top_app_bar_action(ctx, "search");
    actions[1] = iui_top_app_bar_action(ctx, "more_vert");
    *after = iui_get_layout_rect(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return nav;
}

/* The top app bar advances the layout by its (collapsing) height, and its
 * navigation icon and actions report a click on the release over them.
 */
static void test_top_app_bar_layout_and_clicks(void)
{
    TEST(top_app_bar_layout_and_clicks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool act[2];
    iui_rect_t before, after;
    test_mouse_pos(ctx, 390.f, 290.f);
    ASSERT_FALSE(
        top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after));
    ASSERT_FALSE(act[0] || act[1]);
    ASSERT_NEAR(after.y - before.y, IUI_APPBAR_SMALL_HEIGHT, 0.001f);

    /* Medium and large collapse with the scroll offset down to 64dp */
    top_app_bar_frame(ctx, IUI_APPBAR_MEDIUM, 0.f, act, &before, &after);
    ASSERT_NEAR(after.y - before.y, IUI_APPBAR_MEDIUM_HEIGHT, 0.001f);
    top_app_bar_frame(ctx, IUI_APPBAR_MEDIUM, 24.f, act, &before, &after);
    ASSERT_NEAR(after.y - before.y, IUI_APPBAR_MEDIUM_HEIGHT - 24.f, 0.001f);
    top_app_bar_frame(ctx, IUI_APPBAR_LARGE, 0.f, act, &before, &after);
    ASSERT_NEAR(after.y - before.y, IUI_APPBAR_LARGE_HEIGHT, 0.001f);
    top_app_bar_frame(ctx, IUI_APPBAR_LARGE, 1000.f, act, &before, &after);
    ASSERT_NEAR(after.y - before.y, IUI_APPBAR_COLLAPSED_HEIGHT, 0.001f);
    top_app_bar_frame(ctx, IUI_APPBAR_CENTER, 50.f, act, &before, &after);
    ASSERT_NEAR(after.y - before.y, IUI_APPBAR_SMALL_HEIGHT, 0.001f);

    /* Small bar: navigation icon at the left, actions from the right */
    float icon = IUI_APPBAR_ICON_BUTTON_SIZE;
    float cy = before.y + IUI_APPBAR_SMALL_HEIGHT * 0.5f;
    float nav_x = IUI_APPBAR_PADDING_H + icon * 0.5f;
    float act0_x = 400.f - IUI_APPBAR_PADDING_H - icon * 0.5f;
    float act1_x = act0_x - icon - IUI_APPBAR_ACTION_GAP;
    float xs[3] = {nav_x, act0_x, act1_x};
    for (int target = 0; target < 3; target++) {
        test_mouse_pos(ctx, xs[target], cy);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        bool nav =
            top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after);
        ASSERT_FALSE(nav || act[0] || act[1]); /* nothing on press */
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        nav =
            top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after);
        ASSERT_EQ(nav, target == 0);
        ASSERT_EQ(act[0], target == 1);
        ASSERT_EQ(act[1], target == 2);
    }

    /* Actions need a bar drawn this frame: a release over the first action slot
     * is ignored before the bar and taken after it. They also stop at the
     * maximum.
     */
    test_mouse_pos(ctx, act0_x, cy);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Bar", 0, 0, 400, 300, IUI_WINDOW_PINNED);
    ASSERT_FALSE(iui_top_app_bar_action(ctx, "search"));
    iui_top_app_bar(ctx, "Title", IUI_APPBAR_SMALL, 0.f);
    ASSERT_TRUE(iui_top_app_bar_action(ctx, "search"));
    for (int i = 0; i < IUI_APPBAR_MAX_ACTIONS + 2; i++)
        iui_top_app_bar_action(ctx, "search");
    ASSERT_EQ(ctx->appbar.action_count, IUI_APPBAR_MAX_ACTIONS);
    ASSERT_FALSE(iui_top_app_bar_action(ctx, NULL));
    iui_end_window(ctx);
    ASSERT_FALSE(iui_top_app_bar(ctx, "Title", IUI_APPBAR_SMALL, 0.f));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A top app bar icon clicks only when the press also started on it: a press
 * elsewhere dragged onto the navigation icon (or an action) does not count.
 */
static void test_top_app_bar_ignores_drag_onto_icon(void)
{
    TEST(top_app_bar_ignores_drag_onto_icon);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool act[2];
    iui_rect_t before, after;
    test_mouse_pos(ctx, 200.f, 250.f); /* window body, no widget */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after);
    test_mouse_pos(ctx, IUI_APPBAR_PADDING_H + 24.f,
                   before.y + IUI_APPBAR_SMALL_HEIGHT * 0.5f);
    top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_FALSE(
        top_app_bar_frame(ctx, IUI_APPBAR_SMALL, 0.f, act, &before, &after));

    free(buffer);
    PASS();
}

/* One frame of a bottom app bar at the bottom of an 800x600 screen */
static void bottom_app_bar_frame(iui_context *ctx,
                                 iui_bottom_app_bar_state *bar,
                                 bool results[3],
                                 int *clip_depth_inside)
{
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_nav_begin(ctx,
                  &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR,
                                     .state = bar,
                                     .x = 0.f,
                                     .y = 600.f - IUI_BOTTOM_APP_BAR_HEIGHT,
                                     .size = 800.f});
    *clip_depth_inside = ctx->clip.depth;
    results[0] = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = bar},
        &(iui_nav_item_t) {.icon = "search"});
    results[1] = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = bar},
        &(iui_nav_item_t) {.icon = "delete"});
    results[2] = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = bar},
        &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB,
                           .icon = "add",
                           .fab_size = IUI_FAB_STANDARD});
    iui_nav_end(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = bar});
    iui_end_frame(ctx);
}

/* Bottom app bar actions sit left to right, the FAB on the right; each acts on
 * the press over it. The bar clips its content and restores the clip.
 */
static void test_bottom_app_bar_actions_and_fab(void)
{
    TEST(bottom_app_bar_actions_and_fab);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_bottom_app_bar_state bar = {0};
    bool r[3];
    int depth = 0;
    float bar_y = 600.f - IUI_BOTTOM_APP_BAR_HEIGHT;
    test_mouse_pos(ctx, 400.f, 300.f);
    reset_counters();
    bottom_app_bar_frame(ctx, &bar, r, &depth);
    ASSERT_FALSE(r[0] || r[1] || r[2]);
    ASSERT_EQ(depth, 1);
    ASSERT_EQ(ctx->clip.depth, 0);
    ASSERT_FALSE(bar.clipped);
    ASSERT_EQ(bar.action_count, 2);
    ASSERT_NEAR(bar.y, bar_y, 0.001f);
    ASSERT_TRUE(g_draw_box_calls >= 2); /* bar and FAB containers */

    float size = IUI_BOTTOM_APP_BAR_ICON_CONTAINER_SIZE;
    float pad = IUI_BOTTOM_APP_BAR_ICON_PADDING;
    float cy = bar_y + IUI_BOTTOM_APP_BAR_HEIGHT * 0.5f;
    /* Aim 2px inside each control's right edge to also check the spacing */
    float xs[3] = {
        pad + size - 2.f,
        pad * 2.f + size * 2.f - 2.f,
        800.f - IUI_BOTTOM_APP_BAR_FAB_OFFSET - 2.f,
    };
    for (int target = 0; target < 3; target++) {
        test_mouse_pos(ctx, xs[target], cy);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        bottom_app_bar_frame(ctx, &bar, r, &depth);
        for (int i = 0; i < 3; i++)
            ASSERT_EQ(r[i], i == target);
    }

    /* A modal blocks the bar */
    test_mouse_pos(ctx, xs[0], cy);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                                  .id = "blocker"});
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR,
                                          .state = &bar,
                                          .x = 0.f,
                                          .y = bar_y,
                                          .size = 800.f});
    ASSERT_FALSE(iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "search"}));
    iui_nav_end(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = &bar});
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

/* Badges: a dot, and a count clamped to "max+" (999+ at most); a zero or
 * negative count draws nothing.
 */
static void test_badges(void)
{
    BEGIN_TEST_WINDOW(badges);
    ctx->renderer.draw_text = test_log_draw_text;

    reset_counters();
    iui_badge_dot(ctx, 100.f, 50.f);
    ASSERT_EQ(g_draw_box_calls, 1);
    ASSERT_EQ(g_last_box_color, ctx->colors.error);
    ASSERT_NEAR(g_last_box_w, IUI_BADGE_DOT_SIZE, 0.001f);
    ASSERT_NEAR(g_last_box_x + g_last_box_w * 0.5f, 100.f - IUI_BADGE_OFFSET_X,
                0.001f);
    ASSERT_NEAR(g_last_box_y + g_last_box_h * 0.5f, 50.f + IUI_BADGE_OFFSET_Y,
                0.001f);

    static const struct {
        int count, max;
        const char *label;
    } cases[] = {
        {5, 99, "5"},        {99, 99, "99"},       {150, 99, "99+"},
        {5000, 0, "999+"},   {5000, 2000, "999+"}, {7, -1, "7"},
        {1000, 999, "999+"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset_counters();
        g_text_log_count = 0;
        iui_badge_number(ctx, 100.f, 50.f, cases[i].count, cases[i].max);
        ASSERT_EQ(g_text_log_count, 1);
        ASSERT_STR_EQ(g_text_log[0].text, cases[i].label);
        ASSERT_EQ(g_last_box_color, ctx->colors.error);
        float want_w =
            fmaxf(IUI_BADGE_LABEL_SIZE,
                  8.f * strlen(cases[i].label) + IUI_BADGE_LABEL_PADDING * 2.f);
        ASSERT_NEAR(g_last_box_w, want_w, 0.001f);
        ASSERT_NEAR(g_last_box_h, IUI_BADGE_LABEL_SIZE, 0.001f);
    }

    reset_counters();
    iui_badge_number(ctx, 100.f, 50.f, 0, 99);
    iui_badge_number(ctx, 100.f, 50.f, -3, 99);
    ASSERT_EQ(g_draw_box_calls, 0);
    ASSERT_EQ(g_draw_text_calls, 0);

    END_TEST_WINDOW();
}

/* A plain tooltip shows only while its anchor row is hovered */
static void test_plain_tooltip(void)
{
    TEST(plain_tooltip);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    for (int hovered = 0; hovered <= 1; hovered++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        iui_rect_t row = iui_get_layout_rect(ctx);
        test_mouse_pos(ctx, hovered ? row.x + 5.f : 390.f,
                       hovered ? row.y + 5.f : 290.f);
        reset_counters();
        g_text_log_count = 0;
        iui_tooltip(ctx, "Tip");
        if (!hovered) {
            ASSERT_EQ(g_draw_box_calls, 0);
            ASSERT_EQ(g_text_log_count, 0);
        } else {
            ASSERT_EQ(g_draw_box_calls, 1);
            ASSERT_EQ(g_last_box_color, ctx->colors.inverse_surface);
            ASSERT_NEAR(
                g_last_box_w,
                fmaxf(IUI_TOOLTIP_MIN_WIDTH, 24.f + IUI_TOOLTIP_PADDING * 2.f),
                0.001f);
            ASSERT_TRUE(g_last_box_y >= row.y + ctx->row_height);
            ASSERT_NOT_NULL(test_find_logged_text("Tip"));
        }
        iui_tooltip(ctx, NULL);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    /* Outside a window it draws nothing */
    iui_begin_frame(ctx, 1.f / 60.f);
    reset_counters();
    iui_tooltip(ctx, "Tip");
    ASSERT_EQ(g_draw_box_calls, 0);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A tooltip whose anchor is covered by a standard bottom sheet does not show:
 * the sheet, not the anchor, has the pointer
 */
static void test_tooltip_hidden_under_sheet(void)
{
    TEST(tooltip_hidden_under_sheet);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_bottom_sheet_state sheet = {
        .height = 500.f, .open = true, .anim_progress = 1.f};
    bool shown = false;
    for (int frame = 0; frame < 3; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 200, 400, 300, 0);
        iui_rect_t row = iui_get_layout_rect(ctx);
        test_mouse_pos(ctx, row.x + 5.f, row.y + 5.f);
        g_text_log_count = 0;
        iui_tooltip(ctx, "Tip");
        shown = test_find_logged_text("Tip") != NULL;
        iui_end_window(ctx);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                            .state = &sheet});
        iui_end_frame(ctx);
    }
    ASSERT_FALSE(shown);

    free(buffer);
    PASS();
}

/* A banner always shows its message: with the clip stack full it is drawn
 * unclipped rather than dropped
 */
static void test_banner_message_with_full_clip_stack(void)
{
    TEST(banner_message_with_full_clip_stack);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    int pushed = 0;
    while (iui_push_clip_unbounded(ctx, (iui_rect_t) {0, 0, 400, 300}))
        pushed++;
    g_text_log_count = 0;
    iui_banner(ctx, &(iui_banner_options) {.message = "Offline"});
    bool drawn = test_find_logged_text("Offline") != NULL;
    while (pushed-- > 0)
        iui_pop_clip(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(drawn);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_LIST)
/* The lines of each list item type are drawn, top to bottom: headline only,
 * headline and supporting text, overline, headline and supporting text
 */
static void test_list_item_lines_drawn(void)
{
    TEST(list_item_lines_drawn);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    g_text_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 400, 0);
    iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_ONE_LINE,
                                                 .headline = "H1"});
    iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_TWO_LINE,
                                                 .headline = "H2",
                                                 .supporting = "S2"});
    iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_THREE_LINE,
                                                 .overline = "O3",
                                                 .headline = "H3",
                                                 .supporting = "S3"});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    const test_text_entry *h1 = test_find_logged_text("H1");
    const test_text_entry *h2 = test_find_logged_text("H2");
    const test_text_entry *s2 = test_find_logged_text("S2");
    const test_text_entry *o3 = test_find_logged_text("O3");
    const test_text_entry *h3 = test_find_logged_text("H3");
    const test_text_entry *s3 = test_find_logged_text("S3");
    ASSERT_TRUE(h1 && h2 && s2 && o3 && h3 && s3);
    ASSERT_TRUE(h1->y < h2->y && h2->y < s2->y);
    ASSERT_TRUE(s2->y < o3->y && o3->y < h3->y && h3->y < s3->y);

    free(buffer);
    PASS();
}
#endif

/* Each card style draws its own container: elevated the low surface with a
 * shadow under it, filled the highest surface, outlined the plain surface with
 * an outline
 */
static void card_style_frame(iui_context *ctx, iui_card_style_t style)
{
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_card_begin(ctx, 20, 40, 160, 90, style);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static void test_card_style_containers(void)
{
    TEST(card_style_containers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);
    uint32_t shadow = t->shadow & 0x00FFFFFFu;

    card_style_frame(ctx, IUI_CARD_ELEVATED);
    iui_rect_t card = test_last_box_of(t->surface_container_low);
    ASSERT_NEAR(card.width, 160.f, 0.001f);
    ASSERT_NEAR(card.height, 90.f, 0.001f);
    ASSERT_EQ(test_count_boxes_of(t->outline), 0);
    int shadows = 0, card_at = -1;
    for (int i = 0; i < g_box_log_count; i++) {
        if ((g_box_log[i].color & 0x00FFFFFFu) == shadow) {
            shadows++;
            ASSERT_TRUE(card_at < 0);
        } else if (g_box_log[i].color == t->surface_container_low) {
            card_at = i;
        }
    }
#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_TRUE(shadows > 0);
#else
    ASSERT_EQ(shadows, 0);
#endif

    card_style_frame(ctx, IUI_CARD_FILLED);
    card = test_last_box_of(t->surface_container_highest);
    ASSERT_NEAR(card.width, 160.f, 0.001f);
    ASSERT_NEAR(card.height, 90.f, 0.001f);
    ASSERT_EQ(test_count_boxes_of(t->surface_container_low), 0);
    ASSERT_EQ(test_count_boxes_of(t->outline), 0);
    for (int i = 0; i < g_box_log_count; i++)
        ASSERT_TRUE((g_box_log[i].color & 0x00FFFFFFu) != shadow);

    card_style_frame(ctx, IUI_CARD_OUTLINED);
    ASSERT_EQ(test_count_boxes_of(t->surface_container_low), 0);
    ASSERT_EQ(test_count_boxes_of(t->surface_container_highest), 0);
    ASSERT_TRUE(test_count_boxes_of(t->outline) > 0);

    free(buffer);
    PASS();
}

/* One frame of a banner with two actions; returns what iui_banner() reports */
static int banner_frame(iui_context *ctx)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    int r = iui_banner(ctx, &(iui_banner_options) {.message = "Offline",
                                                   .action1 = "Retry",
                                                   .action2 = "Dismiss"});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* The message of a banner is clipped to the room the actions leave: a second
 * action takes more of it
 */
static uint16_t banner_message_clip_right(iui_context *ctx, const char *action2)
{
    static char message[128];
    memset(message, 'm', 100); /* 800px at 8px per character */
    message[100] = '\0';
    g_text_clip[2] = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_banner(ctx,
               &(iui_banner_options) {
                   .message = message, .action1 = "Retry", .action2 = action2});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return g_text_clip[2];
}

static void test_banner_second_action_narrows_message(void)
{
    TEST(banner_second_action_narrows_message);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_capture_text_clip;
    g_text_clip_first = 'm';

    uint16_t one = banner_message_clip_right(ctx, NULL);
    uint16_t two = banner_message_clip_right(ctx, "Dismiss");
    ASSERT_TRUE(one > 0);
    ASSERT_TRUE(two > 0 && two < one);

    free(buffer);
    PASS();
}

/* A banner draws its message and both actions, and reports which action was
 * pressed: 1 for the first, 2 for the second, 0 for none
 */
static void test_banner_actions(void)
{
    TEST(banner_actions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    test_mouse_pos(ctx, 790.f, 590.f);
    g_text_log_count = 0;
    ASSERT_EQ(banner_frame(ctx), 0);
    const test_text_entry *retry = test_find_logged_text("Retry");
    const test_text_entry *dismiss = test_find_logged_text("Dismiss");
    ASSERT_NOT_NULL(test_find_logged_text("Offline"));
    ASSERT_NOT_NULL(retry);
    ASSERT_NOT_NULL(dismiss);
    ASSERT_TRUE(retry->x < dismiss->x);
    float rx = retry->x + mock_text_width("Retry", NULL) * 0.5f;
    float dx = dismiss->x + mock_text_width("Dismiss", NULL) * 0.5f;
    float y = retry->y + ctx->font_height * 0.5f;

    test_mouse_pos(ctx, rx, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_EQ(banner_frame(ctx), 0); /* an action fires on release */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(banner_frame(ctx), 1);

    test_mouse_pos(ctx, dx, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    ASSERT_EQ(banner_frame(ctx), 0);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(banner_frame(ctx), 2);

    free(buffer);
    PASS();
}

/* Tables size flex columns from the space fixed columns leave, place header and
 * cell text in their columns, format cells printf-style, stripe odd rows, and
 * move the layout below the table.
 */
static void test_table_layout(void)
{
    BEGIN_TEST_WINDOW(table_layout);
    ctx->renderer.draw_text = test_log_draw_text;
    g_text_log_count = 0;

    iui_rect_t row = iui_get_layout_rect(ctx);
    iui_table_state t;
    memset(&t, 0xff, sizeof(t));
    iui_layout_begin(ctx, &(iui_layout_opts_t) {
                              .kind = IUI_LAYOUT_TABLE,
                              .table = &t,
                              .cols = 3,
                              .widths = (const float[]) {-1.f, 100.f, -2.f},
                              .header = true});
    ASSERT_EQ(t.cols, 3);
    float flex = (row.width - 100.f) / 3.f;
    ASSERT_NEAR(t.widths[0], flex, 0.001f);
    ASSERT_NEAR(t.widths[1], 100.f, 0.001f);
    ASSERT_NEAR(t.widths[2], flex * 2.f, 0.001f);

    iui_layout_next(ctx, "Name");
    iui_layout_next(ctx, "Age");
    iui_layout_next(ctx, "Mail");
    for (int i = 0; i < 2; i++) {
        iui_layout_next(ctx, "row%d", i);
        iui_layout_next(ctx, "%d", 40 + i);
        reset_counters();
        iui_layout_next(ctx, "%s@x", i ? "b" : "a");

        /* Odd rows get a stripe behind each cell, and the last cell of a row
         * adds the divider below it
         */
        ASSERT_EQ(g_draw_box_calls, i + 1);
    }
    iui_layout_end(ctx);

    float pad = IUI_TABLE_CELL_PADDING;
    const test_text_entry *e = test_find_logged_text("Name");
    ASSERT_NOT_NULL(e);
    ASSERT_NEAR(e->x, row.x + pad, 0.001f);
    e = test_find_logged_text("Mail");
    ASSERT_NOT_NULL(e);
    ASSERT_NEAR(e->x, row.x + flex + 100.f + pad, 0.001f);
    e = test_find_logged_text("41");
    ASSERT_NOT_NULL(e);
    ASSERT_NEAR(e->x, row.x + flex + pad, 0.001f);
    float row1_y = row.y + IUI_TABLE_HEADER_HEIGHT + IUI_TABLE_ROW_HEIGHT;
    ASSERT_NEAR(e->y, row1_y + (IUI_TABLE_ROW_HEIGHT - ctx->font_height) * 0.5f,
                0.001f);
    ASSERT_NOT_NULL(test_find_logged_text("b@x"));
    ASSERT_NOT_NULL(test_find_logged_text("row0"));

    float end_y = row.y + IUI_TABLE_HEADER_HEIGHT + 2.f * IUI_TABLE_ROW_HEIGHT;
    ASSERT_NEAR(iui_get_layout_rect(ctx).y, end_y + ctx->padding, 0.001f);

    /* Zero widths share what fixed columns leave */
    ASSERT_TRUE(iui_layout_begin(
        ctx,
        &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                              .table = &t,
                              .cols = 3,
                              .widths = (const float[]) {0.f, 60.f, 0.f}}));
    ASSERT_NEAR(t.widths[0], (row.width - 60.f) * 0.5f, 0.001f);
    ASSERT_NEAR(t.widths[2], (row.width - 60.f) * 0.5f, 0.001f);

    /* A row left partly filled still takes its height at the end */
    float before_y = ctx->layout.y;
    iui_layout_next(ctx, "lone");
    iui_layout_end(ctx);
    ASSERT_NEAR(ctx->layout.y, before_y + IUI_TABLE_ROW_HEIGHT + ctx->padding,
                0.001f);

    /* Invalid arguments open nothing, so there is nothing to end */
    int bad_cols[] = {0, -1, IUI_MAX_TABLE_COLS + 1};
    for (int i = 0; i < 3; i++)
        ASSERT_FALSE(iui_layout_begin(
            ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                       .table = &t,
                                       .cols = bad_cols[i],
                                       .widths = (const float[]) {1.f}}));
    ASSERT_FALSE(iui_layout_begin(
        ctx,
        &(iui_layout_opts_t) {
            .kind = IUI_LAYOUT_TABLE, .table = &t, .cols = 2, .widths = NULL}));
    ASSERT_FALSE(iui_layout_begin(
        ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                   .table = NULL,
                                   .cols = 2,
                                   .widths = (const float[]) {1.f, 1.f}}));
    reset_counters();
    iui_layout_next(ctx, "H");
    ASSERT_EQ(g_draw_box_calls, 0);
    ASSERT_EQ(g_draw_text_calls, 0);
    float y = ctx->layout.y;
    iui_layout_end(ctx);
    ASSERT_NEAR(ctx->layout.y, y, 0.001f);

    END_TEST_WINDOW();
}

#if defined(CONFIG_MODULE_LIST)
/* The list divider is a 1px outline_variant line inset 16dp from the left that
 * moves the layout down by 1px.
 */
static void test_list_divider(void)
{
    BEGIN_TEST_WINDOW(list_divider);

    iui_rect_t row = iui_get_layout_rect(ctx);
    reset_counters();
    iui_list_divider(ctx);
    ASSERT_EQ(g_draw_box_calls, 1);
    ASSERT_EQ(g_last_box_color, ctx->colors.outline_variant);
    ASSERT_NEAR(g_last_box_x, row.x + IUI_LIST_DIVIDER_INSET, 0.001f);
    ASSERT_NEAR(g_last_box_y, row.y, 0.001f);
    ASSERT_NEAR(g_last_box_w, row.width - IUI_LIST_DIVIDER_INSET, 0.001f);
    ASSERT_NEAR(g_last_box_h, 1.f, 0.001f);
    ASSERT_NEAR(iui_get_layout_rect(ctx).y, row.y + 1.f, 0.001f);

    iui_end_window(ctx);
    reset_counters();
    iui_list_divider(ctx);
    iui_list_divider(NULL);
    ASSERT_EQ(g_draw_box_calls, 0);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    END_TEST_WINDOW();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
/* Boxes drawn by one frame of a text field with @opts, the mouse away */
static void textfield_frame(iui_context *ctx, const iui_textfield_options *opts)
{
    static char text[16] = "abc";
    static iui_edit_state edit;
    test_mouse_pos(ctx, 790.f, 590.f);
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_textfield(ctx, text, sizeof(text), &edit, opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* A filled field is a container over a bottom indicator line; an outlined one
 * an outline box with the surface drawn just inside it, and neither container
 */
static void test_textfield_style_containers(void)
{
    TEST(textfield_style_containers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    textfield_frame(ctx,
                    &(iui_textfield_options) {.style = IUI_TEXTFIELD_FILLED});
    ASSERT_EQ(test_count_boxes_of(t->surface_container), 1);
    ASSERT_EQ(test_count_boxes_of(t->outline), 1); /* the indicator line */
    iui_rect_t line = test_last_box_of(t->outline);
    ASSERT_NEAR(line.height, 1.f, 0.001f);

    textfield_frame(ctx,
                    &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED});
    ASSERT_EQ(test_count_boxes_of(t->surface_container), 0);
    int variant_boxes =
        test_count_boxes_of(t->outline_variant); /* the window's own */
    iui_rect_t border = test_last_box_of(t->outline);
    ASSERT_TRUE(border.height > 1.f);
    /* The fill after the outline box sits one dp inside it */
    iui_rect_t inner = g_box_log[g_box_log_count - 1].rect;
    ASSERT_EQ(g_box_log[g_box_log_count - 1].color, t->surface_container_high);
    ASSERT_NEAR(inner.x, border.x + 1.f, 0.001f);
    ASSERT_NEAR(inner.width, border.width - 2.f, 0.001f);

    /* A disabled field takes the variant outline color */
    textfield_frame(ctx,
                    &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED,
                                              .disabled = true});
    ASSERT_EQ(test_count_boxes_of(t->outline), 0);
    ASSERT_EQ(test_count_boxes_of(t->outline_variant), variant_boxes + 1);

    free(buffer);
    PASS();
}

/* A press on a leading or trailing icon reports that icon and nothing else; a
 * press in the middle of the field reports neither
 */
static void test_textfield_icon_clicks(void)
{
    TEST(textfield_icon_clicks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static char text[16] = "abc";
    static iui_edit_state edit;
    const iui_textfield_options opts = {
        .style = IUI_TEXTFIELD_OUTLINED,
        .leading_icon = IUI_TEXTFIELD_ICON_SEARCH,
        .trailing_icon = IUI_TEXTFIELD_ICON_CLEAR,
    };
    /* left, right, middle of the field, each nudged onto the icon */
    const float at[] = {0.f, 1.f, .5f}, nudge[] = {10.f, -10.f, 0.f};
    for (int i = 0; i < 3; i++) {
        test_mouse_pos(ctx, 790.f, 590.f);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        iui_rect_t field = iui_get_layout_rect(ctx);
        iui_end_window(ctx);
        iui_end_frame(ctx);

        float x = field.x + at[i] * field.width + nudge[i];
        test_mouse_pos(ctx, x, field.y + 28.f);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        iui_textfield(ctx, text, sizeof(text), &edit, &opts);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        ASSERT_EQ(edit.leading_icon_clicked, i == 0);
        ASSERT_EQ(edit.trailing_icon_clicked, i == 1);
    }

    free(buffer);
    PASS();
}

/* One frame of a text field in a 400px window; @rect gets the field */
static iui_value_result value_field_frame(iui_context *ctx,
                                          char *text,
                                          size_t size,
                                          iui_edit_state *edit,
                                          const iui_textfield_options *opts,
                                          iui_rect_t *rect)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    if (rect)
        *rect = iui_get_layout_rect(ctx);
    iui_value_result r = iui_textfield(ctx, text, size, edit, opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* A text field reports a press into it as activated, an edit as changed and
 * Enter as committed (and activated); an icon press, a disabled or read-only
 * field commit nothing
 */
static void test_textfield_value_result(void)
{
    TEST(textfield_value_result);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    char text[16] = "abc";
    iui_edit_state edit = {0};
    iui_textfield_options opts = {.trailing_icon = IUI_TEXTFIELD_ICON_CLEAR};
    iui_rect_t field;
    iui_value_result r =
        value_field_frame(ctx, text, sizeof(text), &edit, &opts, &field);
    ASSERT_FALSE(r.activated || r.changed || r.committed);

    /* A press on the trailing icon is an icon click, not an activation */
    press_at(ctx, field.x + field.width - 10.f, field.y + 28.f);
    r = value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_TRUE(edit.trailing_icon_clicked);
    ASSERT_FALSE(r.activated || r.changed || r.committed);
    release_away(ctx);
    value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_FALSE(edit.trailing_icon_clicked);

    /* A press in the text gives the field focus and activates it */
    press_at(ctx, field.x + field.width * 0.5f, field.y + 28.f);
    r = value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_TRUE(r.activated);
    ASSERT_FALSE(r.changed || r.committed);
    release_away(ctx);
    value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);

    /* A typed character changes the text and nothing else */
    test_char(ctx, 'd');
    r = value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_TRUE(r.changed);
    ASSERT_FALSE(r.activated || r.committed);
    ASSERT_STR_EQ(text, "abcd");

    /* Enter commits without a change */
    test_key(ctx, IUI_KEY_ENTER);
    r = value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_TRUE(r.committed && r.activated);
    ASSERT_FALSE(r.changed);

    /* A read-only field activates on a press but never commits or changes */
    opts.read_only = true;
    test_key(ctx, IUI_KEY_ENTER);
    r = value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_FALSE(r.committed || r.changed);

    /* A disabled field reports nothing, whatever is pressed */
    opts.read_only = false;
    opts.disabled = true;
    press_at(ctx, field.x + field.width * 0.5f, field.y + 28.f);
    test_key(ctx, IUI_KEY_ENTER);
    r = value_field_frame(ctx, text, sizeof(text), &edit, &opts, NULL);
    ASSERT_FALSE(r.activated || r.changed || r.committed);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_NAVIGATION)
/* Tabs: a press on another tab chooses it (activated, changed, committed
 * together); a press on the chosen one only activates; an index outside the
 * tabs is brought onto them and reported as changed
 */
static void test_tabs_value_result(void)
{
    TEST(tabs_value_result);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static const char *labels[] = {"One", "Two", "Three"};
    int selected = 0;
    iui_rect_t row;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    row = iui_get_layout_rect(ctx);
    iui_value_result r =
        iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_PRIMARY);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_FALSE(r.activated || r.changed || r.committed);

    float tab_w = row.width / 3.f, y = row.y + IUI_TAB_HEIGHT * 0.5f;
    for (int pass = 0; pass < 2; pass++) {
        press_at(ctx, row.x + tab_w * 1.5f, y);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        r = iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_PRIMARY);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        ASSERT_EQ(selected, 1);
        ASSERT_TRUE(r.activated);
        ASSERT_EQ(r.changed, pass == 0);
        ASSERT_EQ(r.committed, pass == 0);
        release_away(ctx);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_PRIMARY);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }

    selected = 7;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    r = iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_PRIMARY);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(selected, 2);
    ASSERT_TRUE(r.changed);
    ASSERT_FALSE(r.activated || r.committed);

    /* Without a selection to write to, nothing is drawn or reported */
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    r = iui_tabs(ctx, NULL, 3, labels, NULL, IUI_TAB_PRIMARY);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_FALSE(r.activated || r.changed || r.committed);

    free(buffer);
    PASS();
}
#endif

/* Determinate indicators fill in proportion to the value: the linear bar's
 * width and the circular arc's sweep
 */
static float g_arc_sweep;
static void capture_sweep(float cx,
                          float cy,
                          float radius,
                          float start,
                          float end,
                          float width,
                          uint32_t color,
                          void *user)
{
    (void) cx, (void) cy, (void) radius, (void) width, (void) color,
        (void) user;
    g_arc_sweep = end - start;
}

static void test_progress_determinate_fill(void)
{
    TEST(progress_determinate_fill);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    ctx->renderer.draw_arc = capture_sweep;
    const iui_theme_t *t = iui_get_theme(ctx);

    const float values[] = {25.f, 60.f, 100.f};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        g_box_log_count = 0;
        g_arc_sweep = 0.f;
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        float track = ctx->layout.width;
        iui_progress_linear(ctx, values[i], 100.f, false);
        iui_progress_circular(ctx, values[i], 100.f, 48.f, false);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        ASSERT_EQ(test_count_boxes_of(t->primary), 1);
        ASSERT_NEAR(test_last_box_of(t->primary).width,
                    track * values[i] / 100.f, 0.5f);
        ASSERT_NEAR(g_arc_sweep, values[i] / 100.f * 2.f * IUI_PI, 1e-3);
    }

    /* Nothing is filled at zero: a track and no primary bar or arc */
    g_box_log_count = 0;
    g_arc_sweep = 0.f;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_progress_linear(ctx, 0.f, 100.f, false);
    iui_progress_circular(ctx, 0.f, 100.f, 48.f, false);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(test_count_boxes_of(t->primary), 0);
    ASSERT_TRUE(test_count_boxes_of(t->surface_container) >= 1);
    ASSERT_NEAR(g_arc_sweep, 0.f, 1e-6);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_LIST)
/* A plain divider spans the layout and a list divider starts the list inset in;
 * both are one dp of the variant outline color
 */
static void test_divider_full_width_and_inset(void)
{
    TEST(divider_full_width_and_inset);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    iui_rect_t row = iui_get_layout_rect(ctx);
    iui_divider(ctx);
    iui_list_divider(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    iui_rect_t full = {0}, inset = {0};
    int seen = 0;
    for (int i = 0; i < g_box_log_count; i++) {
        /* The window's own border shares the color; a divider is one dp high */
        if (g_box_log[i].color != t->outline_variant ||
            g_box_log[i].rect.height != 1.f)
            continue;
        if (seen++ == 0)
            full = g_box_log[i].rect;
        else
            inset = g_box_log[i].rect;
    }
    ASSERT_EQ(seen, 2);
    ASSERT_NEAR(full.x, row.x, 0.001f);
    ASSERT_NEAR(full.width, row.width, 0.001f);
    ASSERT_NEAR(full.height, 1.f, 0.001f);
    ASSERT_NEAR(inset.x, row.x + 16.f, 0.001f); /* the 16dp of the spec */
    ASSERT_NEAR(inset.width, row.width - 16.f, 0.001f);
    ASSERT_NEAR(inset.height, 1.f, 0.001f);

    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_INPUT)
/* One frame with a checkbox and two radio buttons laid out one above the other;
 * @rows receives the three layout rows
 */
static void selection_frame(iui_context *ctx,
                            iui_checkbox_state_t *checked,
                            int *choice,
                            iui_value_result res[3],
                            iui_rect_t rows[3])
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    rows[0] = iui_get_layout_rect(ctx);
    res[0] = iui_checkbox(ctx, "Check", checked);
    rows[1] = iui_get_layout_rect(ctx);
    res[1] = iui_radio(ctx, "A", choice, 0);
    rows[2] = iui_get_layout_rect(ctx);
    res[2] = iui_radio(ctx, "B", choice, 1);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Press the middle of row @i of the next selection frame */
static void press_row(iui_context *ctx, const iui_rect_t rows[3], int i)
{
    test_mouse_pos(ctx, rows[i].x + 10.f, rows[i].y + rows[i].height * 0.5f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
}

/* A checkbox flips on each click, reporting the change, and draws the primary
 * color only when checked; a radio button chooses its value, and pressing the
 * chosen one activates without changing anything.
 */
static void test_checkbox_and_radio_states(void)
{
    TEST(checkbox_and_radio_states);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    iui_checkbox_state_t checked = IUI_CHECKBOX_UNCHECKED;
    int choice = 0;
    iui_value_result res[3];
    iui_rect_t rows[3];
    test_mouse_pos(ctx, 790.f, 590.f);
    g_box_log_count = 0;
    selection_frame(ctx, &checked, &choice, res, rows);
    ASSERT_EQ(checked, IUI_CHECKBOX_UNCHECKED);
    ASSERT_EQ(choice, 0);

    /* Only the chosen radio button is primary: the box is unchecked */
    ASSERT_EQ(test_count_boxes_of(t->primary), 1);

    press_row(ctx, rows, 0);
    selection_frame(ctx, &checked, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(checked, IUI_CHECKBOX_CHECKED);
    ASSERT_TRUE(res[0].changed && res[0].committed && res[0].activated);
    test_mouse_pos(ctx, 790.f, 590.f);
    g_box_log_count = 0;
    selection_frame(ctx, &checked, &choice, res, rows);
    /* The checked box and the chosen radio button */
    ASSERT_EQ(test_count_boxes_of(t->primary), 2);

    press_row(ctx, rows, 0);
    selection_frame(ctx, &checked, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(checked, IUI_CHECKBOX_UNCHECKED);
    ASSERT_TRUE(res[0].changed);

    press_row(ctx, rows, 2);
    selection_frame(ctx, &checked, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(choice, 1);
    ASSERT_TRUE(res[2].changed && res[2].committed);
    ASSERT_FALSE(res[1].changed);

    press_row(ctx, rows, 2);
    selection_frame(ctx, &checked, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(choice, 1);
    ASSERT_TRUE(res[2].activated);
    ASSERT_FALSE(res[2].changed);

    press_row(ctx, rows, 1);
    selection_frame(ctx, &checked, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(choice, 0);

    free(buffer);
    PASS();
}

/* A mixed checkbox is drawn filled with a dash whatever else; a click checks it
 * and reports the change, and the two other states still toggle
 */
static void test_checkbox_mixed(void)
{
    TEST(checkbox_mixed);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);
    int choice = 5; /* neither radio button is chosen */
    iui_value_result res[3];
    iui_rect_t rows[3];

    iui_checkbox_state_t state = IUI_CHECKBOX_MIXED;
    g_box_log_count = 0;
    selection_frame(ctx, &state, &choice, res, rows);
    ASSERT_EQ(state, IUI_CHECKBOX_MIXED);
    ASSERT_FALSE(res[0].changed);
    /* The primary box, and the dash: a 2dp bar in on_primary, no square */
    ASSERT_EQ(test_count_boxes_of(t->primary), 1);
    int dash = 0;
    for (int i = 0; i < g_box_log_count; i++) {
        iui_rect_t r = g_box_log[i].rect;
        if (g_box_log[i].color != t->on_primary)
            continue;
        dash++;
        ASSERT_NEAR(r.height, IUI_SELECTION_OUTLINE_WIDTH, 0.001f);
        ASSERT_NEAR(r.y, rows[0].y + (48.f - r.height) * 0.5f, 0.001f);
        ASSERT_TRUE(r.width > r.height);
    }
    ASSERT_EQ(dash, 1);

    /* A click checks it, and the next unchecks it */
    press_row(ctx, rows, 0);
    selection_frame(ctx, &state, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(state, IUI_CHECKBOX_CHECKED);
    ASSERT_TRUE(res[0].changed && res[0].committed && res[0].activated);
    press_row(ctx, rows, 0);
    selection_frame(ctx, &state, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(state, IUI_CHECKBOX_UNCHECKED);

    /* An out-of-range value draws and toggles as unchecked */
    state = (iui_checkbox_state_t) 7;
    press_row(ctx, rows, 0);
    selection_frame(ctx, &state, &choice, res, rows);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    ASSERT_EQ(state, IUI_CHECKBOX_CHECKED);

    free(buffer);
    PASS();
}

/* A checkbox and a radio button are a 48dp row with the 18dp and 20dp controls
 * of the spec centered in it, and an unchecked box or unchosen circle is an
 * outline, not a faint fill.
 */
static void test_selection_touch_target_and_outline(void)
{
    TEST(selection_touch_target_and_outline);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    iui_checkbox_state_t checked = IUI_CHECKBOX_UNCHECKED;
    int choice = 5; /* neither radio button is chosen */
    iui_value_result res[3];
    iui_rect_t rows[3];
    g_box_log_count = 0;
    selection_frame(ctx, &checked, &choice, res, rows);

    /* Rows follow each other 48dp apart: the layout row is the touch target */
    ASSERT_NEAR(rows[1].y - rows[0].y, 48.f, 0.001f);
    ASSERT_NEAR(rows[2].y - rows[1].y, 48.f, 0.001f);
    ASSERT_EQ(iui_md3_get_violations(ctx), 0);
    ASSERT_EQ(iui_md3_get_tracked_count(ctx), 3);
    for (int i = 0; i < 3; i++)
        ASSERT_NEAR(iui_md3_get_tracked(ctx, i)->bounds.height, 48.f, 0.001f);

    /* The controls are centered in their rows at the spec sizes */
    bool box = false, circle = false;
    for (int i = 0; i < g_box_log_count; i++) {
        iui_rect_t r = g_box_log[i].rect;
        if (g_box_log[i].color != t->on_surface_variant)
            continue;
        if (r.width == IUI_CHECKBOX_SIZE && r.height == IUI_CHECKBOX_SIZE) {
            box = true;
            ASSERT_NEAR(r.y, rows[0].y + (48.f - IUI_CHECKBOX_SIZE) * 0.5f,
                        0.001f);
        }
        if (r.width == IUI_RADIO_SIZE && r.height == IUI_RADIO_SIZE)
            circle = true;
    }
    /* Outline-colored shapes: one box and two circles */
    ASSERT_TRUE(box);
    ASSERT_TRUE(circle);
    ASSERT_EQ(test_count_boxes_of(t->on_surface_variant), 3);

    /* Checked and chosen controls have no outline */
    checked = IUI_CHECKBOX_CHECKED;
    choice = 0;
    g_box_log_count = 0;
    selection_frame(ctx, &checked, &choice, res, rows);
    ASSERT_EQ(test_count_boxes_of(t->on_surface_variant), 1);

    free(buffer);
    PASS();
}
#endif

/* Test Suite Runner */

void run_new_component_tests(void)
{
    SECTION_BEGIN("New Component Extensions");
#if defined(CONFIG_MODULE_INPUT)
    test_textfield_variants();
    test_textfield_supporting_text();
    test_switch_component();
#endif
    test_card_components();
    test_progress_indicators();
    test_progress_indeterminate_clock();
    test_progress_circular_tiny();
#if defined(CONFIG_MODULE_BASIC)
    test_button_styled_variants();
#endif
#if defined(CONFIG_MODULE_ACTION) && defined(CONFIG_MODULE_BASIC)
    test_outlined_buttons_round_corners();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_button_style_containers();
    test_button_elevated_shadow();
#endif
    test_typography_scale();
    test_shape_tokens();
    test_typography_scale_values();
#if defined(CONFIG_MODULE_ACTION)
    test_fab_sizes_and_clicks();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_segmented_touch_target();
    test_segmented_labels_centered();
#endif
#if defined(CONFIG_MODULE_NAVIGATION)
    test_tab_functions();
#endif
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_functions();
    test_search_bar_clear_blocked_by_modal();
    test_search_keyboard_blocked_by_modal();
    test_search_bar_unterminated_buffer();
#endif
#if defined(CONFIG_MODULE_PICKER)
    test_date_time_picker_functions();
    test_time_picker_24h_keeps_half_day();
#endif
#if defined(CONFIG_MODULE_LIST)
    test_disabled_items_have_no_state_layer();
#endif
#if defined(CONFIG_MODULE_ACTION)
    test_icon_button_plain_container_colors();
    test_icon_button_styles_and_toggle();
#endif
#if defined(CONFIG_MODULE_NAVIGATION)
    test_tabs_with_icons_click();
    test_tabs_squeeze_into_container();
    test_tab_indicator_styles();
#endif
#if defined(CONFIG_MODULE_SEARCH)
    test_search_bar_type_submit_clear();
#endif
#if defined(CONFIG_MODULE_LIST)
    test_list_item_heights_clicks_controls();
#endif
#if defined(CONFIG_MODULE_NAVIGATION)
    test_top_app_bar_layout_and_clicks();
    test_top_app_bar_shadow_under_bar();
    test_top_app_bar_ignores_drag_onto_icon();
    test_bottom_app_bar_actions_and_fab();
#endif
    test_badges();
    test_plain_tooltip();
    test_tooltip_hidden_under_sheet();
    test_banner_message_with_full_clip_stack();
    test_banner_actions();
    test_banner_second_action_narrows_message();
    test_card_style_containers();
#if defined(CONFIG_MODULE_LIST)
    test_list_item_lines_drawn();
#endif
    test_table_layout();
#if defined(CONFIG_MODULE_LIST)
    test_list_divider();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_textfield_style_containers();
    test_textfield_icon_clicks();
    test_textfield_value_result();
#endif
#if defined(CONFIG_MODULE_NAVIGATION)
    test_tabs_value_result();
#endif
    test_progress_determinate_fill();
#if defined(CONFIG_MODULE_LIST)
    test_divider_full_width_and_inset();
#endif
#if defined(CONFIG_MODULE_INPUT)
    test_checkbox_and_radio_states();
    test_selection_touch_target_and_outline();
    test_checkbox_mixed();
#endif
    SECTION_END();
}
