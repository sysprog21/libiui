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

    /* Try to push more layers than allowed (the window holds one) */
    int base_depth = ctx->input_layer.layer_depth;
    int ids[IUI_MAX_INPUT_LAYERS + 10] = {0};
    int successful_pushes = 0;
    for (int i = 0; i < IUI_MAX_INPUT_LAYERS + 10; i++) {
        if (iui_push_layer(ctx, &ids[i]))
            successful_pushes++;
    }

    /* Should have stopped at max depth */
    ASSERT_TRUE(successful_pushes <= IUI_MAX_INPUT_LAYERS - base_depth);

    /* Remove every layer, including ones never pushed - should not crash */
    for (int i = 0; i < IUI_MAX_INPUT_LAYERS + 10; i++)
        iui_remove_layer(ctx, ids[i]);
    ASSERT_EQ(ctx->input_layer.layer_depth, base_depth);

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

#if defined(CONFIG_MODULE_INPUT)
/* Test textfield tracking overflow */
static void test_textfield_tracking_overflow(void)
{
    TEST(textfield_tracking_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* Create many textfields in one frame */
    char text_bufs[42][64];
    iui_edit_state cursors[42];

    for (int i = 0; i < 42; i++) {
        snprintf(text_bufs[i], sizeof(text_bufs[i]), "Field %d", i);
        cursors[i] = (iui_edit_state) {0};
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
#endif

#if defined(CONFIG_MODULE_BASIC)
/* Test slider tracking overflow */
static void test_slider_tracking_overflow(void)
{
    TEST(slider_tracking_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 600, 0);

    /* Create many sliders in one frame */
    float values[42];

    for (int i = 0; i < 42; i++) {
        values[i] = test_slider_value(ctx, 50.f, 0.f, 100.f, 1.f, NULL);
        iui_newline(ctx);
    }
    (void) values; /* suppress unused warning - test only checks for crashes */

    /* Should not crash - overflow handled gracefully */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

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
        iui_button(ctx, &(iui_button_options) {.label = label,
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
    }

    /* Should not crash - overflow handled gracefully */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Capacity table rows (docs/capacity.md): for each one, exactly the limit sets
 * no status, one past sets IUI_ERR_CAPACITY with the row's detail and no work
 * is stored out of bounds, and the next frame starts clean and works again.
 */

#define ASSERT_STATUS(ctx, st, det)                 \
    do {                                            \
        ASSERT_EQ(iui_get_status(ctx), (st));       \
        ASSERT_EQ(iui_get_status_detail(ctx), det); \
    } while (0)

#define ASSERT_CAPACITY(ctx, det) ASSERT_STATUS(ctx, IUI_ERR_CAPACITY, det)
#define ASSERT_STATUS_OK(ctx) ASSERT_STATUS(ctx, IUI_OK, IUI_DETAIL_NONE)

/* An empty frame: the status a frame leaves is gone at the next begin */
static bool next_frame_is_clean(iui_context *ctx)
{
    iui_end_frame(ctx);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    return iui_get_status(ctx) == IUI_OK &&
           iui_get_status_detail(ctx) == IUI_DETAIL_NONE;
}

static void test_status_semantics(void)
{
    TEST(status_semantics);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    ASSERT_EQ(iui_get_status(NULL), IUI_OK);
    ASSERT_EQ(iui_get_status_detail(NULL), IUI_DETAIL_NONE);
    ASSERT_STATUS_OK(ctx);

    /* The first error wins, and it is readable after iui_end_frame() */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    ASSERT_FALSE(
        iui_layout_begin(ctx, &(iui_layout_opts_t) {
                                  .child_count = IUI_MAX_LAYOUT_CHILDREN + 1,
                              }));
    for (int i = 0; i < IUI_CLIP_STACK_SIZE + 1; i++)
        iui_push_clip(ctx, (iui_rect_t) {0, 0, 10, 10});
    ASSERT_CAPACITY(ctx, IUI_DETAIL_LAYOUT_CHILDREN);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_CAPACITY(ctx, IUI_DETAIL_LAYOUT_CHILDREN);

    /* The next frame clears it */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* Begin a 400x2000 window: room for every row below */
static iui_context *begin_tall(void *buffer)
{
    iui_context *ctx = create_test_context(buffer, false);
    if (!ctx)
        return NULL;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    if (!iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0))
        return NULL;
    return ctx;
}

static void test_capacity_windows(void)
{
    TEST(capacity_windows);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    char title[IUI_MAX_WINDOWS + 1][16];
    for (int i = 0; i <= IUI_MAX_WINDOWS; i++)
        snprintf(title[i], sizeof(title[i]), "Win %d", i);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    for (int i = 0; i < IUI_MAX_WINDOWS; i++) {
        ASSERT_TRUE(iui_begin_window(ctx, title[i], 0, 0, 100, 100, 0));
        iui_end_window(ctx);
    }
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(
        iui_begin_window(ctx, title[IUI_MAX_WINDOWS], 0, 0, 100, 100, 0));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_WINDOWS);
    ASSERT_EQ((int) ctx->num_windows, IUI_MAX_WINDOWS);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, title[0], 0, 0, 100, 100, 0));
    iui_end_window(ctx);
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_box(void)
{
    TEST(capacity_box);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    /* Children: the limit works, one past does not */
    iui_layout_opts_t cfg = {.child_count = IUI_MAX_LAYOUT_CHILDREN};
    ASSERT_TRUE(iui_layout_begin(ctx, &cfg));
    iui_layout_end(ctx);
    ASSERT_STATUS_OK(ctx);
    cfg.child_count = IUI_MAX_LAYOUT_CHILDREN + 1;
    ASSERT_FALSE(iui_layout_begin(ctx, &cfg));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_LAYOUT_CHILDREN);
    ASSERT_EQ(ctx->box_depth, 0);

    /* Next frame: the limit works again. A child count below 1 is a bad
     * argument, not a capacity.
     */
    iui_end_window(ctx);
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    cfg.child_count = IUI_MAX_LAYOUT_CHILDREN;
    ASSERT_TRUE(iui_layout_begin(ctx, &cfg));
    iui_layout_end(ctx);
    ASSERT_STATUS_OK(ctx);
    cfg.child_count = 0;
    ASSERT_FALSE(iui_layout_begin(ctx, &cfg));
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Depth */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    cfg.child_count = 1;
    for (int i = 0; i < IUI_MAX_LAYOUT_DEPTH; i++) {
        ASSERT_TRUE(iui_layout_begin(ctx, &cfg));
        iui_layout_next(ctx, NULL);
    }
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_layout_begin(ctx, &cfg));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_LAYOUT_DEPTH);
    ASSERT_EQ(ctx->box_depth, IUI_MAX_LAYOUT_DEPTH);
    for (int i = 0; i < IUI_MAX_LAYOUT_DEPTH; i++)
        iui_layout_end(ctx);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_TRUE(iui_layout_begin(ctx, &cfg));
    iui_layout_end(ctx);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_table_cols(void)
{
    TEST(capacity_table_cols);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    float widths[IUI_MAX_TABLE_COLS + 1];
    for (int i = 0; i <= IUI_MAX_TABLE_COLS; i++)
        widths[i] = 10.f;
    iui_table_state table = {0};
    ASSERT_TRUE(
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                                    .table = &table,
                                                    .cols = IUI_MAX_TABLE_COLS,
                                                    .widths = widths}));
    ASSERT_EQ(table.cols, IUI_MAX_TABLE_COLS);
    ASSERT_STATUS_OK(ctx);
    iui_layout_end(ctx);
    ASSERT_FALSE(iui_layout_begin(
        ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                   .table = &table,
                                   .cols = IUI_MAX_TABLE_COLS + 1,
                                   .widths = widths}));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_TABLE_COLS);

    iui_end_window(ctx);
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_TRUE(
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                                    .table = &table,
                                                    .cols = 2,
                                                    .widths = widths}));
    ASSERT_EQ(table.cols, 2);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_clip_and_id_stacks(void)
{
    TEST(capacity_clip_and_id_stacks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    /* The window holds one clip */
    int room = IUI_CLIP_STACK_SIZE - ctx->clip.depth;
    iui_rect_t clip = {10, 10, 100, 100};
    for (int i = 0; i < room; i++)
        ASSERT_TRUE(iui_push_clip(ctx, clip));
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_push_clip(ctx, clip));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_CLIP_STACK);
    ASSERT_EQ(ctx->clip.depth, IUI_CLIP_STACK_SIZE);
    for (int i = 0; i < room; i++)
        iui_pop_clip(ctx);

    /* A window cannot begin on a full clip stack */
    iui_end_window(ctx);
    ASSERT_TRUE(next_frame_is_clean(ctx));
    for (int i = 0; i < IUI_CLIP_STACK_SIZE; i++)
        ASSERT_TRUE(iui_push_clip(ctx, clip));
    ASSERT_FALSE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_CLIP_STACK);

    /* The first error stays, so test the ID stack in a frame of its own */
    iui_end_frame(ctx);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_STATUS_OK(ctx);
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_TRUE(iui_push_clip(ctx, clip));
    iui_pop_clip(ctx);
    ASSERT_STATUS_OK(ctx);

    for (uint32_t i = 0; i < IUI_ID_STACK_SIZE; i++)
        ASSERT_TRUE(iui_push_id(ctx, &i, sizeof(i)));
    ASSERT_STATUS_OK(ctx);
    uint32_t extra = 99;
    ASSERT_FALSE(iui_push_id(ctx, &extra, sizeof(extra)));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_ID_STACK);
    ASSERT_EQ(ctx->id_stack_index, IUI_ID_STACK_SIZE);
    for (int i = 0; i < IUI_ID_STACK_SIZE; i++)
        iui_pop_id(ctx);

    iui_end_window(ctx);
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_push_id(ctx, &extra, sizeof(extra)));
    iui_pop_id(ctx);
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_input_layers(void)
{
    TEST(capacity_input_layers);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    int room = IUI_MAX_INPUT_LAYERS - ctx->input_layer.layer_depth;
    int ids[IUI_MAX_INPUT_LAYERS + 1] = {0};
    for (int i = 0; i < room; i++)
        ASSERT_TRUE(iui_push_layer(ctx, &ids[i]));
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_push_layer(ctx, &ids[room]));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_INPUT_LAYERS);
    ASSERT_EQ(ctx->input_layer.layer_depth, IUI_MAX_INPUT_LAYERS);
    for (int i = 0; i < room; i++)
        iui_remove_layer(ctx, ids[i]);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_push_layer(ctx, &ids[0]));
    iui_remove_layer(ctx, ids[0]);
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_blocking_regions(void)
{
    TEST(capacity_blocking_regions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_begin_frame(ctx, 1.0f / 60.0f);

    iui_rect_t r = {0, 0, 10, 10};
    for (int i = 0; i < IUI_MAX_BLOCKING_REGIONS; i++)
        ASSERT_TRUE(iui_register_region(ctx, r, false));
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_register_region(ctx, r, false));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_BLOCKING_REGIONS);
    int buf = ctx->input_layer.current_buffer;
    ASSERT_EQ(ctx->input_layer.region_count[buf], IUI_MAX_BLOCKING_REGIONS);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_register_region(ctx, r, false));
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_focus_and_frame_ids(void)
{
    TEST(capacity_focus_and_frame_ids);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    /* Focus table: the limit registers, the next widget does not */
    iui_rect_t rect = {0, 0, 10, 10};
    char label[24];
    for (int i = 0; i < IUI_MAX_FOCUSABLE_WIDGETS; i++) {
        snprintf(label, sizeof(label), "F%d", i);
        iui_widget_register(ctx, label, rect);
    }
    ASSERT_STATUS_OK(ctx);
    ASSERT_EQ(ctx->focus_count, IUI_MAX_FOCUSABLE_WIDGETS);
    iui_widget_register(ctx, "one past", rect);
    ASSERT_CAPACITY(ctx, IUI_DETAIL_FOCUSABLE_WIDGETS);
    ASSERT_EQ(ctx->focus_count, IUI_MAX_FOCUSABLE_WIDGETS);
    iui_end_window(ctx);

    /* ID set: stored up to three quarters of its slots. Keep the focus table
     * empty so it does not report first.
     */
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    int limit = IUI_FRAME_ID_SLOTS - IUI_FRAME_ID_SLOTS / 4;
    if (limit >= IUI_FRAME_ID_SLOTS) /* one slot always stays empty */
        limit = IUI_FRAME_ID_SLOTS - 1;
    for (int i = 0; i < limit; i++) {
        snprintf(label, sizeof(label), "I%d", i);
        ctx->focus_count = 0;
        iui_widget_register(ctx, label, rect);
    }
    ASSERT_STATUS_OK(ctx);
    ASSERT_EQ(ctx->frame_id_count, limit);
    ctx->focus_count = 0;
    iui_widget_register(ctx, "one past", rect);
    ASSERT_CAPACITY(ctx, IUI_DETAIL_FRAME_IDS);
    ASSERT_EQ(ctx->frame_id_count, limit);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_EQ(ctx->frame_id_count, 0);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_TRUE(iui_widget_register(ctx, "again", rect) != 0);
    ASSERT_EQ(ctx->frame_id_count, 1);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_modal_depth(void)
{
    TEST(capacity_modal_depth);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    char name[IUI_MODAL_STACK_DEPTH + 1][16];
    for (int i = 0; i <= IUI_MODAL_STACK_DEPTH; i++)
        snprintf(name[i], sizeof(name[i]), "Modal %d", i);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    for (int i = 0; i < IUI_MODAL_STACK_DEPTH; i++) {
        ASSERT_TRUE(iui_overlay_begin(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = name[i]}));
        iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    }
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                    .id = name[IUI_MODAL_STACK_DEPTH]}));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_MODAL_DEPTH);
    ASSERT_EQ(ctx->modal.depth, IUI_MODAL_STACK_DEPTH);
    iui_end_frame(ctx);

    /* Next frame: the open modals still work, and the status is clean. Any
     * modal not drawn is released at the frame's end.
     */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_STATUS_OK(ctx);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL, .id = name[0]}));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL,
                                    .id = name[IUI_MODAL_STACK_DEPTH]}));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL});
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

