/*
 * Toolbar Tests
 *
 * Docked and floating toolbars drawn through IUI_NAV_TOOLBAR.
 */

#include "common.h"

/* The last box drawn in the bar color: its rect and radius */
static iui_rect_t g_bar;
static float g_bar_radius;
static int g_bar_boxes, g_other_boxes;
static uint32_t g_bar_color;

static void capture_bar(iui_rect_t rect, float r, uint32_t color, void *user)
{
    (void) user;
    if (color == g_bar_color) {
        g_bar = rect;
        g_bar_radius = r;
        g_bar_boxes++;
    } else {
        g_other_boxes++;
    }
}

/* One frame of a toolbar with three actions; results go to @hit, the clip depth
 * inside the bar to @depth. A click at (@x, @y) is applied when @x >= 0.
 */
static void toolbar_frame(iui_context *ctx,
                          iui_toolbar_state *tb,
                          int total_items,
                          float x,
                          float y,
                          bool hit[3],
                          int *depth)
{
    if (x >= 0.f) {
        test_mouse_pos(ctx, x, y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    }
    iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR,
                          .state = tb,
                          .x = 0.f,
                          .y = 200.f,
                          .size = 400.f,
                          .total_items = total_items};
    static const char *const icons[3] = {"edit", "share", "delete"};
    g_bar_boxes = g_other_boxes = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_nav_begin(ctx, &nav);
    *depth = ctx->clip.depth;
    for (int i = 0; i < 3; i++)
        hit[i] = iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = icons[i]});
    iui_nav_end(ctx, &nav);
    iui_end_frame(ctx);
    if (x >= 0.f)
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
}

static void test_toolbar_docked(void)
{
    TEST(toolbar_docked);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    g_bar_color = ctx->colors.surface_container;
    ctx->renderer.draw_box = capture_bar;

    iui_toolbar_state tb = {0};
    bool hit[3];
    int depth;
    test_mouse_pos(ctx, 5.f, 5.f);
    toolbar_frame(ctx, &tb, 3, -1.f, 0.f, hit, &depth);
    ASSERT_EQ(g_bar_boxes, 1);
    ASSERT_NEAR(g_bar.x, 0.f, 0.01f);
    ASSERT_NEAR(g_bar.y, 200.f, 0.01f);
    ASSERT_NEAR(g_bar.width, 400.f, 0.01f);
    ASSERT_NEAR(g_bar.height, IUI_TOOLBAR_HEIGHT, 0.01f);
    ASSERT_NEAR(g_bar_radius, 0.f, 0.01f);
    ASSERT_EQ(g_other_boxes, 0); /* flat: no shadow; icons are lines */
    ASSERT_EQ(depth, 1);
    ASSERT_EQ(ctx->clip.depth, 0);
    ASSERT_FALSE(tb.clipped);
    ASSERT_EQ(tb.action_count, 3);

    /* Three cells of 80dp (the widest), centered in 400dp: the press over the
     * third one acts
     */
    float cell = 48.f + IUI_TOOLBAR_DOCKED_MAX_GAP,
          cy = 200.f + IUI_TOOLBAR_HEIGHT * 0.5f;
    float left = (400.f - 3.f * cell) * 0.5f;
    toolbar_frame(ctx, &tb, 3, left + 2.f * cell + 24.f, cy, hit, &depth);
    ASSERT_FALSE(hit[0] || hit[1]);
    ASSERT_TRUE(hit[2]);

    /* Without a count the actions pack 16dp from the left, 52dp apart */
    toolbar_frame(ctx, &tb, 0, IUI_TOOLBAR_DOCKED_PADDING + 52.f + 24.f, cy,
                  hit, &depth);
    ASSERT_TRUE(hit[1]);
    ASSERT_FALSE(hit[0] || hit[2]);

    free(buffer);
    PASS();
}

static void test_toolbar_floating(void)
{
    TEST(toolbar_floating);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    g_bar_color = ctx->colors.surface_container;
    ctx->renderer.draw_box = capture_bar;

    iui_toolbar_state tb = {.floating = true};
    bool hit[3];
    int depth;
    test_mouse_pos(ctx, 5.f, 5.f);
    toolbar_frame(ctx, &tb, 3, -1.f, 0.f, hit, &depth);

    /* A round pill as wide as its three actions, centered in 400dp, with a
     * shadow under it
     */
    float w = 2.f * IUI_TOOLBAR_PADDING + 3.f * 48.f + 2.f * 4.f;
    ASSERT_EQ(g_bar_boxes, 1);
    ASSERT_NEAR(g_bar.width, w, 0.01f);
    ASSERT_NEAR(g_bar.x, (400.f - w) * 0.5f, 0.01f);
    ASSERT_NEAR(g_bar.height, IUI_TOOLBAR_HEIGHT, 0.01f);
    ASSERT_NEAR(g_bar_radius, IUI_TOOLBAR_HEIGHT * 0.5f, 0.01f);
#ifdef CONFIG_FEATURE_SHADOWS
    ASSERT_TRUE(g_other_boxes > 0);
#endif

    /* Actions sit 48dp wide and 4dp apart from the left padding */
    float cy = 200.f + IUI_TOOLBAR_HEIGHT * 0.5f;
    float x0 = g_bar.x + IUI_TOOLBAR_PADDING;
    toolbar_frame(ctx, &tb, 3, x0 + 52.f + 24.f, cy, hit, &depth);
    ASSERT_TRUE(hit[1]);
    ASSERT_FALSE(hit[0] || hit[2]);

    /* The gap between two actions is no action */
    toolbar_frame(ctx, &tb, 3, x0 + 50.f, cy, hit, &depth);
    ASSERT_FALSE(hit[0] || hit[1] || hit[2]);

    free(buffer);
    PASS();
}

static void test_toolbar_ignores_other_items(void)
{
    TEST(toolbar_ignores_other_items);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_toolbar_state tb = {0};
    iui_nav_opts_t nav = {
        .kind = IUI_NAV_TOOLBAR, .state = &tb, .size = 400.f, .total_items = 2};
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_TRUE(iui_nav_begin(ctx, &nav));
    ASSERT_FALSE(iui_nav_item(
        ctx, &nav,
        &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = "add"}));
    ASSERT_FALSE(iui_nav_item(
        ctx, &nav, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER}));
    ASSERT_FALSE(iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = NULL}));
    ASSERT_EQ(tb.action_count, 0);
    iui_nav_end(ctx, &nav);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

void run_toolbar_tests(void)
{
    SECTION_BEGIN("Toolbar");
    test_toolbar_docked();
    test_toolbar_floating();
    test_toolbar_ignores_other_items();
    SECTION_END();
}
