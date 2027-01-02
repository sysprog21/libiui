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

/* One frame of a docked toolbar of @n actions, the last an overflow action when
 * @overflow; @labels gives the actions a visible label.
 *
 * Returns the bit mask of the actions pressed.
 */
static int action_frame(iui_context *ctx,
                        iui_toolbar_state *tb,
                        int n,
                        bool labels,
                        bool overflow,
                        float x,
                        float y)
{
    static const char *const icons[3] = {"edit", "share", "delete"};
    static const char *const names[3] = {"Edit", "Share", "Delete"};
    if (x >= 0.f) {
        test_mouse_pos(ctx, x, y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    }
    iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR,
                          .state = tb,
                          .y = 200.f,
                          .size = 400.f,
                          .total_items = n};
    int mask = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_nav_begin(ctx, &nav);
    for (int i = 0; i < n - (overflow ? 1 : 0); i++)
        mask |=
            iui_nav_item(ctx, &nav,
                         &(iui_nav_item_t) {.icon = icons[i],
                                            .label = labels ? names[i] : NULL})
            << i;
    if (overflow)
        mask |= iui_nav_item(ctx, &nav,
                             &(iui_nav_item_t) {.type = IUI_NAV_ITEM_OVERFLOW})
                << (n - 1);
    iui_nav_end(ctx, &nav);
    iui_end_frame(ctx);
    if (x >= 0.f)
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
    return mask;
}

/* Tab moves the focus through the actions in the order they are declared, named
 * by their icon; Enter presses the focused one and Space does too
 */
static void test_toolbar_focus_and_activation(void)
{
    TEST(toolbar_focus_and_activation);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_toolbar_state tb = {0};
    action_frame(ctx, &tb, 3, false, false, -1.f, 0.f);
    static const char *const order[3] = {"edit", "share", "delete"};
    for (int i = 0; i < 3; i++) {
        iui_focus_next(ctx);
        action_frame(ctx, &tb, 3, false, false, -1.f, 0.f);
        ASSERT_TRUE(iui_has_focus(ctx, order[i]));
    }

    iui_set_focus(ctx, "share");
    action_frame(ctx, &tb, 3, false, false, -1.f, 0.f);
    test_key(ctx, IUI_KEY_ENTER);
    ASSERT_EQ(action_frame(ctx, &tb, 3, false, false, -1.f, 0.f), 2);
    test_char(ctx, ' ');
    ASSERT_EQ(action_frame(ctx, &tb, 3, false, false, -1.f, 0.f), 2);
    /* Nothing presses without a key */
    ASSERT_EQ(action_frame(ctx, &tb, 3, false, false, -1.f, 0.f), 0);

    /* A label names the action instead of its icon */
    iui_toolbar_state labeled = {0};
    action_frame(ctx, &labeled, 3, true, false, -1.f, 0.f);
    iui_set_focus(ctx, "Delete");
    action_frame(ctx, &labeled, 3, true, false, -1.f, 0.f);
    ASSERT_TRUE(iui_has_focus(ctx, "Delete"));

    free(buffer);
    PASS();
}

/* A labeled action draws its text in the cell; the overflow action toggles
 * overflow_open on a press and leaves the menu anchor under its left edge
 */
