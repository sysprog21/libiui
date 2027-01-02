/*
 * Navigation Component Tests
 *
 * Tests for:
 * - Navigation Bar (iui_nav_bar_*)
 * - Navigation Drawer (iui_nav_drawer_*)
 * - Navigation Rail (iui_nav_rail_*)
 */

#include "common.h"

/* Navigation Bar Tests */

static void test_nav_bar_basic(void)
{
    TEST(nav_bar_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();

    static iui_nav_bar_state bar = {0};

    /* Begin navigation bar with 3 items */
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar,
                                          .x = 0,
                                          .y = 220,
                                          .size = 400,
                                          .total_items = 3});

    /* Verify state was initialized */
    ASSERT_EQ(bar.item_count, 0);
    ASSERT_EQ(bar.total_items, 3);
    ASSERT_NEAR(bar.width, 400.f, 0.1f);

    /* Add items */
    bool clicked1 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    ASSERT_EQ(bar.item_count, 1);

    bool clicked2 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
    ASSERT_EQ(bar.item_count, 2);

    bool clicked3 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {
            .icon = "settings", .label = "Settings", .index = 2});
    ASSERT_EQ(bar.item_count, 3);

    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar});

    /* Verify draw calls were made (background + items) */
    ASSERT_TRUE(g_draw_box_calls > 0);

    /* Initial state - nothing clicked */
    ASSERT_FALSE(clicked1);
    ASSERT_FALSE(clicked2);
    ASSERT_FALSE(clicked3);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_nav_bar_selection(void)
{
    TEST(nav_bar_selection);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static iui_nav_bar_state bar = {0};
    bar.selected = 1; /* Pre-select second item */

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar,
                                          .x = 0,
                                          .y = 220,
                                          .size = 400,
                                          .total_items = 3});

    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
    iui_nav_item(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
                 &(iui_nav_item_t) {
                     .icon = "settings", .label = "Settings", .index = 2});

    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar});

    /* Verify selected state persists */
    ASSERT_EQ(bar.selected, 1);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_nav_bar_item_width_calculation(void)
{
    TEST(nav_bar_item_width);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Test with different item counts */
    static iui_nav_bar_state bar3 = {0};
    static iui_nav_bar_state bar5 = {0};

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* 3 items - each should be 400/3 = 133.3 pixels wide */
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar3,
                                          .x = 0,
                                          .y = 100,
                                          .size = 300,
                                          .total_items = 3});
    ASSERT_EQ(bar3.total_items, 3);
    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar3});

    /* 5 items - each should be 400/5 = 80 pixels wide */
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar5,
                                          .x = 0,
                                          .y = 180,
                                          .size = 400,
                                          .total_items = 5});
    ASSERT_EQ(bar5.total_items, 5);
    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar5});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_nav_bar_click_detection(void)
{
    TEST(nav_bar_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static iui_nav_bar_state bar = {0};

    /* Simulate click on second item. For 3 items at width 300, each item is
     * 100px wide. Item 0: 0-100, Item 1: 100-200, Item 2: 200-300
     */
    test_mouse_pos(ctx, 150.f, 230.f); /* Middle of item 1 */
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar,
                                          .x = 0,
                                          .y = 220,
                                          .size = 300,
                                          .total_items = 3});

    bool c0 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    bool c1 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
    bool c2 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {
            .icon = "settings", .label = "Settings", .index = 2});

    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar});

    /* Second item should have been clicked */
    ASSERT_FALSE(c0);
    ASSERT_TRUE(c1);
    ASSERT_FALSE(c2);

    /* Selection should update */
    ASSERT_EQ(bar.selected, 1);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Press at (@x, 230) on a 200px bar of five items; returns the item clicked, or
 * -1
 */
static int narrow_nav_bar_press(iui_context *ctx, float x)
{
    iui_nav_bar_state bar = {.selected = -1};
    static const char *icons[] = {"home", "search", "settings", "add", "edit"};
    int clicked = -1;
    test_mouse_pos(ctx, x, 230.f);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar,
                                          .x = 0,
                                          .y = 220,
                                          .size = 200,
                                          .total_items = 5});
    for (int i = 0; i < 5; i++)
        if (iui_nav_item(ctx,
                         &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
                         &(iui_nav_item_t) {
                             .icon = icons[i], .label = NULL, .index = i}))
            clicked = i;
    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_end_frame(ctx);
    return clicked;
}

