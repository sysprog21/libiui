/*
 * Slider Tests
 *
 * Rendering with options, value clamping and quantization, and mouse
 * interaction (thumb drag, track click).
 */

#include "common.h"

static void test_slider_basic(void)
{
    TEST(slider_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    float value = 50.f;
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, NULL);
    ASSERT_NEAR(value, 50.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Track geometry of a NULL-options slider laid out in @row, mirroring
 * slider_track_rect() in basic.c: 5% margin on each side, vertically centered.
 */
static float slider_track_x(iui_rect_t row, float fraction)
{
    float margin = row.width * 0.05f;
    return row.x + margin + fraction * (row.width - 2.f * margin);
}

static float slider_track_y(iui_rect_t row)
{
    return row.y + row.height * 0.5f;
}

/* One frame with a single slider at @value; the window body is drawn first */
static void styled_slider_frame(iui_context *ctx,
                                float value,
                                const iui_slider_options *opts)
{
    g_box_log_count = 0;
    g_text_log_count = 0;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* The caller's track and handle colors are what get drawn, and the theme's when
 * the options leave them at zero
 */
static void test_slider_custom_colors(void)
{
    TEST(slider_custom_colors);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    styled_slider_frame(ctx, 25.f, NULL);
    ASSERT_TRUE(test_count_boxes_of(t->primary) >=
                2); /* active track and handle */
    ASSERT_TRUE(test_count_boxes_of(t->surface_container_highest) >= 1);

    iui_slider_options opts = {
        .active_track_color = 0xFFFF0000,
        .inactive_track_color = 0xFF808080,
        .handle_color = 0xFF00FF00,
    };
    styled_slider_frame(ctx, 25.f, &opts);
    ASSERT_TRUE(test_count_boxes_of(opts.active_track_color) >= 1);
    ASSERT_TRUE(test_count_boxes_of(opts.inactive_track_color) >= 1);
    ASSERT_TRUE(test_count_boxes_of(opts.handle_color) >= 1);
    ASSERT_EQ(test_count_boxes_of(t->primary), 0);

    free(buffer);
    PASS();
}

/* The start and end texts are drawn, and only when given */
static void test_slider_labels(void)
{
    TEST(slider_labels);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_slider_options opts = {.start_text = "Min", .end_text = "Max"};
    styled_slider_frame(ctx, 50.f, &opts);
    const test_text_entry *lo = test_find_logged_text("Min");
    const test_text_entry *hi = test_find_logged_text("Max");
    ASSERT_NOT_NULL(lo);
    ASSERT_NOT_NULL(hi);
    ASSERT_TRUE(lo->x < hi->x); /* start at the left, end at the right */

    styled_slider_frame(ctx, 50.f, NULL);
    ASSERT_NULL(test_find_logged_text("Min"));
    ASSERT_NULL(test_find_logged_text("Max"));

    free(buffer);
    PASS();
}

/* The value bubble shows the formatted value while the thumb is held, and not
 * at rest or without the option
 */
static void test_slider_value_indicator(void)
{
    TEST(slider_value_indicator);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;
    ctx->renderer.draw_box = test_log_draw_box;

    iui_slider_options opts = {
        .show_value_indicator = true,
        .value_format = "%.1f%%",
    };
    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    float value = 75.f;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    row = iui_get_layout_rect(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    styled_slider_frame(ctx, value, &opts);
    ASSERT_NULL(test_find_logged_text("75.0%"));

    /* Hold the thumb: the bubble appears over it */
    test_mouse_pos(ctx, slider_track_x(row, 0.75f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    styled_slider_frame(ctx, value, &opts);
    const test_text_entry *bubble = test_find_logged_text("75.0%");
    ASSERT_NOT_NULL(bubble);
    ASSERT_TRUE(bubble->y < slider_track_y(row));

    /* The same drag without the option draws no bubble */
    styled_slider_frame(ctx, value, NULL);
    ASSERT_NULL(test_find_logged_text("75.0%"));
    ASSERT_NULL(test_find_logged_text("75"));

    free(buffer);
    PASS();
}

/* Boxes of the tick size drawn by the last frame, in @dots of @cap */
static int count_ticks(iui_rect_t *dots, int cap)
{
    int n = 0;
    for (int i = 0; i < g_box_log_count; i++)
        if (g_box_log[i].rect.width == IUI_SLIDER_TICK_SIZE &&
            g_box_log[i].rect.height == IUI_SLIDER_TICK_SIZE && n < cap)
            dots[n++] = g_box_log[i].rect;
    return n;
}

/* One frame of a slider, or of a range slider when @range, logging boxes;
 * returns the tick dots drawn
 */
static int ticks_frame(iui_context *ctx,
                       float *value,
                       float step,
                       const iui_slider_options *opts,
                       bool range,
                       iui_rect_t *dots)
{
    iui_range_slider_state rs = {.value_low = 25.f, .value_high = 75.f};
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (range)
        iui_range_slider(ctx, &rs, 0.f, 100.f, step, opts);
    else
        iui_slider(ctx, value, 0.f, 100.f, step, opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return count_ticks(dots, 16);
}

static void test_slider_ticks(void)
{
    TEST(slider_ticks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    iui_rect_t dots[16];
    iui_slider_options ticks = {.show_ticks = true};
    iui_slider_options off = {.show_ticks = true, .disabled = true};
    float value = 50.f;

    /* A dot per step; too dense, continuous and unasked: none */
    ASSERT_EQ(ticks_frame(ctx, &value, 25.f, &ticks, false, dots), 5);
    ASSERT_EQ(ticks_frame(ctx, &value, 1.f, &ticks, false, dots), 0);
    ASSERT_EQ(ticks_frame(ctx, &value, 0.f, &ticks, false, dots), 0);
    ASSERT_EQ(ticks_frame(ctx, &value, 25.f, NULL, false, dots), 0);

    /* A disabled slider keeps its dots, dimmed */
    ASSERT_EQ(ticks_frame(ctx, &value, 25.f, &off, false, dots), 5);
    for (int i = 0; i < g_box_log_count; i++)
        if (g_box_log[i].rect.width == IUI_SLIDER_TICK_SIZE &&
            g_box_log[i].rect.height == IUI_SLIDER_TICK_SIZE)
            ASSERT_TRUE((g_box_log[i].color >> 24) < 0xFFu);

    /* The end of the track is marked when the last step stops short of it: the
     * steps 0, 30, 60 and 90 of 0..100 and a dot at 100, closer to the last
     */
    ASSERT_EQ(ticks_frame(ctx, &value, 30.f, &ticks, false, dots), 5);
    ASSERT_TRUE(dots[4].x - dots[3].x < dots[3].x - dots[2].x - 1.f);
    ASSERT_TRUE(dots[4].x > dots[3].x + IUI_SLIDER_TICK_SIZE);

    /* A last step a hair short of the end gives way to the end's dot */
    ASSERT_EQ(ticks_frame(ctx, &value, 33.f, &ticks, false, dots), 4);

    /* The dots are evenly spaced at one height; those up to the thumb (the
     * third dot, at 50) are in the on-primary color
     */
    value = 50.f; /* the stepped frames above snapped it */
    ASSERT_EQ(ticks_frame(ctx, &value, 25.f, &ticks, false, dots), 5);
    float gap = dots[1].x - dots[0].x;
    for (int i = 1; i < 5; i++) {
        ASSERT_NEAR(dots[i].x - dots[i - 1].x, gap, 0.5f);
        ASSERT_NEAR(dots[i].y, dots[0].y, 0.01f);
    }
    for (int i = 0; i < g_box_log_count; i++) {
        if (g_box_log[i].rect.width != IUI_SLIDER_TICK_SIZE ||
            g_box_log[i].rect.height != IUI_SLIDER_TICK_SIZE)
            continue;
        bool left = g_box_log[i].rect.x <= dots[2].x + 0.5f;
        ASSERT_EQ(g_box_log[i].color, left ? ctx->colors.on_primary
                                           : ctx->colors.on_surface_variant);
    }

    /* A range slider marks its steps too */
    ASSERT_EQ(ticks_frame(ctx, &value, 25.f, &ticks, true, dots), 5);

    free(buffer);
    PASS();
}

static void test_slider_disabled(void)
{
    TEST(slider_disabled);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_slider_options opts = {
        .disabled = true,
    };
    float value = 30.f;
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, &opts);
    ASSERT_NEAR(value, 30.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_invalid_bounds(void)
{
    TEST(slider_invalid_bounds);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    float value = 50.f;
    iui_slider(ctx, &value, 100.f, 0.f, 1.f, NULL);
    ASSERT_NEAR(value, 50.f, 0.001f);

    value = test_slider_value(ctx, 50.f, 50.f, 50.f, 1.f, NULL);
    ASSERT_NEAR(value, 50.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_step_quantization(void)
{
    TEST(slider_step_quantization);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    float value = 23.f;
    iui_slider(ctx, &value, 0.f, 100.f, 10.f, NULL);
    ASSERT_NEAR(value, 20.f, 0.001f);

    value = test_slider_value(ctx, 27.f, 0.f, 100.f, 10.f, NULL);
    ASSERT_NEAR(value, 30.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_clamping(void)
{
    TEST(slider_clamping);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    float value = -50.f;
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, NULL);
    ASSERT_NEAR(value, 0.f, 0.001f);

    value = test_slider_value(ctx, 150.f, 0.f, 100.f, 1.f, NULL);
    ASSERT_NEAR(value, 100.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_zero_step(void)
{
    TEST(slider_zero_step);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    float value = 33.333f;
    iui_slider(ctx, &value, 0.f, 100.f, 0.f, NULL);
    ASSERT_NEAR(value, 33.333f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Slider Interaction Tests */

/* Render one frame with a single slider; @row receives its layout row */
static float slider_frame(iui_context *ctx,
                          float value,
                          const iui_slider_options *opts,
                          iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return value;
}

static void test_slider_drag_interaction(void)
{
    TEST(slider_drag_interaction);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Frame 1: render with the mouse away to learn the layout row */
    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    reset_counters();
    float value = slider_frame(ctx, 50.f, NULL, &row);
    ASSERT_NEAR(value, 50.f, 0.001f);
    ASSERT_TRUE(g_draw_box_calls > 0);
    ASSERT_TRUE(row.width > 0.f);
    float y = slider_track_y(row);

    /* Frame 2: press on the thumb; grabbing it must not move the value */
    test_mouse_pos(ctx, slider_track_x(row, 0.5f), y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 50.f, 1.f);

    /* Frame 3: drag right while held; value follows the cursor */
    test_mouse_pos(ctx, slider_track_x(row, 0.8f), y);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 80.f, 1.f);

    /* Frame 4: dragging far past the track end clamps to max, even with the
     * cursor outside the slider and its touch target.
     */
    test_mouse_pos(ctx, 399, y + 60.f);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 100.f, 0.001f);

    /* Frame 5: drag back left */
    test_mouse_pos(ctx, slider_track_x(row, 0.25f), y);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 25.f, 1.f);
    float dropped = value;

    /* Frame 6: release ends the drag where the thumb was */
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, dropped, 0.001f);

    /* Frame 7: moving without the button no longer changes the value */
    test_mouse_pos(ctx, slider_track_x(row, 0.9f), y);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, dropped, 0.001f);

    free(buffer);
    PASS();
}

/* Right edge of the last box drawn in the active track color */
static float g_active_end;
static uint32_t g_active_color;

static void capture_active_track(iui_rect_t rect,
                                 float r,
                                 uint32_t color,
                                 void *user)
{
    (void) r, (void) user;
    if (color == g_active_color)
        g_active_end = rect.x + rect.width;
}

/* While a thumb is dragged or animating, the active track ends at the thumb
 * drawn in the same frame, not where the thumb was before the input.
 */
static void test_slider_track_follows_thumb(void)
{
    TEST(slider_track_follows_thumb);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = capture_active_track;
    g_active_color = 0xFF112233;
    iui_slider_options opts = {.active_track_color = g_active_color};

    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 50.f, &opts, &row);
    float y = slider_track_y(row);

    /* Grab the thumb, then drag it to 80% */
    test_mouse_pos(ctx, slider_track_x(row, 0.5f), y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, &opts, NULL);
    test_mouse_pos(ctx, slider_track_x(row, 0.8f), y);
    value = slider_frame(ctx, value, &opts, NULL);
    ASSERT_NEAR(value, 80.f, 1.f);
    ASSERT_NEAR(g_active_end, slider_track_x(row, value / 100.f), 0.5f);

    free(buffer);
    PASS();
}

static void test_slider_disabled_no_interaction(void)
{
    TEST(slider_disabled_no_interaction);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_slider_options opts = {.disabled = true};

    /* Frame 1: Render disabled slider to get bounds */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    reset_counters();
    float value = 25.f;
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, &opts);
    ASSERT_NEAR(value, 25.f, 0.001f);
    iui_rect_t slider_bounds = test_get_last_widget_bounds();
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 2: Try to click on disabled slider */
    float click_x = slider_bounds.x + slider_bounds.width * 0.75f;
    float click_y = slider_bounds.y + slider_bounds.height / 2;
    test_mouse_pos(ctx, click_x, click_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_slider(ctx, &value, 0.f, 100.f, 1.f, &opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Value should remain unchanged */
    ASSERT_NEAR(value, 25.f, 0.001f);

    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    free(buffer);
    PASS();
}

static void test_slider_click_to_value(void)
{
    TEST(slider_click_to_value);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 0.f, NULL, &row);
    ASSERT_NEAR(value, 0.f, 0.001f);

    /* Click the track at 75%, far from the thumb at 0 */
    test_mouse_pos(ctx, slider_track_x(row, 0.75f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, NULL, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* The thumb animates toward the click instead of jumping there */
    ASSERT_TRUE(value > 0.f);
    ASSERT_TRUE(value < 75.f);

    /* Let the animation (IUI_DURATION_SHORT_4) run to completion */
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 75.f, 1.f);

    /* A click on the track at 25% moves it back down */
    test_mouse_pos(ctx, slider_track_x(row, 0.25f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, NULL, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 25.f, 1.f);

    free(buffer);
    PASS();
}

/* A track press acts where it was pressed, also when the pointer moved on
 * before the frame ran
 */
static void test_slider_click_at_press_point(void)
{
    TEST(slider_click_at_press_point);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 0.f, NULL, &row);

    /* Pressed at 75%, then moved to 25% within the same frame */
    test_mouse_pos(ctx, slider_track_x(row, 0.75f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_pos(ctx, slider_track_x(row, 0.25f), slider_track_y(row));
    value = slider_frame(ctx, value, NULL, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 75.f, 1.f);

    free(buffer);
    PASS();
}

/* With start/end text the labels take the first row and the track moves to the
 * second; clicks must hit the track there, not on the label row.
 */
static void test_slider_labelled_click(void)
{
    TEST(slider_labelled_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_slider_options opts = {.start_text = "Min", .end_text = "Max"};

    /* Frame 1: find the label row and, via the MD3 tracker, the thumb */
    iui_rect_t label_row;
    test_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 0.f, &opts, &label_row);
    ASSERT_NEAR(value, 0.f, 0.001f);
    ASSERT_EQ(ctx->md3.count, 1);
    iui_md3_tracked_t thumb = ctx->md3.components[0];
    ASSERT_EQ(thumb.type, IUI_MD3_COMP_SLIDER);
    float track_y = thumb.bounds.y + thumb.bounds.height * 0.5f;
    ASSERT_TRUE(track_y > label_row.y + label_row.height);
    /* The thumb at value 0 sits at the start of the track */
    ASSERT_NEAR(thumb.bounds.x + thumb.bounds.width * 0.5f,
                slider_track_x(label_row, 0.f), 0.5f);

    /* A click on the label row at 75% does not move the slider */
    test_mouse_pos(ctx, slider_track_x(label_row, 0.75f),
                   slider_track_y(label_row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, &opts, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, &opts, NULL);
    ASSERT_NEAR(value, 0.f, 0.001f);

    /* A click on the track row at 75% moves it there */
    test_mouse_pos(ctx, slider_track_x(label_row, 0.75f), track_y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, &opts, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, &opts, NULL);
    ASSERT_NEAR(value, 75.f, 1.f);

    free(buffer);
    PASS();
}

/* Two sliders and a range slider with ids, with @rows text rows above them */
static void named_sliders_frame(iui_context *ctx,
                                int rows,
                                float *a,
                                float *b,
                                iui_range_slider_state *range)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Named", 0, 0, 400, 300, 0);
    for (int i = 0; i < rows; i++)
        iui_text(ctx, IUI_ALIGN_LEFT, "Row");
    iui_slider(ctx, a, 0.f, 100.f, 1.f, &(iui_slider_options) {.id = "a"});
    iui_slider(ctx, b, 0.f, 100.f, 1.f, &(iui_slider_options) {.id = "b"});
    iui_range_slider(ctx, range, 0.f, 100.f, 1.f,
                     &(iui_slider_options) {.id = "r"});
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* A slider with an id keeps its keyboard focus when a row is inserted above it:
 * sliders have no label, so without the id only the position names them
 */
static void test_slider_id_survives_layout_change(void)
{
    TEST(slider_id_survives_layout_change);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    float a = 10.f, b = 20.f;
    iui_range_slider_state range = {.value_low = 30.f, .value_high = 70.f};

    /* Focus "b", then lay the window out again with a row above */
    named_sliders_frame(ctx, 0, &a, &b, &range);
    iui_set_focus(ctx, "b");
    named_sliders_frame(ctx, 0, &a, &b, &range);
    named_sliders_frame(ctx, 1, &a, &b, &range);
    named_sliders_frame(ctx, 2, &a, &b, &range);
    test_key(ctx, IUI_KEY_RIGHT);
    named_sliders_frame(ctx, 2, &a, &b, &range);
    ASSERT_NEAR(b, 21.f, 0.001f);
    ASSERT_NEAR(a, 10.f, 0.001f);

    /* Each thumb of the range slider is its own stop and keeps it too */
    iui_set_focus(ctx, "r");
    named_sliders_frame(ctx, 2, &a, &b, &range);
    test_key(ctx, IUI_KEY_RIGHT);
    named_sliders_frame(ctx, 2, &a, &b, &range);
    ASSERT_NEAR(range.value_low, 31.f, 0.001f);
    iui_focus_next(ctx);
    named_sliders_frame(ctx, 2, &a, &b, &range);
    named_sliders_frame(ctx, 3, &a, &b, &range);
    named_sliders_frame(ctx, 4, &a, &b, &range);
    test_key(ctx, IUI_KEY_RIGHT);
    named_sliders_frame(ctx, 4, &a, &b, &range);
    ASSERT_NEAR(range.value_high, 71.f, 0.001f);
    ASSERT_NEAR(range.value_low, 31.f, 0.001f);

    free(buffer);
    PASS();
}

/* One frame of a slider and a range slider named by their start text alone,
 * with @rows text rows above them
 */
static void text_named_frame(iui_context *ctx,
                             int rows,
                             float *value,
                             iui_range_slider_state *range)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Text named", 0, 0, 400, 300, 0);
    for (int i = 0; i < rows; i++)
        iui_text(ctx, IUI_ALIGN_LEFT, "Row");
    iui_slider(ctx, value, 0.f, 100.f, 1.f,
               &(iui_slider_options) {.start_text = "Volume"});
    iui_range_slider(ctx, range, 0.f, 100.f, 1.f,
                     &(iui_slider_options) {.start_text = "Span"});
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* A slider named only by its start text keeps its keyboard focus when a row is
 * inserted above it, and so does each thumb of a range slider.
 */
static void test_slider_start_text_survives_layout_change(void)
{
    TEST(slider_start_text_survives_layout_change);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    float value = 10.f;
    iui_range_slider_state range = {.value_low = 30.f, .value_high = 70.f};

    text_named_frame(ctx, 0, &value, &range);
    iui_set_focus(ctx, "Volume");
    text_named_frame(ctx, 0, &value, &range);
    text_named_frame(ctx, 1, &value, &range);
    test_key(ctx, IUI_KEY_RIGHT);
    text_named_frame(ctx, 1, &value, &range);
    ASSERT_NEAR(value, 11.f, 0.001f);

    iui_set_focus(ctx, "Span");
    text_named_frame(ctx, 1, &value, &range);
    iui_focus_next(ctx);
    text_named_frame(ctx, 1, &value, &range);
    text_named_frame(ctx, 2, &value, &range);
    test_key(ctx, IUI_KEY_RIGHT);
    text_named_frame(ctx, 2, &value, &range);
    ASSERT_NEAR(range.value_high, 71.f, 0.001f);
    ASSERT_NEAR(range.value_low, 30.f, 0.001f);
    ASSERT_NEAR(value, 11.f, 0.001f);

    free(buffer);
    PASS();
}

/* One frame of a 0..100 slider with fine steps of @step, named "fine" */
static iui_value_result fine_slider_frame(iui_context *ctx,
                                          float *value,
                                          float step)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Fine", 0, 0, 400, 300, 0);
    iui_value_result r = iui_slider(ctx, value, 0.f, 100.f, step,
                                    &(iui_slider_options) {.id = "fine"});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return r;
}

/* The pixel tolerance of an idle slider does not swallow a value just outside
 * the range, a value off the step, or a key step finer than the tolerance.
 */
static void test_slider_small_changes_reported(void)
{
    TEST(slider_small_changes_reported);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    float value = 100.001f;
    iui_value_result r = fine_slider_frame(ctx, &value, 0.f);
    ASSERT_TRUE(r.changed);
    ASSERT_NEAR(value, 100.f, 0.f);

    value = 50.0007f;
    r = fine_slider_frame(ctx, &value, 0.001f);
    ASSERT_TRUE(r.changed);
    ASSERT_NEAR(value, 50.001f, 0.00005f);

    value = 50.f;
    fine_slider_frame(ctx, &value, 0.001f);
    iui_set_focus(ctx, "fine");
    fine_slider_frame(ctx, &value, 0.001f);
    test_key(ctx, IUI_KEY_RIGHT);
    r = fine_slider_frame(ctx, &value, 0.001f);
    ASSERT_TRUE(r.changed);
    ASSERT_NEAR(value, 50.001f, 0.00005f);

    value = 50.f;
    r = fine_slider_frame(ctx, &value, 0.001f);
    ASSERT_TRUE(!r.changed);

    free(buffer);
    PASS();
}

/* Draw a slider at the same place in window "Back" and window "Front" on top of
 * it, with values @back and @front; @row receives the layout row.
 */
static void stacked_sliders_frame(iui_context *ctx,
                                  float *back,
                                  float *front,
                                  iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Back", 0, 0, 400, 300, 0);
    iui_slider(ctx, back, 0.f, 100.f, 1.f, NULL);
    iui_end_window(ctx);
    iui_begin_window(ctx, "Front", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_slider(ctx, front, 0.f, 100.f, 1.f, NULL);
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* Dragging the front one of two sliders at the same place in stacked windows
 * leaves the covered one alone.
 */
static void test_slider_stacked_windows(void)
{
    TEST(slider_stacked_windows);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    float back = 50.f, front = 50.f;
    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    stacked_sliders_frame(ctx, &back, &front, &row);
    stacked_sliders_frame(ctx, &back, &front, NULL);

    test_mouse_pos(ctx, slider_track_x(row, 0.5f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    stacked_sliders_frame(ctx, &back, &front, NULL);
    test_mouse_pos(ctx, slider_track_x(row, 0.8f), slider_track_y(row));
    stacked_sliders_frame(ctx, &back, &front, NULL);
    stacked_sliders_frame(ctx, &back, &front, NULL);
    free(buffer);

    ASSERT_NEAR(front, 80.f, 1.f);
    ASSERT_NEAR(back, 50.f, 0.001f);
    PASS();
}

/* Test Suite Runner One frame of a 0..100 range slider with steps of 10 in the
 * window slider_frame() uses.
 *
 * Returns the center x of the thumb the MD3 tracker recorded.
 */
static float range_slider_tracked_frame(iui_context *ctx,
                                        iui_range_slider_state *rs,
                                        iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_range_slider(ctx, rs, 0.f, 100.f, 10.f, NULL);
    float x = -1.f;
    for (int i = 0; i < ctx->md3.count; i++) {
        iui_rect_t b = ctx->md3.components[i].bounds;
        if (ctx->md3.components[i].type == IUI_MD3_COMP_SLIDER)
            x = b.x + b.width * 0.5f;
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return x;
}

/* The range slider's MD3 touch target follows its low thumb where it is drawn,
 * after the drag moved it and the step snapped it
 */
static void test_range_slider_tracks_final_thumb(void)
{
    TEST(range_slider_tracks_final_thumb);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_range_slider_state rs = {.value_low = 20.f, .value_high = 80.f};
    iui_rect_t row;
    test_mouse_pos(ctx, 0, 299);
    float x = range_slider_tracked_frame(ctx, &rs, &row);
    ASSERT_NEAR(x, slider_track_x(row, 0.2f), 0.5f);

    /* Press the low thumb, then drag it to 47%: it snaps to 50 */
    test_mouse_pos(ctx, slider_track_x(row, 0.2f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    range_slider_tracked_frame(ctx, &rs, NULL);
    test_mouse_pos(ctx, slider_track_x(row, 0.47f), slider_track_y(row));
    x = range_slider_tracked_frame(ctx, &rs, NULL);
    ASSERT_NEAR(rs.value_low, 50.f, 0.001f);
    ASSERT_NEAR(x, slider_track_x(row, 0.5f), 0.5f);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    range_slider_tracked_frame(ctx, &rs, NULL);

    free(buffer);
    PASS();
}

/* Value results: changed, committed and activated */

/* One frame with a slider over 0..100; @row receives its layout row */
static iui_value_result slider_result_frame(iui_context *ctx,
                                            float *value,
                                            const iui_slider_options *opts,
                                            iui_rect_t *row)
{
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    iui_value_result result = iui_slider(ctx, value, 0.f, 100.f, 1.f, opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    return result;
}

#define ASSERT_RESULT(r, ch, co, ac)    \
    do {                                \
        ASSERT_EQ((r).changed, (ch));   \
        ASSERT_EQ((r).committed, (co)); \
        ASSERT_EQ((r).activated, (ac)); \
    } while (0)

/* A drag reports activated on the press, changed on the frames that move the
 * thumb and not on frames that hold it, and committed once on release, also
 * when the pointer is far outside the slider.
 */
static void test_value_result_slider_drag(void)
{
    TEST(value_result_slider_drag);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    float value = 50.f;
    test_mouse_pos(ctx, 0, 299);
    /* Idle frames, twice: a value on a step is never reported as changed */
    iui_value_result r = slider_result_frame(ctx, &value, NULL, &row);
    ASSERT_RESULT(r, false, false, false);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, false, false, false);
    ASSERT_EQ(value, 50.f);
    float y = slider_track_y(row);

    /* Pressing the thumb activates without moving it */
    test_mouse_pos(ctx, slider_track_x(row, 0.5f), y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_TRUE(r.activated);
    ASSERT_FALSE(r.changed);
    ASSERT_FALSE(r.committed);

    /* Moving changes; holding still does not */
    test_mouse_pos(ctx, slider_track_x(row, 0.8f), y);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, true, false, false);
    ASSERT_NEAR(value, 80.f, 1.f);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, false, false, false);

    /* Release outside the slider commits once */
    test_mouse_pos(ctx, 399, y + 80.f);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_TRUE(r.changed); /* the thumb followed the pointer to the end */
    ASSERT_FALSE(r.committed);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, false, true, false);
    ASSERT_NEAR(value, 100.f, 0.001f);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, false, false, false);

    free(buffer);
    PASS();
}

/* A press and release on the thumb with no movement commits without changing */
static void test_value_result_slider_release_on_thumb(void)
{
    TEST(value_result_slider_release_on_thumb);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    float value = 50.f;
    test_mouse_pos(ctx, 0, 299);
    slider_result_frame(ctx, &value, NULL, &row);
    test_mouse_pos(ctx, slider_track_x(row, 0.5f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    slider_result_frame(ctx, &value, NULL, NULL);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_value_result r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, false, true, false);
    ASSERT_EQ(value, 50.f);

    free(buffer);
    PASS();
}

/* A click on the track glides the thumb: changed on the frames it moves, and
 * committed once, on the frame it arrives
 */
static void test_value_result_slider_track_click(void)
{
    TEST(value_result_slider_track_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    float value = 20.f;
    test_mouse_pos(ctx, 0, 299);
    slider_result_frame(ctx, &value, NULL, &row);

    test_mouse_pos(ctx, slider_track_x(row, 0.9f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_value_result r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_TRUE(r.activated);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    int changed_frames = 0, commits = 0;
    for (int frame = 0; frame < 60 && !commits; frame++) {
        r = slider_result_frame(ctx, &value, NULL, NULL);
        ASSERT_FALSE(r.activated);
        changed_frames += r.changed;
        commits += r.committed;
    }
    ASSERT_EQ(commits, 1);
    ASSERT_TRUE(changed_frames > 1);
    ASSERT_NEAR(value, 90.f, 1.f);
    r = slider_result_frame(ctx, &value, NULL, NULL);
    ASSERT_RESULT(r, false, false, false);

    free(buffer);
    PASS();
}

/* A disabled slider reports nothing, whatever the pointer does, and lets go of
 * a drag that was under way
 */
static void test_value_result_slider_disabled(void)
{
    TEST(value_result_slider_disabled);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_rect_t row;
    float value = 50.f;
    test_mouse_pos(ctx, 0, 299);
    slider_result_frame(ctx, &value, NULL, &row);
    float y = slider_track_y(row);

    /* Drag begun while enabled, then the slider becomes disabled */
    test_mouse_pos(ctx, slider_track_x(row, 0.5f), y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    slider_result_frame(ctx, &value, NULL, NULL);

    iui_slider_options disabled = {.disabled = true};
    for (int frame = 0; frame < 4; frame++) {
        test_mouse_pos(ctx, slider_track_x(row, 0.2f + 0.2f * (float) frame),
                       y);
        iui_value_result r = slider_result_frame(ctx, &value, &disabled, NULL);
        ASSERT_RESULT(r, false, false, false);
    }
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_value_result r = slider_result_frame(ctx, &value, &disabled, NULL);
    ASSERT_RESULT(r, false, false, false);
    ASSERT_NEAR(value, 50.f, 1.f);

    free(buffer);
    PASS();
}

/* The range slider follows the same rules for its two thumbs */
static void test_value_result_range_slider(void)
{
    TEST(value_result_range_slider);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_range_slider_state range = {.value_low = 20.f, .value_high = 80.f};
    iui_rect_t row = {0};
    iui_value_result r = {0};
    for (int frame = 0; frame < 7; frame++) {
        if (frame == 0)
            test_mouse_pos(ctx, 0, 299);
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        if (frame == 0)
            row = iui_get_layout_rect(ctx);
        r = iui_range_slider(ctx, &range, 0.f, 100.f, 1.f, NULL);
        iui_end_window(ctx);
        iui_end_frame(ctx);

        float y = slider_track_y(row);
        switch (frame) {
        case 0: /* idle */
        case 1:
            ASSERT_RESULT(r, false, false, false);
            if (frame == 1) {
                test_mouse_pos(ctx, slider_track_x(row, 0.2f), y);
                test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
            }
            break;
        case 2: /* press on the low thumb */
            ASSERT_TRUE(r.activated);
            ASSERT_FALSE(r.changed);
            ASSERT_FALSE(r.committed);
            test_mouse_pos(ctx, slider_track_x(row, 0.4f), y);
            break;
        case 3: /* move */
            ASSERT_RESULT(r, true, false, false);
            ASSERT_NEAR(range.value_low, 40.f, 1.f);
            break;
        case 4: /* hold */
            ASSERT_RESULT(r, false, false, false);
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
            break;
        case 5: /* release */
            ASSERT_RESULT(r, false, true, false);
            break;
        default:
            ASSERT_RESULT(r, false, false, false);
            ASSERT_NEAR(range.value_high, 80.f, 0.001f);
        }
    }

    iui_range_slider_state disabled_state = {.value_low = 20.f,
                                             .value_high = 80.f};
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    test_mouse_pos(ctx, slider_track_x(row, 0.2f), slider_track_y(row));
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    r = iui_range_slider(ctx, &disabled_state, 0.f, 100.f, 1.f,
                         &(iui_slider_options) {.disabled = true});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_RESULT(r, false, false, false);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_INPUT)
/* A toggle reports its three members together for a click, and a key press
 * while focused commits at once; a radio button already chosen only activates
 */
static void test_value_result_toggles(void)
{
    TEST(value_result_toggles);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_checkbox_state_t checked = IUI_CHECKBOX_UNCHECKED;
    bool on = false;
    int choice = 0;
    uint32_t segment = 0;
    const char *segments[] = {"A", "B"};
    iui_value_result check = {0}, sw = {0}, radio0 = {0}, radio1 = {0},
                     seg = {0};

    for (int frame = 0; frame < 6; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        check = iui_checkbox(ctx, "Check", &checked);
        sw = iui_switch(ctx, "Switch", &on, NULL, NULL);
        radio0 = iui_radio(ctx, "Zero", &choice, 0);
        radio1 = iui_radio(ctx, "One", &choice, 1);
        seg = iui_segmented(ctx, segments, 2, &segment);
        iui_end_window(ctx);
        iui_end_frame(ctx);

        switch (frame) {
        case 0: /* nothing touched */
            ASSERT_RESULT(check, false, false, false);
            ASSERT_RESULT(sw, false, false, false);
            ASSERT_RESULT(radio0, false, false, false);
            ASSERT_RESULT(radio1, false, false, false);
            ASSERT_RESULT(seg, false, false, false);
            iui_set_focus(ctx, "Check");
            break;
        case 1: /* focus settles; Enter presses the checkbox */
            test_key(ctx, IUI_KEY_ENTER);
            break;
        case 2:
            ASSERT_RESULT(check, true, true, true);
            ASSERT_TRUE(checked);
            ASSERT_RESULT(sw, false, false, false);
            iui_set_focus(ctx, "Switch");
            break;
        case 3:
            test_key(ctx, IUI_KEY_ENTER);
            break;
        case 4:
            ASSERT_RESULT(sw, true, true, true);
            ASSERT_TRUE(on);
            iui_set_focus(ctx, "Zero");
            test_key(ctx, IUI_KEY_ENTER);
            break;
        default:
            /* Zero was already chosen: activated, not changed */
            ASSERT_RESULT(radio0, false, false, true);
            ASSERT_EQ(choice, 0);
        }
    }

    free(buffer);
    PASS();
}

/* A click on another radio button or segment changes and commits; a click on
 * the chosen one only activates
 */
static void test_value_result_choice_click(void)
{
    TEST(value_result_choice_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    int choice = 0;
    iui_rect_t rows[2] = {{0}};
    iui_value_result r[2] = {{0}};
    for (int frame = 0; frame < 4; frame++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        rows[0] = iui_get_layout_rect(ctx);
        r[0] = iui_radio(ctx, "Zero", &choice, 0);
        rows[1] = iui_get_layout_rect(ctx);
        r[1] = iui_radio(ctx, "One", &choice, 1);
        iui_end_window(ctx);
        iui_end_frame(ctx);

        if (frame == 0) {
            test_mouse_pos(ctx, rows[1].x + 4.f, rows[1].y + 4.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        } else if (frame == 1) {
            ASSERT_RESULT(r[1], true, true, true);
            ASSERT_RESULT(r[0], false, false, false);
            ASSERT_EQ(choice, 1);
            test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
        } else if (frame == 2) {
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        } else {
            ASSERT_RESULT(r[1], false, false, true);
            ASSERT_EQ(choice, 1);
        }
    }

    free(buffer);
    PASS();
}
#endif

void run_slider_tests(void)
{
    SECTION_BEGIN("Slider");
    test_slider_basic();
    test_slider_custom_colors();
    test_slider_labels();
    test_slider_value_indicator();
    test_slider_ticks();
    test_slider_disabled();
    test_slider_invalid_bounds();
    test_slider_step_quantization();
    test_slider_clamping();
    test_slider_zero_step();
    /* Interaction tests */
    test_slider_drag_interaction();
    test_slider_track_follows_thumb();
    test_slider_disabled_no_interaction();
    test_slider_click_to_value();
    test_slider_click_at_press_point();
    test_slider_labelled_click();
    test_slider_stacked_windows();
    test_slider_id_survives_layout_change();
    test_slider_small_changes_reported();
    test_slider_start_text_survives_layout_change();
    test_range_slider_tracks_final_thumb();
    /* Value results */
    test_value_result_slider_drag();
    test_value_result_slider_release_on_thumb();
    test_value_result_slider_track_click();
    test_value_result_slider_disabled();
    test_value_result_range_slider();
#if defined(CONFIG_MODULE_INPUT)
    test_value_result_toggles();
    test_value_result_choice_click();
#endif
    SECTION_END();
}