static void test_toolbar_labels_and_overflow(void)
{
    TEST(toolbar_labels_and_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;

    iui_toolbar_state tb = {0};
    g_text_log_count = 0;
    action_frame(ctx, &tb, 3, true, false, -1.f, 0.f);
    ASSERT_EQ(g_text_log_count, 3);
    ASSERT_NOT_NULL(test_find_logged_text("Share"));
    g_text_log_count = 0;
    action_frame(ctx, &tb, 3, false, false, -1.f, 0.f);
    ASSERT_EQ(g_text_log_count, 0);

    /* Three cells of 80dp in 400dp; the fourth action is the overflow */
    iui_toolbar_state ov = {0};
    float cell = 48.f + IUI_TOOLBAR_DOCKED_MAX_GAP,
          cy = 200.f + IUI_TOOLBAR_HEIGHT * 0.5f;
    float left = (400.f - 3.f * cell) * 0.5f;
    float cx = left + 2.f * cell + 24.f;
    action_frame(ctx, &ov, 3, false, true, -1.f, 0.f);
    ASSERT_FALSE(ov.overflow_open);
    /* the cell is 80dp and its 48dp action is centered in it */
    ASSERT_NEAR(ov.overflow_x, left + 2.f * cell + cell * 0.5f - 24.f, 0.01f);
    ASSERT_NEAR(ov.overflow_y, 200.f + IUI_TOOLBAR_HEIGHT * 0.5f + 24.f, 0.01f);
    ASSERT_EQ(action_frame(ctx, &ov, 3, false, true, cx, cy), 4);
    ASSERT_TRUE(ov.overflow_open);
    ASSERT_EQ(action_frame(ctx, &ov, 3, false, true, cx, cy), 4);
    ASSERT_FALSE(ov.overflow_open);

    /* Enter on the focused overflow action opens it too */
    iui_set_focus(ctx, "more_vert");
    action_frame(ctx, &ov, 3, false, true, -1.f, 0.f);
    test_key(ctx, IUI_KEY_ENTER);
    ASSERT_EQ(action_frame(ctx, &ov, 3, false, true, -1.f, 0.f), 4);
    ASSERT_TRUE(ov.overflow_open);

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

/* One frame of a toolbar of @n actions named @name (all the same when @same),
 * in a bar @size wide; returns the bit mask of the actions pressed
 */
static int narrow_frame(iui_context *ctx,
                        iui_toolbar_state *tb,
                        int n,
                        float size,
                        bool same)
{
    static const char *const icons[] = {"edit", "share", "delete", "add",
                                        "home"};
    iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR,
                          .state = tb,
                          .y = 200.f,
                          .size = size,
                          .total_items = n};
    int mask = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_nav_begin(ctx, &nav);
    for (int i = 0; i < n; i++)
        mask |= iui_nav_item(ctx, &nav,
                             &(iui_nav_item_t) {.icon = icons[same ? 0 : i]})
                << i;
    iui_nav_end(ctx, &nav);
    iui_end_frame(ctx);
    return mask;
}

/* The vibrant scheme fills the bar with primary_container instead of
 * surface_container, docked and floating
 */
static void test_toolbar_vibrant_scheme(void)
{
    TEST(toolbar_vibrant_scheme);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);

    for (int floating = 0; floating < 2; floating++) {
        for (int vibrant = 0; vibrant < 2; vibrant++) {
            iui_toolbar_state tb = {.floating = floating, .vibrant = vibrant};
            g_box_log_count = 0;
            narrow_frame(ctx, &tb, 3, 400.f, false);
            ASSERT_EQ(test_count_boxes_of(t->primary_container),
                      vibrant ? 1 : 0);
            ASSERT_EQ(test_count_boxes_of(t->surface_container),
                      vibrant ? 0 : 1);
        }
    }

    free(buffer);
    PASS();
}

/* An action cut off by the bar takes no focus and cannot be pressed */
static void test_toolbar_clipped_actions_take_no_focus(void)
{
    TEST(toolbar_clipped_actions_take_no_focus);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* A floating bar is at most as wide as its layout: 2 of 5 actions fit in
     * 140dp, and the others lie outside the clip of the bar
     */
    iui_toolbar_state tb = {.floating = true};
    narrow_frame(ctx, &tb, 5, 140.f, false);
    int visible = ctx->focus_count;
    ASSERT_TRUE(visible > 0 && visible < 5);

    /* Tab never lands on a cut-off action, and Enter presses a shown one */
    for (int i = 0; i < 6; i++) {
        iui_focus_next(ctx);
        int pressed = narrow_frame(ctx, &tb, 5, 140.f, false);
        ASSERT_EQ(ctx->focus_count, visible);
        ASSERT_EQ(pressed, 0);
    }
    test_key(ctx, IUI_KEY_ENTER);
    int pressed = narrow_frame(ctx, &tb, 5, 140.f, false);
    ASSERT_TRUE(pressed != 0 && (pressed >> visible) == 0);

    free(buffer);
    PASS();
}

/* Actions with the same icon and no ID scope are still different widgets: Tab
 * visits each and Enter presses one only
 */