static void test_capacity_string_buffer(void)
{
    TEST(capacity_string_buffer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    static char text[IUI_STRING_BUFFER_SIZE + 1];
    memset(text, 'a', sizeof(text) - 1);

    /* Room for the text and its terminator */
    text[IUI_STRING_BUFFER_SIZE - 1] = '\0';
    iui_text(ctx, IUI_ALIGN_LEFT, "%s", text);
    ASSERT_STATUS_OK(ctx);
    text[IUI_STRING_BUFFER_SIZE - 1] = 'a';
    text[IUI_STRING_BUFFER_SIZE] = '\0';
    iui_text(ctx, IUI_ALIGN_LEFT, "%s", text);
    ASSERT_CAPACITY(ctx, IUI_DETAIL_STRING_BUFFER);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    iui_text(ctx, IUI_ALIGN_LEFT, "%s", "short");
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* A vector port that reports a path overflow */
static bool g_path_dropped;

static void path_nop(float x, float y, void *user)
{
    (void) x, (void) y, (void) user;
}

static void path_nop3(float x1,
                      float y1,
                      float x2,
                      float y2,
                      float x3,
                      float y3,
                      void *user)
{
    (void) x1, (void) y1, (void) x2, (void) y2, (void) x3, (void) y3;
    (void) user;
}

static void path_stroke_nop(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
}

static bool path_take_overflow(void *user)
{
    (void) user;
    bool dropped = g_path_dropped;
    g_path_dropped = false;
    return dropped;
}

static void test_capacity_path_points(void)
{
    TEST(capacity_path_points);
    static const iui_vector_t vector = {
        .path_move = path_nop,
        .path_line = path_nop,
        .path_curve = path_nop3,
        .path_stroke = path_stroke_nop,
        .path_overflowed = path_take_overflow,
    };
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.0f,
        .renderer = {.draw_box = mock_draw_box, .set_clip_rect = mock_set_clip},
        .vector = &vector,
    };
    iui_context *ctx = iui_init(&config);
    ASSERT_NOT_NULL(ctx);

    /* The port reports nothing while its path buffer holds every point */
    g_path_dropped = false;
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0));
    iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
    ASSERT_STATUS_OK(ctx);

    /* The flag the port set is taken by the next stroke, once */
    g_path_dropped = true;
    iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
    ASSERT_CAPACITY(ctx, IUI_DETAIL_PATH_POINTS);
    ASSERT_FALSE(g_path_dropped);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0));
    iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_NAVIGATION)