/* Items of a bar too narrow for them share its width instead of spilling past
 * its end: the last item is inside the bar and nothing right of it clicks
 */
static void test_nav_bar_items_stay_in_bar(void)
{
    TEST(nav_bar_items_stay_in_bar);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    ASSERT_EQ(narrow_nav_bar_press(ctx, 190.f), 4);
    ASSERT_EQ(narrow_nav_bar_press(ctx, 280.f), -1);

    free(buffer);
    PASS();
}

static void test_nav_bar_null_safety(void)
{
    TEST(nav_bar_null_safety);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    /* NULL context - should not crash */
    iui_nav_begin(NULL, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                           .state = NULL,
                                           .x = 0,
                                           .y = 0,
                                           .size = 100,
                                           .total_items = 3});

    static iui_nav_bar_state bar = {0};

    /* NULL state - should not crash */
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = NULL,
                                          .x = 0,
                                          .y = 0,
                                          .size = 100,
                                          .total_items = 3});

    /* NULL icon - should return false and not crash */
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar,
                                          .x = 0,
                                          .y = 0,
                                          .size = 100,
                                          .total_items = 3});
    bool result = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = NULL, .label = "Label", .index = 0});
    ASSERT_FALSE(result);
    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Navigation Drawer Tests */

static void test_nav_drawer_basic(void)
{
    TEST(nav_drawer_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();

    static iui_nav_drawer_state drawer = {0};
    drawer.open = true;

    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                          .state = &drawer,
                                          .x = 0,
                                          .y = 0,
                                          .size = 300});

    /* Add drawer items */
    bool clicked1 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    bool clicked2 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer},
        &(iui_nav_item_t) {.icon = "inbox", .label = "Inbox", .index = 1});

    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});

    /* Verify draw calls were made */
    ASSERT_TRUE(g_draw_box_calls > 0);

    /* Initial state - nothing clicked */
    ASSERT_FALSE(clicked1);
    ASSERT_FALSE(clicked2);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* A divider sits inside the drawer, between the items around it, and pushes the
 * next item down instead of drawing at the window's layout cursor.
 */
static void test_nav_drawer_divider_between_items(void)
{
    TEST(nav_drawer_divider_between_items);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *theme = iui_get_theme(ctx);

    iui_nav_drawer_state drawer = {
        .open = true, .anim_progress = 1.f, .selected = 1};
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 300, 300, 400, 300, 0);
    ASSERT_TRUE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0,
                                                      .y = 0,
                                                      .size = 600}));
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    g_box_log_count = 0;
    iui_nav_item(ctx,
                 &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer},
                 &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER});
    iui_rect_t divider = test_last_box_of(theme->outline_variant);
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer},
        &(iui_nav_item_t) {.icon = "inbox", .label = "Inbox", .index = 1});
    iui_rect_t second = test_last_box_of(theme->secondary_container);
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    float first_bottom = IUI_NAV_DRAWER_PADDING_H + IUI_NAV_DRAWER_ITEM_HEIGHT;
    ASSERT_TRUE(divider.width > 0.f);
    ASSERT_TRUE(divider.x >= 0.f && divider.x < IUI_NAV_DRAWER_WIDTH);
    ASSERT_TRUE(divider.y > first_bottom);
    ASSERT_TRUE(second.y > divider.y + divider.height);

    free(buffer);
    PASS();
}