static void test_toolbar_same_label_actions_have_own_ids(void)
{
    TEST(toolbar_same_label_actions_have_own_ids);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_toolbar_state tb = {0};
    narrow_frame(ctx, &tb, 3, 400.f, true);
    ASSERT_EQ(ctx->focus_count, 3);
    for (int i = 0; i < 3; i++)
        for (int j = i + 1; j < 3; j++)
            ASSERT_TRUE(ctx->focus_order[i] != ctx->focus_order[j]);

    for (int i = 0; i < 3; i++) {
        iui_focus_next(ctx);
        narrow_frame(ctx, &tb, 3, 400.f, true);
        test_key(ctx, IUI_KEY_ENTER);
        ASSERT_EQ(narrow_frame(ctx, &tb, 3, 400.f, true), 1 << i);
    }

    free(buffer);
    PASS();
}

/* An enclosing clip that cuts the first action off does not change the IDs or
 * the focus order: the bar's own rectangle is the only cut
 */
static void test_toolbar_clipped_action_keeps_neighbor_id(void)
{
    TEST(toolbar_clipped_action_keeps_neighbor_id);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t ids[2][3] = {{0}};
    for (int cut = 0; cut < 2; cut++) {
        iui_toolbar_state tb = {0};
        iui_begin_frame(ctx, 1.f / 60.f);
        iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
        ASSERT_TRUE(iui_push_id(ctx, "bar", 3));
        /* The first of three 48dp actions spans x 96..144; cut it off */
        bool clipped =
            cut && iui_push_clip(ctx, (iui_rect_t) {150, 0, 250, 300});
        iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR,
                              .state = &tb,
                              .y = 100.f,
                              .size = 400.f,
                              .total_items = 3};
        iui_nav_begin(ctx, &nav);
        for (int i = 0; i < 3; i++)
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit"});
        iui_nav_end(ctx, &nav);
        if (clipped)
            iui_pop_clip(ctx);
        ASSERT_EQ(ctx->focus_count, 3);
        for (int i = 0; i < ctx->focus_count; i++)
            ids[cut][i] = ctx->focus_order[i];
        iui_pop_id(ctx);
        iui_end_window(ctx);
        iui_end_frame(ctx);
    }
    for (int i = 0; i < 3; i++)
        ASSERT_EQ(ids[1][i], ids[0][i]);

    free(buffer);
    PASS();
}

/* An enclosing viewport that hides the bar does not take its actions out of the
 * focus order: only the bar's own rectangle cuts an action off
 */
static void test_toolbar_enclosing_clip_keeps_focus_order(void)
{
    TEST(toolbar_enclosing_clip_keeps_focus_order);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    static const char *const icons[3] = {"edit", "share", "delete"};
    int counts[2];
    for (int hidden = 0; hidden < 2; hidden++) {
        iui_toolbar_state tb = {0};
        iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR,
                              .state = &tb,
                              .y = 200.f,
                              .size = 400.f,
                              .total_items = 3};
        iui_begin_frame(ctx, 1.f / 60.f);
        /* A viewport above the bar: it shows none of it */
        ASSERT_TRUE(iui_push_clip(
            ctx, (iui_rect_t) {0.f, 0.f, 400.f, hidden ? 100.f : 400.f}));
        iui_nav_begin(ctx, &nav);
        for (int i = 0; i < 3; i++)
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = icons[i]});
        iui_nav_end(ctx, &nav);
        iui_pop_clip(ctx);
        iui_end_frame(ctx);
        counts[hidden] = ctx->focus_count;
    }
    ASSERT_EQ(counts[0], 3);
    ASSERT_EQ(counts[1], 3);

    free(buffer);
    PASS();
}

void run_toolbar_tests(void)
{
    SECTION_BEGIN("Toolbar");
    test_toolbar_docked();
    test_toolbar_floating();
    test_toolbar_focus_and_activation();
    test_toolbar_labels_and_overflow();
    test_toolbar_ignores_other_items();
    test_toolbar_vibrant_scheme();
    test_toolbar_clipped_actions_take_no_focus();
    test_toolbar_same_label_actions_have_own_ids();
    test_toolbar_clipped_action_keeps_neighbor_id();
    test_toolbar_enclosing_clip_keeps_focus_order();
    SECTION_END();
}