/* Widget capacities that come from the MD3 spec: actions, segments, labels */
static void test_capacity_appbar_actions(void)
{
    TEST(capacity_appbar_actions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    iui_top_app_bar(ctx, "Title", IUI_APPBAR_SMALL, 0.f);
    for (int i = 0; i < IUI_APPBAR_MAX_ACTIONS; i++)
        iui_top_app_bar_action(ctx, "search");
    ASSERT_EQ(ctx->appbar.action_count, IUI_APPBAR_MAX_ACTIONS);
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_top_app_bar_action(ctx, "search"));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_APPBAR_ACTIONS);
    ASSERT_EQ(ctx->appbar.action_count, IUI_APPBAR_MAX_ACTIONS);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    iui_top_app_bar(ctx, "Title", IUI_APPBAR_SMALL, 0.f);
    iui_top_app_bar_action(ctx, "search");
    ASSERT_EQ(ctx->appbar.action_count, 1);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_OVERLAY)
static void test_capacity_dialog_actions(void)
{
    TEST(capacity_dialog_actions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_fullscreen_dialog_state dialog = {0};
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    for (int i = 0; i < IUI_FULLSCREEN_DIALOG_MAX_ACTIONS; i++)
        iui_overlay_item(
            ctx,
            &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                   .state = &dialog},
            &(iui_overlay_item_t) {.text = "Save"});
    ASSERT_EQ(dialog.action_count, IUI_FULLSCREEN_DIALOG_MAX_ACTIONS);
    ASSERT_STATUS_OK(ctx);
    ASSERT_FALSE(iui_overlay_item(
        ctx,
        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                               .state = &dialog},
        &(iui_overlay_item_t) {.text = "Save"}));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_DIALOG_ACTIONS);
    ASSERT_EQ(dialog.action_count, IUI_FULLSCREEN_DIALOG_MAX_ACTIONS);
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    iui_end_frame(ctx);

    iui_begin_frame(ctx, 0.016f);
    ASSERT_STATUS_OK(ctx);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_item(
        ctx,
        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                               .state = &dialog},
        &(iui_overlay_item_t) {.text = "Save"});
    ASSERT_EQ(dialog.action_count, 1);
    ASSERT_STATUS_OK(ctx);
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* A full-screen surface ended with a clip still pushed reports it, and the clip
 * stack is back to what it was when the surface began
 */