static void test_nav_drawer_closed(void)
{
    TEST(nav_drawer_closed);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();

    static iui_nav_drawer_state drawer = {0};
    drawer.open = false; /* Drawer is closed */

    int initial_box_calls = g_draw_box_calls;

    /* A closed drawer refuses to begin, and its items are left out */
    if (iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                              .state = &drawer,
                                              .x = 0,
                                              .y = 0,
                                              .size = 300})) {
        iui_nav_item(
            ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer},
            &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
        iui_nav_end(
            ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    }

    /* A closed drawer draws nothing */
    ASSERT_EQ(g_draw_box_calls, initial_box_calls);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Navigation Rail Tests */

static void test_nav_rail_basic(void)
{
    TEST(nav_rail_basic);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    reset_counters();

    static iui_nav_rail_state rail = {0};

    iui_nav_begin(
        ctx,
        &(iui_nav_opts_t) {
            .kind = IUI_NAV_RAIL, .state = &rail, .x = 0, .y = 0, .size = 300});

    bool clicked1 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    bool clicked2 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
    bool clicked3 = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {
            .icon = "settings", .label = "Settings", .index = 2});

    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail});

    /* Verify draw calls were made */
    ASSERT_TRUE(g_draw_box_calls > 0);

    /* Initial state - nothing clicked */
    ASSERT_FALSE(clicked1);
    ASSERT_FALSE(clicked2);
    ASSERT_FALSE(clicked3);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Hover layers drawn while the pointer sweeps down a rail of three items */
static int rail_hover_layers(iui_context *ctx, int selected)
{
    iui_nav_rail_state rail = {.selected = selected};
    iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL, .state = &rail, .size = 300};
    uint32_t layer = test_hover_layer_color(ctx);
    int total = 0;
    for (int y = 0; y < 300; y += 6) {
        test_mouse_pos(ctx, 40.f, (float) y);
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        g_box_log_count = 0;
        iui_nav_begin(ctx, &nav);
        for (int i = 0; i < 3; i++)
            iui_nav_item(ctx, &nav,
                         &(iui_nav_item_t) {
                             .icon = "home", .label = "Item", .index = i});
        iui_nav_end(ctx, &nav);
        total += test_count_boxes_of(layer);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    return total;
}

/* A selected rail item has its indicator instead of a hover layer */
static void test_nav_rail_hover_skips_selected(void)
{
    TEST(nav_rail_hover_skips_selected);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    int none = rail_hover_layers(ctx, -1);
    int one = rail_hover_layers(ctx, 1);
    ASSERT_TRUE(one > 0);
    ASSERT_TRUE(none > one);

    free(buffer);
    PASS();
}

static void test_nav_rail_fab(void)
{
    TEST(nav_rail_fab);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static iui_nav_rail_state rail = {0};

    iui_nav_begin(
        ctx,
        &(iui_nav_opts_t) {
            .kind = IUI_NAV_RAIL, .state = &rail, .x = 0, .y = 0, .size = 300});

    /* Add FAB to rail */
    bool fab_clicked = iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = "add"});
    ASSERT_FALSE(fab_clicked); /* Not clicked initially */

    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});

    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail});

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_nav_rail_expanded(void)
{
    TEST(nav_rail_expanded);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    static iui_nav_rail_state rail = {0};
    rail.expanded = true; /* Expanded mode shows labels */

    iui_nav_begin(
        ctx,
        &(iui_nav_opts_t) {
            .kind = IUI_NAV_RAIL, .state = &rail, .x = 0, .y = 0, .size = 300});

    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});

    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail});

    /* Expanded state should persist */
    ASSERT_TRUE(rail.expanded);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Width the rail tracked for MD3 validation in one frame, expanded or not */
static float rail_width(iui_context *ctx, bool expanded)
{
    iui_nav_rail_state rail = {.expanded = expanded};
    iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL, .state = &rail, .size = 240};
    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    iui_nav_begin(ctx, &nav);
    iui_nav_item(ctx, &nav,
                 &(iui_nav_item_t) {.icon = "search", .label = "Search"});
    iui_nav_end(ctx, &nav);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    for (int i = 0; i < ctx->md3.count; i++) {
        if (ctx->md3.components[i].type == IUI_MD3_COMP_NAV_RAIL)
            return ctx->md3.components[i].bounds.width;
    }
    return -1.f;
}

/* A collapsed rail is the narrow icon column and an expanded one the wide rail
 * with labels beside the icons
 */
static void test_nav_rail_collapsed_and_expanded_widths(void)
{
    TEST(nav_rail_collapsed_and_expanded_widths);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    ASSERT_NEAR(rail_width(ctx, false), IUI_NAV_RAIL_WIDTH, 0.001f);
    ASSERT_NEAR(rail_width(ctx, true), IUI_NAV_RAIL_EXPANDED_WIDTH, 0.001f);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER)
