/*
 * Stack and Buffer Overflow Tests
 *
 * Tests for boundary conditions and overflow prevention in:
 * - Clip stack
 * - ID stack
 * - Input layers
 * - Large coordinate handling
 * - Widget ID generation
 */

#include "common.h"

/* Test clip stack overflow protection */
static void test_clip_stack_overflow(void)
{
    TEST(clip_stack_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Try to push more clips than the stack can hold */
    iui_rect_t clip = {10, 10, 100, 100};
    int successful_pushes = 0;

    for (int i = 0; i < IUI_CLIP_STACK_SIZE + 10; i++) {
        if (iui_push_clip(ctx, clip))
            successful_pushes++;
    }

    /* Should have stopped at max depth */
    ASSERT_TRUE(successful_pushes <= IUI_CLIP_STACK_SIZE);

    /* Pop all clips - should not crash */
    for (int i = 0; i < successful_pushes + 5; i++)
        iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test ID stack overflow protection */
static void test_id_stack_overflow(void)
{
    TEST(id_stack_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Try to push more IDs than the stack can hold */
    int successful_pushes = 0;
    for (int i = 0; i < IUI_ID_STACK_SIZE + 10; i++) {
        uint32_t id = (uint32_t) i;
        if (iui_push_id(ctx, &id, sizeof(id)))
            successful_pushes++;
    }

    /* Should have stopped at max depth */
    ASSERT_TRUE(successful_pushes <= IUI_ID_STACK_SIZE);

    /* Pop all IDs - should not crash */
    for (int i = 0; i < successful_pushes + 5; i++)
        iui_pop_id(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test layer stack overflow protection */
static void test_layer_overflow(void)
{
    TEST(layer_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Try to push more layers than allowed */
    int ids[IUI_MAX_INPUT_LAYERS + 10] = {0};
    int successful_pushes = 0;
    for (int i = 0; i < IUI_MAX_INPUT_LAYERS + 10; i++) {
        if (iui_push_layer(ctx, &ids[i]))
            successful_pushes++;
    }

    /* Should have stopped at max depth */
    ASSERT_TRUE(successful_pushes <= IUI_MAX_INPUT_LAYERS);

    /* Remove every layer, including ones never pushed - should not crash */
    for (int i = 0; i < IUI_MAX_INPUT_LAYERS + 10; i++)
        iui_remove_layer(ctx, ids[i]);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test large coordinate clip handling (uint16 clamping) */
static void test_large_coord_clip(void)
{
    TEST(large_coord_clip);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();

    /* Push clip with very large coordinates entirely outside the window content
     * area. iui_begin_window now pushes the window clip onto the stack, so any
     * nested clip is intersected with it. A clip at x=100000 is well beyond the
     * window right edge (~384px) — the intersection collapses it to an empty
     * rect, which the renderer receives as (0,0)-(0,0).
     */
    iui_rect_t large_clip = {100000.f, 100000.f, 50000.f, 50000.f};
    bool success = iui_push_clip(ctx, large_clip);
    ASSERT_TRUE(success);

    /* Clip is outside window bounds → collapsed to empty → max_x == 0 */
    ASSERT_EQ(g_last_clip_max_x, 0);
    ASSERT_EQ(g_last_clip_max_y, 0);

    iui_pop_clip(ctx);

    /* Test negative coordinates: the clip partially overlaps the window content
     * area, so the intersection result is bounded to the window clip. min_x
     * will be the window content left edge (not the negative origin).
     */
    iui_rect_t neg_clip = {-100.f, -100.f, 200.f, 200.f};
    success = iui_push_clip(ctx, neg_clip);
    ASSERT_TRUE(success);

    /* The negative origin is clamped to the window content left/top edge.
     * Window at (0,0,400,300), padding=8, row_height=24:
     *   content_x = 2*padding = 16
     *   content_y = 2*padding + row_height = 40
     * neg_clip {-100,-100,200,200} ∩ win_clip → min_x=16, min_y=40
     */
    ASSERT_EQ(g_last_clip_min_x, 16);
    ASSERT_EQ(g_last_clip_min_y, 40);

    iui_pop_clip(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test widget ID generation with extreme coordinates */
static void test_widget_id_extreme_coords(void)
{
    TEST(widget_id_extreme_coords);

    uint32_t origin = iui_hash_pos(0.f, 0.f);
    ASSERT_TRUE(origin != iui_hash_pos(100.f, 100.f));
    ASSERT_TRUE(origin != iui_hash_pos(-100.f, -100.f));
    ASSERT_TRUE(iui_hash_pos(100.f, 200.f) != iui_hash_pos(200.f, 100.f));
    ASSERT_TRUE(iui_hash_pos(INFINITY, 100.f) != origin);
    ASSERT_TRUE(iui_hash_pos(NAN, NAN) == origin);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    unsigned first = 1, second = 2;
    iui_rect_t a = {.x = 20.f, .y = 20.f};
    iui_rect_t b = {.x = 40.f, .y = 40.f};
    ASSERT_TRUE(iui_push_id(ctx, &first, sizeof(first)));
    uint32_t id = iui_widget_id(ctx, "Item", a);
    ASSERT_EQ(iui_widget_id(ctx, "Item", b), id);
    iui_pop_id(ctx);

    ASSERT_TRUE(iui_push_id(ctx, &second, sizeof(second)));
    ASSERT_TRUE(iui_widget_id(ctx, "Item", a) != id);
    iui_pop_id(ctx);
    free(buffer);
    PASS();
}

/* Test iui_float_to_u16 helper directly */
static void test_float_to_u16_helper(void)
{
    TEST(float_to_u16_helper);

    /* Normal values */
    ASSERT_EQ(iui_float_to_u16(0.f), 0);
    ASSERT_EQ(iui_float_to_u16(100.f), 100);
    ASSERT_EQ(iui_float_to_u16(65535.f), 65535);

    /* Clamping at max */
    ASSERT_EQ(iui_float_to_u16(100000.f), UINT16_MAX);
    ASSERT_EQ(iui_float_to_u16(1000000.f), UINT16_MAX);

    /* Clamping at min (negative values) */
    ASSERT_EQ(iui_float_to_u16(-1.f), 0);
    ASSERT_EQ(iui_float_to_u16(-1000.f), 0);

    /* Rounding behavior */
    ASSERT_EQ(iui_float_to_u16(100.4f), 100);
    ASSERT_EQ(iui_float_to_u16(100.5f), 101);
    ASSERT_EQ(iui_float_to_u16(100.6f), 101);

    PASS();
}

/* Test textfield tracking overflow */
static void test_textfield_tracking_overflow(void)
{
    TEST(textfield_tracking_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Create more textfields than can be tracked */
    char text_bufs[IUI_MAX_TRACKED_TEXTFIELDS + 10][64];
    size_t cursors[IUI_MAX_TRACKED_TEXTFIELDS + 10];

    for (int i = 0; i < IUI_MAX_TRACKED_TEXTFIELDS + 10; i++) {
        snprintf(text_bufs[i], sizeof(text_bufs[i]), "Field %d", i);
        cursors[i] = 0;
        iui_textfield(ctx, text_bufs[i], sizeof(text_bufs[i]), &cursors[i],
                      NULL);
        iui_newline(ctx);
    }

    /* Should not crash - overflow handled gracefully */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test slider tracking overflow */
static void test_slider_tracking_overflow(void)
{
    TEST(slider_tracking_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    /* Create more sliders than can be tracked */
    float values[IUI_MAX_TRACKED_SLIDERS + 10];

    for (int i = 0; i < IUI_MAX_TRACKED_SLIDERS + 10; i++) {
        values[i] = iui_slider(ctx, 50.f, 0.f, 100.f, 1.f, NULL);
        iui_newline(ctx);
    }
    (void) values; /* suppress unused warning - test only checks for crashes */

    /* Should not crash - overflow handled gracefully */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test focusable widget registration overflow */
static void test_focusable_overflow(void)
{
    TEST(focusable_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0);

    /* Create many buttons (each registers as focusable) */
    for (int i = 0; i < 100; i++) {
        char label[32];
        snprintf(label, sizeof(label), "Button %d", i);
        iui_button(ctx, label, IUI_ALIGN_LEFT);
        iui_newline(ctx);
    }

    /* Should not crash - overflow handled gracefully */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Runner function */
void run_overflow_tests(void)
{
    SECTION_BEGIN("Stack/Buffer Overflow Protection");

    test_clip_stack_overflow();
    test_id_stack_overflow();
    test_layer_overflow();
    test_large_coord_clip();
    test_widget_id_extreme_coords();
    test_float_to_u16_helper();
    test_textfield_tracking_overflow();
    test_slider_tracking_overflow();
    test_focusable_overflow();

    SECTION_END();
}