static void test_misuse_surface_leaked_clip(void)
{
    TEST(misuse_surface_leaked_clip);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_fullscreen_dialog_state dialog = {0};
    iui_overlay_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .title = "Edit"});

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    ASSERT_TRUE(iui_push_clip(ctx, (iui_rect_t) {10, 10, 50, 50}));
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
    ASSERT_EQ(ctx->clip.depth, 0);
    iui_end_frame(ctx);

    /* A balanced surface reports nothing */
    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
                                    .state = &dialog});
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_BASIC)
static void test_capacity_segments(void)
{
    TEST(capacity_segments);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    const char *entries[IUI_SEGMENTED_MAX_SEGMENTS + 1] = {"a", "b", "c",
                                                           "d", "e", "f"};
    uint32_t selected = 0;
    iui_segmented(ctx, entries, IUI_SEGMENTED_MAX_SEGMENTS, &selected);
    ASSERT_STATUS_OK(ctx);
    /* Fewer than the minimum is a bad argument, not a capacity */
    iui_segmented(ctx, entries, IUI_SEGMENTED_MIN_SEGMENTS - 1, &selected);
    ASSERT_STATUS_OK(ctx);
    int draws = g_draw_box_calls;
    iui_segmented(ctx, entries, IUI_SEGMENTED_MAX_SEGMENTS + 1, &selected);
    ASSERT_CAPACITY(ctx, IUI_DETAIL_SEGMENTS);
    ASSERT_EQ(g_draw_box_calls, draws);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    iui_segmented(ctx, entries, IUI_SEGMENTED_MAX_SEGMENTS, &selected);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_OVERLAY)