/* One frame of the sheet or drawer @kind, open and fully shown, modal or not */
static void shown_frame(iui_context *ctx, iui_overlay_kind_t kind, bool modal)
{
    iui_bottom_sheet_state bottom = {
        .open = true, .modal = modal, .height = 140.f, .anim_progress = 1.f};
    iui_side_sheet_state side = {
        .open = true, .modal = modal, .width = 200.f, .anim_progress = 1.f};
    iui_nav_drawer_state drawer = {
        .open = true, .modal = modal, .height = 300.f, .anim_progress = 1.f};
    iui_overlay_opts_t o = {.kind = kind, .screen_w = 400.f, .screen_h = 300.f};
    o.state = kind == IUI_OVERLAY_BOTTOM_SHEET ? (void *) &bottom
              : kind == IUI_OVERLAY_SIDE_SHEET ? (void *) &side
                                               : (void *) &drawer;
    g_box_log_count = 0;
    iui_begin_frame(ctx, 0.016f);
    if (kind == IUI_OVERLAY_NAV_DRAWER) {
        iui_nav_opts_t nav = {
            .kind = IUI_NAV_DRAWER, .state = &drawer, .size = 300.f};
        if (iui_nav_begin(ctx, &nav))
            iui_nav_end(ctx, &nav);
    } else if (iui_overlay_begin(ctx, &o)) {
        iui_overlay_end(ctx, &o);
    }
    /* Release the modal a modal one took, for the next frame's fresh state */
    iui_overlay_close(ctx, &o);
    iui_end_frame(ctx);
}

/* Only a modal bottom sheet, side sheet or drawer dims the screen behind it */
static void test_sheets_and_drawer_scrim_only_when_modal(void)
{
    TEST(sheets_and_drawer_scrim_only_when_modal);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    const iui_overlay_kind_t kinds[] = {IUI_OVERLAY_BOTTOM_SHEET,
                                        IUI_OVERLAY_SIDE_SHEET,
                                        IUI_OVERLAY_NAV_DRAWER};
    for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
        shown_frame(ctx, kinds[i], false);
        ASSERT_FALSE(test_scrim_logged(400.f, 300.f));
        ASSERT_TRUE(g_box_log_count > 0); /* the surface itself is drawn */
        shown_frame(ctx, kinds[i], true);
        ASSERT_TRUE(test_scrim_logged(400.f, 300.f));
    }

    free(buffer);
    PASS();
}
#endif

/* Combined Navigation Tests */

static void test_nav_components_coexist(void)
{
    TEST(nav_components_coexist);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 800, 600, 0);

    /* Use multiple navigation components together */
    static iui_nav_rail_state rail = {0};
    static iui_nav_drawer_state drawer = {0};
    static iui_nav_bar_state bar = {0};

    /* Rail on left */
    iui_nav_begin(
        ctx,
        &(iui_nav_opts_t) {
            .kind = IUI_NAV_RAIL, .state = &rail, .x = 0, .y = 0, .size = 500});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail});

    /* Drawer (closed by default) */
    drawer.open = false;
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                          .state = &drawer,
                                          .x = 80,
                                          .y = 0,
                                          .size = 500});
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});

    /* Bar at bottom */
    iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR,
                                          .state = &bar,
                                          .x = 80,
                                          .y = 520,
                                          .size = 720,
                                          .total_items = 4});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "home", .label = "Home", .index = 0});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "inbox", .label = "Inbox", .index = 2});
    iui_nav_item(
        ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar},
        &(iui_nav_item_t) {.icon = "profile", .label = "Profile", .index = 3});
    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_BAR, .state = &bar});

    /* All should work without interference */

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Overlay Blocking Regression Tests */

/* Standard drawer and side sheet with a modal dialog inside: each surface
 * removes its own layer, so none leaks.
 */
