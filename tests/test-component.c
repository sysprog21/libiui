/*
 * MD3 Component Extensions Tests
 *
 * Tests for textfield variants, switch, card, progress, button styled,
 * typography scale, and shape tokens.
 */

#include "common.h"

/* TextField Variants Tests */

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

/* Switch Component Tests */

static void test_switch_component(void)
{
    TEST(switch_component);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static bool switch1 = false;
    static bool switch2 = true;

    iui_switch(ctx, "Switch with icons", &switch1, "Y", "N");
    iui_switch(ctx, "Simple switch", &switch2, NULL, NULL);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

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
    int selected = iui_tabs(ctx, 0, 3, labels, NULL, IUI_TAB_PRIMARY);
    ASSERT_EQ(selected, 0);

    /* Test tabs with icons */
    selected = iui_tabs(ctx, 0, 3, labels, icons, IUI_TAB_PRIMARY);
    ASSERT_EQ(selected, 0);

    /* Test secondary tabs */
    selected = iui_tabs(ctx, 0, 3, labels, NULL, IUI_TAB_SECONDARY);
    ASSERT_EQ(selected, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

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
    bool submitted =
        iui_search_bar(ctx, search_buffer, sizeof(search_buffer), &cursor,
                       &(iui_search_bar_options) {.placeholder = "Search..."})
            .submitted;
    ASSERT_FALSE(submitted);

    /* Test extended search bar */
    iui_search_bar_result result =
        iui_search_bar(ctx, search_buffer, sizeof(search_buffer), &cursor,
                       &(iui_search_bar_options) {.placeholder = "Search",
                                                  .leading_icon = "search",
                                                  .trailing_icon = "clear"});
    ASSERT_FALSE(result.value_changed);
    ASSERT_FALSE(result.submitted);
    ASSERT_FALSE(result.cleared);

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
    iui_search_bar_result r =
        iui_search_bar(ctx, text, sizeof(text), &cursor, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(r.cleared);
    ASSERT_STR_EQ(text, "query");

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    free(buffer);
    PASS();
}

/* One frame with a search bar under an optional user modal drawn before it,
 * typing @ch. Reports whether the bar left the character for others.
 */
static iui_search_bar_result search_bar_type_frame(iui_context *ctx,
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
    iui_search_bar_result r = iui_search_bar(ctx, text, size, cursor, NULL);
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
        iui_search_bar_result r = search_bar_type_frame(
            ctx, text, sizeof(text), &cursor, true, 'x', &left);
        ASSERT_FALSE(r.value_changed);
        ASSERT_TRUE(left);
        ASSERT_STR_EQ(text, "query");
    }

    /* Once it closes, the bar still has focus and edits again */
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    iui_search_bar_result r = search_bar_type_frame(ctx, text, sizeof(text),
                                                    &cursor, false, 'y', &left);
    ASSERT_TRUE(r.value_changed);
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
    iui_search_bar_result r = iui_search_bar(ctx, storage, 4, &cursor, NULL);
    bool advanced = ctx->layout.y != y;
    iui_end_window(ctx);
    iui_end_frame(ctx);

    ASSERT_FALSE(r.value_changed);
    ASSERT_FALSE(advanced);
    ASSERT_NULL(test_find_logged_text("abcdX"));
    ASSERT_EQ(storage[4], 'X');

    free(buffer);
    PASS();
}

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
    selected = iui_tabs(ctx, selected, 5, labels, NULL, IUI_TAB_PRIMARY);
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
        selected = iui_tabs(ctx, selected, 3, labels, icons, IUI_TAB_PRIMARY);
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

/* One frame with a search bar */
static iui_search_bar_result search_frame(iui_context *ctx,
                                          char *text,
                                          size_t size,
                                          size_t *cursor,
                                          iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_search_bar_result r = iui_search_bar(ctx, text, size, cursor, NULL);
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
    iui_search_bar_result r =
        search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_FALSE(r.value_changed);
    ASSERT_STR_EQ(text, "");

    /* Click the middle of the bar to focus it, then type */
    press_at(ctx, bar.x + bar.width * 0.5f,
             bar.y + IUI_SEARCH_BAR_HEIGHT * 0.5f);
    search_frame(ctx, text, sizeof(text), &cursor, NULL);
    release_away(ctx);
    test_char(ctx, 'h');
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_TRUE(r.value_changed);
    test_char(ctx, 'i');
    search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_STR_EQ(text, "hi");
    ASSERT_EQ(cursor, 2);

    /* Enter submits without changing the text */
    test_key(ctx, IUI_KEY_ENTER);
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    ASSERT_TRUE(r.submitted);
    ASSERT_FALSE(r.cleared);
    ASSERT_STR_EQ(text, "hi");

    /* The clear icon at the trailing edge empties the buffer */
    press_at(ctx,
             bar.x + bar.width - IUI_SEARCH_BAR_PADDING_H -
                 IUI_SEARCH_BAR_ICON_SIZE * 0.5f,
             bar.y + IUI_SEARCH_BAR_HEIGHT * 0.5f);
    r = search_frame(ctx, text, sizeof(text), &cursor, NULL);
    release_away(ctx);
    ASSERT_TRUE(r.cleared);
    ASSERT_STR_EQ(text, "");
    ASSERT_EQ(cursor, 0);

    free(buffer);
    PASS();
}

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
    iui_tabs(ctx, 1, 3, labels, NULL, style);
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

/* App bars, badges, tooltips, tables and list dividers */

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

/* Test Suite Runner */

void run_new_component_tests(void)
{
    SECTION_BEGIN("New Component Extensions");
    test_textfield_variants();
    test_switch_component();
    test_card_components();
    test_progress_indicators();
    test_progress_indeterminate_clock();
    test_progress_circular_tiny();
    test_button_styled_variants();
    test_outlined_buttons_round_corners();
    test_typography_scale();
    test_shape_tokens();
    test_typography_scale_values();
    test_fab_sizes_and_clicks();
    test_segmented_touch_target();
    test_tab_functions();
    test_search_bar_functions();
    test_search_bar_clear_blocked_by_modal();
    test_search_keyboard_blocked_by_modal();
    test_search_bar_unterminated_buffer();
    test_date_time_picker_functions();
    test_time_picker_24h_keeps_half_day();
    test_disabled_items_have_no_state_layer();
    test_icon_button_plain_container_colors();
    test_icon_button_styles_and_toggle();
    test_tabs_with_icons_click();
    test_tabs_squeeze_into_container();
    test_tab_indicator_styles();
    test_search_bar_type_submit_clear();
    test_list_item_heights_clicks_controls();
    test_top_app_bar_layout_and_clicks();
    test_top_app_bar_shadow_under_bar();
    test_top_app_bar_ignores_drag_onto_icon();
    test_bottom_app_bar_actions_and_fab();
    test_badges();
    test_plain_tooltip();
    test_tooltip_hidden_under_sheet();
    test_banner_message_with_full_clip_stack();
    test_table_layout();
    test_list_divider();
    SECTION_END();
}