static void test_capacity_dialog_label(void)
{
    TEST(capacity_dialog_label);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* The button text buffer holds 63 bytes and a terminator */
    char buttons[80];
    memset(buttons, 'b', sizeof(buttons));
    iui_dialog_state dialog = {0};

    buttons[63] = '\0';
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "T",
                                                 .message = "M",
                                                 .buttons = buttons});
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);

    buttons[63] = 'b';
    buttons[64] = '\0';
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "T",
                                                 .message = "M",
                                                 .buttons = buttons});
    iui_begin_frame(ctx, 0.016f);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    ASSERT_CAPACITY(ctx, IUI_DETAIL_DIALOG_LABEL);
    iui_end_frame(ctx);

    /* A dialog with more than the cached label widths is not an error */
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                            .state = &dialog,
                                            .title = "T",
                                            .message = "M",
                                            .buttons = "a;b;c;d;e;f;g;h;i;j"});
    iui_begin_frame(ctx, 0.016f);
    ASSERT_STATUS_OK(ctx);
    iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                  .state = &dialog,
                                                  .screen_w = 800.f,
                                                  .screen_h = 600.f});
    ASSERT_STATUS_OK(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

/* The MD3 checker keeps the first IUI_MD3_MAX_TRACKED records only; a
 * diagnostic table, so running past it is not an error. Every component is
 * still checked and counted.
 */
#ifdef IUI_MD3_RUNTIME_VALIDATION
#if defined(CONFIG_MODULE_BASIC)
static void test_md3_tracking_limit_is_not_an_error(void)
{
    TEST(md3_tracking_limit_is_not_an_error);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    /* Disabled sliders: they are tracked but not in the focus order, which a
     * small preset would overflow (a different, reported, limit)
     */
    const iui_slider_options disabled = {.disabled = true};
    for (int i = 0; i < IUI_MD3_MAX_TRACKED + 8; i++) {
        test_slider_value(ctx, 50.f, 0.f, 100.f, 1.f, &disabled);
        iui_newline(ctx);
    }
    ASSERT_EQ(ctx->md3.count, IUI_MD3_MAX_TRACKED);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_STATUS_OK(ctx);
    free(buffer);
    PASS();
}
#endif
#endif

#if IUI_TEXT_CACHE_SIZE > 0
/* The text cache evicts when full: normal operation, never a status */
static void test_text_cache_eviction_is_not_an_error(void)
{
    TEST(text_cache_eviction_is_not_an_error);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);
    iui_text_cache_enable(ctx, true);
    char label[24];
    for (int i = 0; i < 3 * IUI_TEXT_CACHE_SIZE; i++) {
        snprintf(label, sizeof(label), "cache %d", i);
        iui_get_text_width(ctx, label);
    }
    ASSERT_EQ(ctx->text_cache.count, IUI_TEXT_CACHE_SIZE);
    ASSERT_STATUS_OK(ctx);

    /* A text longer than a cache key is measured, not cached */
    char longer[IUI_TEXT_CACHE_KEY_SIZE + 8];
    memset(longer, 'x', sizeof(longer) - 1);
    longer[sizeof(longer) - 1] = '\0';
    ASSERT_TRUE(iui_get_text_width(ctx, longer) > 0.f);
    ASSERT_EQ(ctx->text_cache.count, IUI_TEXT_CACHE_SIZE);
    ASSERT_STATUS_OK(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_STATUS_OK(ctx);
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_SEARCH)
/* Typing into a full search query stops at the buffer end: a user input limit,
 * not an application error
 */
static void test_search_query_limit_is_not_an_error(void)
{
    TEST(search_query_limit_is_not_an_error);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    static iui_search_view_state search;
    iui_overlay_open(ctx,
                     &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                            .state = &search});

    for (int f = 0; f < IUI_SEARCH_QUERY_SIZE + 8; f++) {
        test_char(ctx, 'a');
        iui_begin_frame(ctx, 1.0f / 60.0f);
        ASSERT_TRUE(iui_overlay_begin(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                        .state = &search,
                                        .screen_w = 800.f,
                                        .screen_h = 600.f,
                                        .placeholder = "Find"}));
        iui_overlay_end(ctx,
                        &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SEARCH_VIEW,
                                               .state = &search});
        iui_end_frame(ctx);
        ASSERT_STATUS_OK(ctx);
    }
    ASSERT_EQ(strlen(search.query), IUI_SEARCH_QUERY_SIZE - 1);
    free(buffer);
    PASS();
}