static void test_nav_surfaces_dialog_inside_keep_layers_balanced(void)
{
    TEST(nav_surfaces_dialog_inside_keep_layers_balanced);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_nav_drawer_state drawer = {.open = true, .anim_progress = 1.f};
    iui_side_sheet_state sheet = {.open = true, .anim_progress = 1.f};
    iui_dialog_state dialog = {0};
    iui_overlay_open(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                 .state = &dialog,
                                                 .title = "Title",
                                                 .message = "Message",
                                                 .buttons = "OK"});

    for (int frame = 0; frame < IUI_MAX_INPUT_LAYERS + 2; frame++) {
        iui_begin_frame(ctx, 0.016f);
        if (iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                  .state = &drawer,
                                                  .x = 0.f,
                                                  .y = 0.f,
                                                  .size = 600.f})) {
            iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = &dialog,
                                                     .screen_w = 800.f,
                                                     .screen_h = 600.f});
            iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                .state = &drawer});
        }
        ASSERT_EQ(ctx->input_layer.layer_depth, 0);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f})) {
            iui_overlay_begin(ctx,
                              &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_DIALOG,
                                                     .state = &dialog,
                                                     .screen_w = 800.f,
                                                     .screen_h = 600.f});
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &sheet});
        }
        ASSERT_EQ(ctx->input_layer.layer_depth, 0);
        iui_end_frame(ctx);
    }

    free(buffer);
    PASS();
}

/* A modal drawer blocks the content behind its scrim; a left press on the scrim
 * closes it and is consumed, other buttons do not close it.
 */
static void test_modal_drawer_blocks_and_consumes_scrim_click(void)
{
    TEST(modal_drawer_blocks_and_consumes_scrim_click);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_nav_drawer_state drawer = {
        .open = true, .modal = true, .anim_progress = 1.f};
    iui_rect_t background = {500, 100, 200, 40}; /* right of the drawer */

    iui_begin_frame(ctx, 0.016f);
    ASSERT_TRUE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f}));
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    iui_end_frame(ctx);

    test_mouse_pos(ctx, 550.f, 110.f);
    test_mouse_buttons(ctx, IUI_MOUSE_RIGHT, IUI_MOUSE_RIGHT);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(iui_get_component_state(ctx, background, false),
              IUI_STATE_DEFAULT);
    ASSERT_TRUE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f}));
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    iui_end_frame(ctx);
    ASSERT_TRUE(drawer.open);

    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    iui_begin_frame(ctx, 0.016f);
    ASSERT_EQ(iui_get_component_state(ctx, background, false),
              IUI_STATE_DEFAULT);
    ASSERT_TRUE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f}));
    ASSERT_FALSE(drawer.open);
    ASSERT_EQ(ctx->mouse_pressed & IUI_MOUSE_LEFT, 0);
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    iui_end_frame(ctx);

    /* Fully closed: the drawer releases its modal */
    for (int i = 0; i < 60 && drawer.anim_progress > 0.f; i++) {
        iui_begin_frame(ctx, 0.016f);
        if (iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                  .state = &drawer,
                                                  .x = 0.f,
                                                  .y = 0.f,
                                                  .size = 600.f}))
            iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                .state = &drawer});
        iui_end_frame(ctx);
    }
    iui_begin_frame(ctx, 0.016f);
    ASSERT_FALSE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                       .state = &drawer,
                                                       .x = 0.f,
                                                       .y = 0.f,
                                                       .size = 600.f}));
    iui_end_frame(ctx);
    ASSERT_FALSE(iui_overlay_is_open(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

    free(buffer);
    PASS();
}

/* A modal side sheet closes on a left press on its scrim, and that press is
 * consumed so it does not reach the content behind the scrim.
 */
static void test_modal_side_sheet_consumes_scrim_press(void)
{
    TEST(modal_side_sheet_consumes_scrim_press);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_side_sheet_state sheet = {
        .open = true, .modal = true, .anim_progress = 1.f};
    for (int frame = 0; frame < 2; frame++) {
        if (frame == 1) {
            test_mouse_pos(ctx, 50.f, 300.f); /* scrim, left of sheet */
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
        }
        iui_begin_frame(ctx, 0.016f);
        if (iui_overlay_begin(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &sheet,
                                            .screen_w = 800.f,
                                            .screen_h = 600.f}))
            iui_overlay_end(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &sheet});
        iui_end_frame(ctx);
    }
    ASSERT_FALSE(sheet.open);
    ASSERT_EQ(ctx->mouse_pressed & IUI_MOUSE_LEFT, 0);
    ASSERT_EQ(ctx->mouse_held & IUI_MOUSE_LEFT, 0);

    free(buffer);
    PASS();
}

