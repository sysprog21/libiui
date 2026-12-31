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

    float value = iui_slider(ctx, 50.f, 0.f, 100.f, 1.f, NULL);
    ASSERT_NEAR(value, 50.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_custom_colors(void)
{
    TEST(slider_custom_colors);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_slider_options opts = {
        .active_track_color = 0xFF0000FF,
        .inactive_track_color = 0x808080FF,
        .handle_color = 0x00FF00FF,
    };
    float value = iui_slider(ctx, 25.f, 0.f, 100.f, 1.f, &opts);
    ASSERT_NEAR(value, 25.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_labels(void)
{
    TEST(slider_labels);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_slider_options opts = {
        .start_text = "Min",
        .end_text = "Max",
    };
    float value = iui_slider(ctx, 50.f, 0.f, 100.f, 5.f, &opts);
    ASSERT_NEAR(value, 50.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_slider_value_indicator(void)
{
    TEST(slider_value_indicator);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_slider_options opts = {
        .show_value_indicator = true,
        .value_format = "%.1f%%",
    };
    float value = iui_slider(ctx, 75.f, 0.f, 100.f, 0.1f, &opts);
    ASSERT_NEAR(value, 75.f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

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
    float value = iui_slider(ctx, 30.f, 0.f, 100.f, 1.f, &opts);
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

    float value = iui_slider(ctx, 50.f, 100.f, 0.f, 1.f, NULL);
    ASSERT_NEAR(value, 50.f, 0.001f);

    value = iui_slider(ctx, 50.f, 50.f, 50.f, 1.f, NULL);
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

    float value = iui_slider(ctx, 23.f, 0.f, 100.f, 10.f, NULL);
    ASSERT_NEAR(value, 20.f, 0.001f);

    value = iui_slider(ctx, 27.f, 0.f, 100.f, 10.f, NULL);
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

    float value = iui_slider(ctx, -50.f, 0.f, 100.f, 1.f, NULL);
    ASSERT_NEAR(value, 0.f, 0.001f);

    value = iui_slider(ctx, 150.f, 0.f, 100.f, 1.f, NULL);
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

    float value = iui_slider(ctx, 33.333f, 0.f, 100.f, 0.f, NULL);
    ASSERT_NEAR(value, 33.333f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Slider Interaction Tests */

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
    value = iui_slider(ctx, value, 0.f, 100.f, 1.f, opts);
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
    iui_update_mouse_pos(ctx, 0, 299);
    reset_counters();
    float value = slider_frame(ctx, 50.f, NULL, &row);
    ASSERT_NEAR(value, 50.f, 0.001f);
    ASSERT_TRUE(g_draw_box_calls > 0);
    ASSERT_TRUE(row.width > 0.f);
    float y = slider_track_y(row);

    /* Frame 2: press on the thumb; grabbing it must not move the value */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.5f), y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 50.f, 1.f);

    /* Frame 3: drag right while held; value follows the cursor */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.8f), y);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 80.f, 1.f);

    /* Frame 4: dragging far past the track end clamps to max, even with the
     * cursor outside the slider and its touch target.
     */
    iui_update_mouse_pos(ctx, 399, y + 60.f);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 100.f, 0.001f);

    /* Frame 5: drag back left */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.25f), y);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 25.f, 1.f);
    float dropped = value;

    /* Frame 6: release ends the drag where the thumb was */
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, dropped, 0.001f);

    /* Frame 7: moving without the button no longer changes the value */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.9f), y);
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
    iui_update_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 50.f, &opts, &row);
    float y = slider_track_y(row);

    /* Grab the thumb, then drag it to 80% */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.5f), y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, &opts, NULL);
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.8f), y);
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
    float value = iui_slider(ctx, 25.f, 0.f, 100.f, 1.f, &opts);
    ASSERT_NEAR(value, 25.f, 0.001f);
    iui_rect_t slider_bounds = test_get_last_widget_bounds();
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Frame 2: Try to click on disabled slider */
    float click_x = slider_bounds.x + slider_bounds.width * 0.75f;
    float click_y = slider_bounds.y + slider_bounds.height / 2;
    iui_update_mouse_pos(ctx, click_x, click_y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    value = iui_slider(ctx, value, 0.f, 100.f, 1.f, &opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Value should remain unchanged */
    ASSERT_NEAR(value, 25.f, 0.001f);

    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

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
    iui_update_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 0.f, NULL, &row);
    ASSERT_NEAR(value, 0.f, 0.001f);

    /* Click the track at 75%, far from the thumb at 0 */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.75f), slider_track_y(row));
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, NULL, NULL);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);

    /* The thumb animates toward the click instead of jumping there */
    ASSERT_TRUE(value > 0.f);
    ASSERT_TRUE(value < 75.f);

    /* Let the animation (IUI_DURATION_SHORT_4) run to completion */
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, NULL, NULL);
    ASSERT_NEAR(value, 75.f, 1.f);

    /* A click on the track at 25% moves it back down */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.25f), slider_track_y(row));
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, NULL, NULL);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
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
    iui_update_mouse_pos(ctx, 0, 299);
    float value = slider_frame(ctx, 0.f, NULL, &row);

    /* Pressed at 75%, then moved to 25% within the same frame */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.75f), slider_track_y(row));
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.25f), slider_track_y(row));
    value = slider_frame(ctx, value, NULL, NULL);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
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
    iui_update_mouse_pos(ctx, 0, 299);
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
    iui_update_mouse_pos(ctx, slider_track_x(label_row, 0.75f),
                         slider_track_y(label_row));
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, &opts, NULL);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, &opts, NULL);
    ASSERT_NEAR(value, 0.f, 0.001f);

    /* A click on the track row at 75% moves it there */
    iui_update_mouse_pos(ctx, slider_track_x(label_row, 0.75f), track_y);
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    value = slider_frame(ctx, value, &opts, NULL);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    for (int i = 0; i < 30; i++)
        value = slider_frame(ctx, value, &opts, NULL);
    ASSERT_NEAR(value, 75.f, 1.f);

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
    *back = iui_slider(ctx, *back, 0.f, 100.f, 1.f, NULL);
    iui_end_window(ctx);
    iui_begin_window(ctx, "Front", 0, 0, 400, 300, 0);
    if (row)
        *row = iui_get_layout_rect(ctx);
    *front = iui_slider(ctx, *front, 0.f, 100.f, 1.f, NULL);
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
    iui_update_mouse_pos(ctx, 0, 299);
    stacked_sliders_frame(ctx, &back, &front, &row);
    stacked_sliders_frame(ctx, &back, &front, NULL);

    iui_update_mouse_pos(ctx, slider_track_x(row, 0.5f), slider_track_y(row));
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    stacked_sliders_frame(ctx, &back, &front, NULL);
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.8f), slider_track_y(row));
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
    iui_update_mouse_pos(ctx, 0, 299);
    float x = range_slider_tracked_frame(ctx, &rs, &row);
    ASSERT_NEAR(x, slider_track_x(row, 0.2f), 0.5f);

    /* Press the low thumb, then drag it to 47%: it snaps to 50 */
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.2f), slider_track_y(row));
    iui_update_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    range_slider_tracked_frame(ctx, &rs, NULL);
    iui_update_mouse_pos(ctx, slider_track_x(row, 0.47f), slider_track_y(row));
    x = range_slider_tracked_frame(ctx, &rs, NULL);
    ASSERT_NEAR(rs.value_low, 50.f, 0.001f);
    ASSERT_NEAR(x, slider_track_x(row, 0.5f), 0.5f);
    iui_update_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    range_slider_tracked_frame(ctx, &rs, NULL);

    free(buffer);
    PASS();
}

void run_slider_tests(void)
{
    SECTION_BEGIN("Slider");
    test_slider_basic();
    test_slider_custom_colors();
    test_slider_labels();
    test_slider_value_indicator();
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
    test_range_slider_tracks_final_thumb();
    SECTION_END();
}