/* A search view body that leaves a clip open, or pops the view's own, is
 * reported, and the clip stack is the caller's again once the view ends
 */
static void test_search_view_end_reports_leaked_clips(void)
{
    TEST(search_view_end_reports_leaked_clips);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    static iui_search_view_state search;
    iui_overlay_opts_t opts = {.kind = IUI_OVERLAY_SEARCH_VIEW,
                               .state = &search,
                               .screen_w = 800.f,
                               .screen_h = 600.f};
    iui_overlay_open(ctx, &opts);

    for (int leak = 0; leak < 3; leak++) {
        iui_begin_frame(ctx, 1.0f / 60.0f);
        ASSERT_TRUE(iui_overlay_begin(ctx, &opts));
        ASSERT_STATUS_OK(ctx);
        if (leak == 1)
            ASSERT_TRUE(iui_push_clip(ctx, (iui_rect_t) {10, 10, 50, 50}));
        else if (leak == 2)
            iui_pop_clip(ctx);
        iui_overlay_end(ctx, &opts);
        if (leak == 0) {
            ASSERT_STATUS_OK(ctx);
        } else {
            ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
        }
        ASSERT_EQ(ctx->clip.depth, 0);
        iui_end_frame(ctx);
        if (leak == 0)
            ASSERT_STATUS_OK(ctx);
    }
    free(buffer);
    PASS();
}
#endif

#if defined(CONFIG_MODULE_CONTAINER)
/* A viewport with no height is not rejected: it begins, clips everything and
 * needs its end, which restores the clip stack and the region
 */
static void test_scroll_zero_height_viewport(void)
{
    TEST(scroll_zero_height_viewport);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    int depth = ctx->clip.depth;

    /* An explicit 0 means the layout height, so take it with a negative size
     * that leaves nothing
     */
    iui_rect_t vp;
    ASSERT_TRUE(iui_scroll_begin(ctx, &scroll, 0.f, -ctx->layout.height, &vp));
    ASSERT_STATUS_OK(ctx);
    ASSERT_TRUE(vp.width > 0.f);
    ASSERT_EQ(vp.height, 0.f);
    ASSERT_TRUE(ctx->active_scroll == &scroll);
    ASSERT_EQ(ctx->clip.depth, depth + 1);
    ASSERT_FALSE(iui_scroll_end(ctx, &scroll)); /* nothing to scroll */
    ASSERT_STATUS_OK(ctx);
    ASSERT_TRUE(ctx->active_scroll == NULL);
    ASSERT_EQ(ctx->clip.depth, depth);

    /* The window then ends without a complaint */
    iui_end_window(ctx);
    ASSERT_STATUS_OK(ctx);
    free(buffer);
    PASS();
}

/* A begin with no width left is not a rejection: true and a viewport of no
 * width, which tells it from the empty rect of a failed call
 */
static void test_scroll_zero_width_viewport(void)
{
    TEST(scroll_zero_width_viewport);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state scroll = {0};
    int depth = ctx->clip.depth;
    iui_rect_t vp = {1, 2, 3, 4};

    ASSERT_TRUE(iui_scroll_begin(ctx, &scroll, -ctx->layout.width, 50.f, &vp));
    ASSERT_STATUS_OK(ctx);
    ASSERT_EQ(vp.width, 0.f);
    ASSERT_EQ(vp.height, 50.f);
    ASSERT_TRUE(ctx->active_scroll == &scroll);
    ASSERT_EQ(ctx->clip.depth, depth + 1);
    iui_scroll_end(ctx, &scroll);
    ASSERT_TRUE(ctx->active_scroll == NULL);
    ASSERT_EQ(ctx->clip.depth, depth);

    /* The output is optional */
    ASSERT_TRUE(iui_scroll_begin(ctx, &scroll, -ctx->layout.width, 50.f, NULL));
    iui_scroll_end(ctx, &scroll);

    iui_end_window(ctx);
    ASSERT_STATUS_OK(ctx);
    free(buffer);
    PASS();
}

/* A full clip stack rejects the begin by itself: false and an empty rect, the
 * caller's scroll position and the wheel input untouched, whether or not the
 * frame already holds an error
 */