/* Closing from the application (no ctx) animates a modal drawer or side sheet
 * out; once hidden, begin returns false and the modal is released.
 */
static void test_drawer_and_side_sheet_close(void)
{
    TEST(drawer_and_side_sheet_close);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    for (int sheet = 0; sheet <= 1; sheet++) {
        iui_nav_drawer_state drawer = {.modal = true};
        iui_side_sheet_state side = {.modal = true};
        if (sheet)
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &side});
        else
            iui_overlay_open(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_NAV_DRAWER,
                                            .state = &drawer});
        ASSERT_TRUE(sheet ? side.open : drawer.open);

        /* Open: shown after its animation, holding the modal */
        bool shown = false;
        for (int i = 0; i < 60; i++) {
            iui_begin_frame(ctx, 0.016f);
            shown = sheet
                        ? iui_overlay_begin(ctx,
                                            &(iui_overlay_opts_t) {
                                                .kind = IUI_OVERLAY_SIDE_SHEET,
                                                .state = &side,
                                                .screen_w = 800.f,
                                                .screen_h = 600.f})
                        : iui_nav_begin(
                              ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f});
            if (shown) {
                if (sheet)
                    iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                             .kind = IUI_OVERLAY_SIDE_SHEET,
                                             .state = &side});
                else
                    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                        .state = &drawer});
            }
            iui_end_frame(ctx);
        }
        ASSERT_TRUE(shown);
        ASSERT_NEAR(sheet ? side.anim_progress : drawer.anim_progress, 1.f,
                    0.001f);
        ASSERT_TRUE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));

        if (sheet)
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                            .state = &side});
        else
            iui_overlay_close(
                ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_NAV_DRAWER,
                                            .state = &drawer});
        ASSERT_FALSE(sheet ? side.open : drawer.open);

        /* Still drawn while it animates out, then gone */
        int shown_frames = 0;
        for (int i = 0; i < 60; i++) {
            iui_begin_frame(ctx, 0.016f);
            shown = sheet
                        ? iui_overlay_begin(ctx,
                                            &(iui_overlay_opts_t) {
                                                .kind = IUI_OVERLAY_SIDE_SHEET,
                                                .state = &side,
                                                .screen_w = 800.f,
                                                .screen_h = 600.f})
                        : iui_nav_begin(
                              ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f});
            if (shown) {
                shown_frames++;
                if (sheet)
                    iui_overlay_end(ctx, &(iui_overlay_opts_t) {
                                             .kind = IUI_OVERLAY_SIDE_SHEET,
                                             .state = &side});
                else
                    iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                        .state = &drawer});
            }
            iui_end_frame(ctx);
        }
        ASSERT_FALSE(shown);
        ASSERT_TRUE(shown_frames > 0);
        ASSERT_EQ(sheet ? side.anim_progress : drawer.anim_progress, 0.f);
        ASSERT_FALSE(iui_overlay_is_open(
            ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_MODAL}));
        ASSERT_EQ(ctx->clip.depth, 0);
    }

    iui_overlay_close(ctx, &(iui_overlay_opts_t) {
                               .kind = IUI_OVERLAY_NAV_DRAWER, .state = NULL});
    iui_overlay_close(ctx, &(iui_overlay_opts_t) {
                               .kind = IUI_OVERLAY_SIDE_SHEET, .state = NULL});

    free(buffer);
    PASS();
}

/* Height of the last box at the origin wider than the screen: the drawer scrim,
 * or 0
 */
static float scrim_height(void)
{
    for (int i = g_box_log_count - 1; i >= 0; i--) {
        iui_rect_t r = g_box_log[i].rect;
        if (r.x == 0.f && r.y == 0.f && r.width > 800.f)
            return r.height;
    }
    return 0.f;
}

/* A modal drawer placed below the top of the screen (under an app bar) still
 * scrims down to its bottom edge, not just its height from y = 0
 */
static void test_modal_drawer_scrim_covers_offset_drawer(void)
{
    TEST(modal_drawer_scrim_covers_offset_drawer);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    iui_nav_drawer_state drawer = {
        .modal = true, .open = true, .anim_progress = 1.f};
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                              .state = &drawer,
                                              .x = 0.f,
                                              .y = 100.f,
                                              .size = 500.f}))
        iui_nav_end(
            ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    iui_end_frame(ctx);
    ASSERT_NEAR(scrim_height(), 600.f, 0.01f);

    free(buffer);
    PASS();
}

/* A drawer begun inside a smaller window sits at the screen edge: its content
 * below the window takes the pointer
 */
static void test_drawer_in_window_not_clipped_to_it(void)
{
    TEST(drawer_in_window_not_clipped_to_it);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_nav_drawer_state drawer = {.open = true, .anim_progress = 1.f};
    iui_rect_t item = {20.f, 500.f, 100.f, 30.f};
    test_mouse_pos(ctx, 40.f, 510.f);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
    ASSERT_TRUE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f}));
    iui_state_t state = iui_get_component_state(ctx, item, false);
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_EQ(state, IUI_STATE_HOVERED);

    free(buffer);
    PASS();
}

/* A press on a modal drawer begun inside a smaller window, outside that window,
 * is on the drawer: it does not close it. A press beside it does.
 */
static void test_modal_drawer_in_window_press(void)
{
    TEST(modal_drawer_in_window_press);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_nav_drawer_state drawer = {
        .modal = true, .open = true, .anim_progress = 1.f};
    float press_x[] = {0.f, 40.f, 600.f};
    for (int frame = 0; frame < 3; frame++) {
        if (frame > 0) {
            test_mouse_pos(ctx, press_x[frame], 500.f);
            test_mouse_buttons(ctx, IUI_MOUSE_LEFT, IUI_MOUSE_LEFT);
        }
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
        if (iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                  .state = &drawer,
                                                  .x = 0.f,
                                                  .y = 0.f,
                                                  .size = 600.f}))
            iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                .state = &drawer});
        iui_end_window(ctx);
        iui_end_frame(ctx);
        ASSERT_EQ(drawer.open, frame < 2);
    }

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_CONTAINER)
/* Boxes drawn, each with the clip in effect when it was drawn */
#define CLIP_BOX_LOG_SIZE 256
static struct {
    iui_rect_t rect;
    uint16_t clip[4];
} g_clip_box_log[CLIP_BOX_LOG_SIZE];
static int g_clip_box_count;

static void log_box_with_clip(iui_rect_t rect,
                              float r,
                              uint32_t color,
                              void *user)
{
    (void) r, (void) color, (void) user;
    if (g_clip_box_count < CLIP_BOX_LOG_SIZE) {
        g_clip_box_log[g_clip_box_count].rect = rect;
        g_clip_box_log[g_clip_box_count].clip[0] = g_last_clip_min_x;
        g_clip_box_log[g_clip_box_count].clip[1] = g_last_clip_min_y;
        g_clip_box_log[g_clip_box_count].clip[2] = g_last_clip_max_x;
        g_clip_box_log[g_clip_box_count].clip[3] = g_last_clip_max_y;
        g_clip_box_count++;
    }
}

/* True if a box was drawn at @rect with a clip that shows all of its on-screen
 * part
 */
static bool box_drawn_whole(iui_rect_t rect)
{
    float minx = fmaxf(rect.x, 0.f), miny = fmaxf(rect.y, 0.f);
    float maxx = fminf(rect.x + rect.width, (float) UINT16_MAX);
    float maxy = fminf(rect.y + rect.height, (float) UINT16_MAX);
    for (int i = 0; i < g_clip_box_count; i++) {
        iui_rect_t r = g_clip_box_log[i].rect;
        const uint16_t *c = g_clip_box_log[i].clip;
        if (r.x == rect.x && r.y == rect.y && r.width == rect.width &&
            r.height == rect.height)
            return c[0] <= minx && c[1] <= miny && c[2] >= maxx && c[3] >= maxy;
    }
    return false;
}

/* Begin a 400x300 window on an 800x600 screen for a surface at its edge */
static void edge_surface_frame_begin(iui_context *ctx)
{
    g_clip_box_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 400, 300, 0);
}