static void test_scroll_clip_stack_full(void)
{
    TEST(scroll_clip_stack_full);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    /* An earlier error of the frame: a nested begin */
    iui_scroll_state outer = {0}, inner = {0};
    ASSERT_TRUE(iui_scroll_begin(ctx, &outer, 0.f, 100.f, NULL));
    ASSERT_FALSE(iui_scroll_begin(ctx, &inner, 0.f, 50.f, NULL));
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_NESTED_SCROLL);
    iui_scroll_end(ctx, &outer);

    int room = IUI_CLIP_STACK_SIZE - ctx->clip.depth;
    iui_rect_t clip = {10, 10, 100, 100};
    for (int i = 0; i < room; i++)
        ASSERT_TRUE(iui_push_clip(ctx, clip));

    /* Far past the end of the content, with the wheel over the viewport */
    iui_scroll_state scroll = {.content_w = 0.f,
                               .content_h = 300.f,
                               .scroll_x = 7.f,
                               .scroll_y = 9000.f};
    ctx->mouse_pos = (iui_vec2) {ctx->layout.x + 5.f, ctx->layout.y + 5.f};
    ctx->scroll_wheel_dx = 3.f;
    ctx->scroll_wheel_dy = 4.f;
    float layout_x = ctx->layout.x, layout_y = ctx->layout.y;
    float layout_w = ctx->layout.width;

    iui_rect_t vp = {1, 2, 3, 4};
    ASSERT_FALSE(iui_scroll_begin(ctx, &scroll, 0.f, 100.f, &vp));
    ASSERT_EQ(vp.width, 0.f);
    ASSERT_EQ(vp.height, 0.f);
    ASSERT_TRUE(ctx->active_scroll == NULL);
    ASSERT_EQ(ctx->clip.depth, IUI_CLIP_STACK_SIZE);
    ASSERT_EQ(scroll.scroll_x, 7.f);
    ASSERT_EQ(scroll.scroll_y, 9000.f);
    ASSERT_EQ(ctx->scroll_wheel_dx, 3.f);
    ASSERT_EQ(ctx->scroll_wheel_dy, 4.f);
    ASSERT_EQ(ctx->layout.x, layout_x);
    ASSERT_EQ(ctx->layout.y, layout_y);
    ASSERT_EQ(ctx->layout.width, layout_w);
    ASSERT_EQ(vp.x, 0.f);
    ASSERT_EQ(vp.y, 0.f);

    /* On a frame with no earlier error the status names the full stack */
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    for (int i = ctx->clip.depth; i < IUI_CLIP_STACK_SIZE; i++)
        ASSERT_TRUE(iui_push_clip(ctx, clip));
    ASSERT_FALSE(iui_scroll_begin(ctx, &scroll, 0.f, 100.f, NULL));
    ASSERT_CAPACITY(ctx, IUI_DETAIL_CLIP_STACK);
    ASSERT_EQ(scroll.scroll_y, 9000.f);

    free(buffer);
    PASS();
}

/* Caller errors: a status and no effect, in debug and release alike */
static void test_misuse_scroll_and_grid(void)
{
    TEST(misuse_scroll_and_grid);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    iui_scroll_state outer = {0}, inner = {0};
    iui_rect_t vp;
    ASSERT_TRUE(iui_scroll_begin(ctx, &outer, 0.f, 100.f, &vp));
    ASSERT_TRUE(vp.width > 0.f);
    ASSERT_STATUS_OK(ctx);
    int depth = ctx->clip.depth;
    ASSERT_FALSE(iui_scroll_begin(ctx, &inner, 0.f, 50.f, &vp));
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_NESTED_SCROLL);
    ASSERT_EQ(vp.width, 0.f);
    ASSERT_TRUE(ctx->active_scroll == &outer);
    ASSERT_EQ(ctx->clip.depth, depth);
    ASSERT_FALSE(iui_scroll_end(ctx, &inner));
    iui_scroll_end(ctx, &outer);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_FALSE(
        iui_scroll_begin(ctx, &outer, ctx->layout.width + 100.f, 100.f, &vp));
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_SCROLL_WIDTH);
    ASSERT_TRUE(ctx->active_scroll == NULL);
    ASSERT_EQ(vp.width, 0.f);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_FALSE(iui_scroll_begin(ctx, &outer, NAN, 100.f, &vp));
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_SCROLL_WIDTH);
    ASSERT_TRUE(ctx->active_scroll == NULL);
    iui_end_window(ctx);

    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_FALSE(
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                    .cols = 4,
                                                    .cell_w = ctx->layout.width,
                                                    .cell_h = 24.f,
                                                    .pad = 4.f}));
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_GRID_WIDTH);
    ASSERT_FALSE(ctx->in_grid);
    iui_end_window(ctx);

    /* The same grid fits once it is narrower */
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                .cols = 2,
                                                .cell_w = 40.f,
                                                .cell_h = 24.f,
                                                .pad = 4.f});
    ASSERT_TRUE(ctx->in_grid);
    ASSERT_STATUS_OK(ctx);
    iui_layout_end(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}
#endif

/* @inner begun while @outer is open is refused and reported, and @outer stays
 * the open layout, in a frame of its own
 */
static bool nested_is_refused(iui_context *ctx,
                              const iui_layout_opts_t *outer,
                              const iui_layout_opts_t *inner)
{
    bool ok =
        next_frame_is_clean(ctx) &&
        iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0) &&
        iui_layout_begin(ctx, outer) && !iui_layout_begin(ctx, inner) &&
        iui_get_status(ctx) == IUI_ERR_MISUSE &&
        iui_get_status_detail(ctx) == IUI_DETAIL_NESTED_LAYOUT &&
        ctx->in_grid == (outer->kind == IUI_LAYOUT_GRID) &&
        ctx->table == (outer->kind == IUI_LAYOUT_TABLE ? outer->table : NULL);
    iui_layout_end(ctx);
    ok = ok && !ctx->in_grid && ctx->table == NULL;
    iui_end_window(ctx);
    return ok;
}