static void edge_surface_frame_end(iui_context *ctx)
{
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

/* A drawer or sheet begun inside a smaller window draws its scrim, surface and
 * the side sheet's border over the screen, not clipped to that window
 */
static void test_edge_surfaces_drawn_past_window(void)
{
    TEST(edge_surfaces_drawn_past_window);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = log_box_with_clip;

    iui_nav_drawer_state drawer = {
        .modal = true, .open = true, .anim_progress = 1.f};
    edge_surface_frame_begin(ctx);
    ASSERT_TRUE(iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER,
                                                      .state = &drawer,
                                                      .x = 0.f,
                                                      .y = 0.f,
                                                      .size = 600.f}));
    iui_nav_end(ctx,
                &(iui_nav_opts_t) {.kind = IUI_NAV_DRAWER, .state = &drawer});
    edge_surface_frame_end(ctx);
    ASSERT_TRUE(box_drawn_whole((iui_rect_t) {0, 0, 10000.f, 600.f}));
    ASSERT_TRUE(
        box_drawn_whole((iui_rect_t) {0, 0, IUI_NAV_DRAWER_WIDTH, 600.f}));

    iui_side_sheet_state side = {.open = true, .anim_progress = 1.f};
    float side_x = 800.f - IUI_SIDE_SHEET_WIDTH;
    edge_surface_frame_begin(ctx);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                    .state = &side,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                                .state = &side});
    edge_surface_frame_end(ctx);
    ASSERT_TRUE(box_drawn_whole((iui_rect_t) {side_x - 1.f, 0, 1.f, 600.f}));
    ASSERT_TRUE(
        box_drawn_whole((iui_rect_t) {side_x, 0, IUI_SIDE_SHEET_WIDTH, 600.f}));

    side = (iui_side_sheet_state) {
        .modal = true, .open = true, .anim_progress = 1.f};
    edge_surface_frame_begin(ctx);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                    .state = &side,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET,
                                                .state = &side});
    edge_surface_frame_end(ctx);
    ASSERT_TRUE(box_drawn_whole((iui_rect_t) {0, 0, 800.f, 600.f}));
    ASSERT_TRUE(
        box_drawn_whole((iui_rect_t) {side_x, 0, IUI_SIDE_SHEET_WIDTH, 600.f}));

    iui_bottom_sheet_state bottom = {
        .modal = true, .open = true, .anim_progress = 1.f, .height = 200.f};
    edge_surface_frame_begin(ctx);
    ASSERT_TRUE(iui_overlay_begin(
        ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                    .state = &bottom,
                                    .screen_w = 800.f,
                                    .screen_h = 600.f}));
    iui_overlay_end(ctx,
                    &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_BOTTOM_SHEET,
                                           .state = &bottom});
    edge_surface_frame_end(ctx);
    ASSERT_TRUE(box_drawn_whole((iui_rect_t) {0, 0, 800.f, 600.f}));

    free(buffer);
    PASS();
}
#endif

void run_navigation_tests(void)
{
    SECTION_BEGIN("Navigation Components");

    /* Nav Bar tests */
    test_nav_bar_basic();
    test_nav_bar_selection();
    test_nav_bar_item_width_calculation();
    test_nav_bar_click_detection();
    test_nav_bar_items_stay_in_bar();
    test_nav_bar_null_safety();

    /* Nav Drawer tests */
    test_nav_drawer_basic();
    test_nav_drawer_divider_between_items();
    test_nav_drawer_closed();
    test_drawer_in_window_not_clipped_to_it();
    test_modal_drawer_in_window_press();
#if defined(CONFIG_MODULE_CONTAINER)
    test_edge_surfaces_drawn_past_window();
#endif

    /* Nav Rail tests */
    test_nav_rail_basic();
    test_nav_rail_fab();
    test_nav_rail_hover_skips_selected();
    test_nav_rail_expanded();
    test_nav_rail_collapsed_and_expanded_widths();
#if defined(CONFIG_MODULE_CONTAINER)
    test_sheets_and_drawer_scrim_only_when_modal();
#endif

    /* Combined tests */
    test_nav_components_coexist();

    /* Overlay blocking */
    test_nav_surfaces_dialog_inside_keep_layers_balanced();
    test_modal_drawer_blocks_and_consumes_scrim_click();
    test_modal_drawer_scrim_covers_offset_drawer();
    test_modal_side_sheet_consumes_scrim_press();
    test_drawer_and_side_sheet_close();

    SECTION_END();
}