static void test_misuse_nested_grid_and_table(void)
{
    TEST(misuse_nested_grid_and_table);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    float widths[2] = {40.f, 40.f};
    iui_table_state outer_table = {0}, inner_table = {0};
    iui_layout_opts_t grid = {.kind = IUI_LAYOUT_GRID,
                              .cols = 2,
                              .cell_w = 40.f,
                              .cell_h = 24.f,
                              .pad = 4.f};
    iui_layout_opts_t table = {.kind = IUI_LAYOUT_TABLE,
                               .table = &outer_table,
                               .cols = 2,
                               .widths = widths};
    iui_layout_opts_t table2 = table;
    table2.table = &inner_table;

    iui_end_window(ctx);
    ASSERT_TRUE(nested_is_refused(ctx, &grid, &grid));
    ASSERT_TRUE(nested_is_refused(ctx, &grid, &table));
    ASSERT_TRUE(nested_is_refused(ctx, &table, &grid));
    ASSERT_TRUE(nested_is_refused(ctx, &table, &table2));

    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER)
static void test_misuse_unbalanced_at_window_and_frame_end(void)
{
    TEST(misuse_unbalanced_at_window_and_frame_end);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = begin_tall(buffer);
    ASSERT_NOT_NULL(ctx);

    /* Abandoned scroll region */
    iui_scroll_state scroll = {0};
    iui_scroll_begin(ctx, &scroll, 0.f, 100.f, NULL);
    iui_end_window(ctx);
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_SCROLL);
    ASSERT_TRUE(ctx->active_scroll == NULL);
    ASSERT_EQ(ctx->clip.depth, 0);

    /* Extra clip */
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    ASSERT_TRUE(iui_push_clip(ctx, (iui_rect_t) {10, 10, 50, 50}));
    iui_end_window(ctx);
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
    ASSERT_EQ(ctx->clip.depth, 0);

    /* Leaked input layer */
    ASSERT_TRUE(next_frame_is_clean(ctx));
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    int layer = 0;
    ASSERT_TRUE(iui_push_layer(ctx, &layer));
    iui_end_window(ctx);
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_LAYER);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0); /* the leaked layer is gone */
    iui_end_frame(ctx);

    /* Clip and layer leaked across the frame boundary */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_STATUS_OK(ctx);
    ASSERT_TRUE(iui_push_clip(ctx, (iui_rect_t) {0, 0, 5, 5}));
    iui_end_frame(ctx);
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_CLIP);
    ASSERT_EQ(ctx->clip.depth, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    layer = 0;
    ASSERT_TRUE(iui_push_layer(ctx, &layer));
    iui_end_frame(ctx);
    ASSERT_STATUS(ctx, IUI_ERR_MISUSE, IUI_DETAIL_UNBALANCED_LAYER);
    ASSERT_EQ(ctx->input_layer.layer_depth, 0);

    /* A balanced frame is clean */
    iui_begin_frame(ctx, 1.0f / 60.0f);
    ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 400, 2000, 0));
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_STATUS_OK(ctx);
    free(buffer);
    PASS();
}
#endif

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
#if defined(CONFIG_MODULE_INPUT)
    test_textfield_tracking_overflow();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_slider_tracking_overflow();
#endif
    test_focusable_overflow();
    test_status_semantics();
    test_capacity_windows();
    test_capacity_box();
    test_capacity_table_cols();
    test_capacity_clip_and_id_stacks();
    test_capacity_input_layers();
    test_capacity_blocking_regions();
    test_capacity_focus_and_frame_ids();
    test_capacity_modal_depth();
    test_capacity_string_buffer();
#if defined(CONFIG_MODULE_NAVIGATION)
    test_capacity_appbar_actions();
#endif
#if defined(CONFIG_MODULE_OVERLAY)
    test_capacity_dialog_actions();
    test_misuse_surface_leaked_clip();
#endif
#if defined(CONFIG_MODULE_BASIC)
    test_capacity_segments();
#endif
#if defined(CONFIG_MODULE_OVERLAY)
    test_capacity_dialog_label();
#endif
#ifdef IUI_MD3_RUNTIME_VALIDATION
#if defined(CONFIG_MODULE_BASIC)
    test_md3_tracking_limit_is_not_an_error();
#endif
#endif
    test_capacity_path_points();
#if IUI_TEXT_CACHE_SIZE > 0
    test_text_cache_eviction_is_not_an_error();
#endif
#if defined(CONFIG_MODULE_SEARCH)
    test_search_query_limit_is_not_an_error();
    test_search_view_end_reports_leaked_clips();
#endif
#if defined(CONFIG_MODULE_CONTAINER)
    test_scroll_zero_height_viewport();
    test_scroll_zero_width_viewport();
    test_scroll_clip_stack_full();
    test_misuse_scroll_and_grid();
#endif
    test_misuse_nested_grid_and_table();
#if defined(CONFIG_MODULE_CONTAINER)
    test_misuse_unbalanced_at_window_and_frame_end();
#endif

    SECTION_END();
}
