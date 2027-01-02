/*
 * FAB Menu Tests
 *
 * Geometry, state and input of IUI_BUTTON_KIND_FAB_MENU.
 */

#include "common.h"

#define FAB_X 320.f
#define FAB_Y 320.f

static const char *const g_items[] = {"Share", "Edit", "Delete"};
static const char *const g_icons[] = {"share", "edit", "delete"};

static bool g_result;
static int g_chosen;

/* One frame of a menu over window "Test" (400 x 400); a left press is applied
 * at (@x, @y) when @x >= 0
 */
static void menu_frame(iui_context *ctx, bool *open, float x, float y)
{
    if (x >= 0.f) {
        test_mouse_pos(ctx, x, y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    }
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 400, 0);
    g_result =
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB_MENU,
                                               .x = FAB_X,
                                               .y = FAB_Y,
                                               .icon = "add",
                                               .items = g_items,
                                               .item_icons = g_icons,
                                               .count = 3,
                                               .open = open,
                                               .chosen = &g_chosen});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    if (x >= 0.f)
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
}

/* Rect of item @i of the open menu: the last is nearest the button */
static iui_rect_t item_rect(iui_context *ctx, int i)
{
    float w = 2.f * IUI_FAB_MENU_PADDING + iui_get_text_width(ctx, g_items[i]) +
              IUI_FAB_ICON_SIZE + IUI_FAB_EXTENDED_GAP;
    float y = FAB_Y - IUI_FAB_MENU_BUTTON_GAP -
              (float) (3 - i) * IUI_FAB_MENU_ITEM_HEIGHT -
              (float) (2 - i) * IUI_FAB_MENU_ITEM_GAP;
    return (iui_rect_t) {FAB_X + IUI_FAB_SIZE - w, y, w,
                         IUI_FAB_MENU_ITEM_HEIGHT};
}

static void test_fab_menu_closed_and_opens(void)
{
    TEST(fab_menu_closed_and_opens);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    /* Closed: a primary container FAB, and nothing above it */
    bool open = false;
    menu_frame(ctx, &open, -1.f, 0.f);
    iui_rect_t fab = test_last_box_of(ctx->colors.primary_container);
    ASSERT_NEAR(fab.x, FAB_X, 0.01f);
    ASSERT_NEAR(fab.y, FAB_Y, 0.01f);
    ASSERT_NEAR(fab.width, IUI_FAB_SIZE, 0.01f);
    ASSERT_NEAR(fab.height, IUI_FAB_SIZE, 0.01f);
    ASSERT_FALSE(g_result);
    ASSERT_FALSE(open);

    /* A press opens it and chooses nothing */
    menu_frame(ctx, &open, FAB_X + 28.f, FAB_Y + 28.f);
    ASSERT_TRUE(open);
    ASSERT_FALSE(g_result);

    free(buffer);
    PASS();
}

static void test_fab_menu_open_geometry(void)
{
    TEST(fab_menu_open_geometry);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    bool open = true;
    menu_frame(ctx, &open, -1.f, 0.f);

    /* The close button is the primary circle where the FAB was */
    iui_rect_t close = test_last_box_of(ctx->colors.primary);
    ASSERT_NEAR(close.x, FAB_X, 0.01f);
    ASSERT_NEAR(close.y, FAB_Y, 0.01f);
    ASSERT_NEAR(close.width, IUI_FAB_SIZE, 0.01f);

    /* Three 56dp pills, 4dp apart, right aligned with it, the last 8dp above */
    int pills = 0;
    for (int i = 0; i < g_box_log_count; i++) {
        if (g_box_log[i].color != ctx->colors.primary_container)
            continue;
        iui_rect_t want = item_rect(ctx, 2 - pills); /* drawn nearest first */
        ASSERT_NEAR(g_box_log[i].rect.x, want.x, 0.01f);
        ASSERT_NEAR(g_box_log[i].rect.y, want.y, 0.01f);
        ASSERT_NEAR(g_box_log[i].rect.width, want.width, 0.01f);
        ASSERT_NEAR(g_box_log[i].rect.height, IUI_FAB_MENU_ITEM_HEIGHT, 0.01f);
        pills++;
    }
    ASSERT_EQ(pills, 3);
    ASSERT_TRUE(open);

    free(buffer);
    PASS();
}

static void test_fab_menu_choose(void)
{
    TEST(fab_menu_choose);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* A press on an item reports its index and closes the menu */
    for (int i = 0; i < 3; i++) {
        bool open = true;
        g_chosen = -1;
        iui_rect_t r = item_rect(ctx, i);
        menu_frame(ctx, &open, r.x + r.width * 0.5f, r.y + r.height * 0.5f);
        ASSERT_TRUE(g_result);
        ASSERT_EQ(g_chosen, i);
        ASSERT_FALSE(open);
    }

    free(buffer);
    PASS();
}

static void test_fab_menu_closes(void)
{
    TEST(fab_menu_closes);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    g_chosen = -1;

    /* The close button */
    bool open = true;
    menu_frame(ctx, &open, FAB_X + 28.f, FAB_Y + 28.f);
    ASSERT_FALSE(open);
    ASSERT_FALSE(g_result);

    /* A press outside the stack */
    open = true;
    menu_frame(ctx, &open, 20.f, 20.f);
    ASSERT_FALSE(open);

    /* A press beside a narrow item, inside the widest pill's span, is outside
     * too
     */
    open = true;
    iui_rect_t widest = item_rect(ctx, 0), narrow = widest;
    for (int i = 1; i < 3; i++) {
        iui_rect_t r = item_rect(ctx, i);
        if (r.width > widest.width)
            widest = r;
        if (r.width < narrow.width)
            narrow = r;
    }
    ASSERT_TRUE(narrow.width < widest.width);
    menu_frame(ctx, &open, widest.x + 4.f, narrow.y + 28.f);
    ASSERT_FALSE(open);

    /* Escape */
    open = true;
    test_key(ctx, IUI_KEY_ESCAPE);
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_FALSE(open);
    ASSERT_FALSE(g_result);
    ASSERT_EQ(g_chosen, -1);

    /* Escape with a press on an item dismisses without choosing it */
    open = true;
    test_key(ctx, IUI_KEY_ESCAPE);
    iui_rect_t r = item_rect(ctx, 1);
    menu_frame(ctx, &open, r.x + 10.f, r.y + 28.f);
    ASSERT_FALSE(open);
    ASSERT_FALSE(g_result);
    ASSERT_EQ(g_chosen, -1);

    /* A frame without input leaves it open */
    open = true;
    test_mouse_pos(ctx, 200.f, 200.f);
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(open);

    free(buffer);
    PASS();
}

static void test_fab_menu_keyboard(void)
{
    TEST(fab_menu_keyboard);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Enter on the focused FAB opens it, and the focus stays on the button */
    bool open = false;
    menu_frame(ctx, &open, -1.f, 0.f);
    iui_set_focus(ctx, "Menu");
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(iui_has_focus(ctx, "Menu"));
    test_key(ctx, IUI_KEY_ENTER);
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(open);
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(iui_has_focus(ctx, "Menu"));

    /* Enter on a focused item chooses it */
    iui_set_focus(ctx, "Edit");
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(iui_has_focus(ctx, "Edit"));
    g_chosen = -1;
    test_key(ctx, IUI_KEY_ENTER);
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(g_result);
    ASSERT_EQ(g_chosen, 1);
    ASSERT_FALSE(open);

    /* The focus returns to the FAB with the menu closed */
    menu_frame(ctx, &open, -1.f, 0.f);
    ASSERT_TRUE(iui_has_focus(ctx, "Menu"));

    free(buffer);
    PASS();
}

static void test_fab_menu_invalid(void)
{
    TEST(fab_menu_invalid);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    bool open = true;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 400, 0);
    iui_button_options o = {.kind = IUI_BUTTON_KIND_FAB_MENU,
                            .items = g_items,
                            .count = 3,
                            .open = &open};
    /* No flag, no items, none or too many: nothing is drawn */
    reset_counters();
    o.open = NULL;
    ASSERT_FALSE(iui_button(ctx, &o));
    o.open = &open;
    o.items = NULL;
    ASSERT_FALSE(iui_button(ctx, &o));
    o.items = g_items;
    o.count = 0;
    ASSERT_FALSE(iui_button(ctx, &o));
    ASSERT_EQ(iui_get_status(ctx), IUI_OK);
    o.count = IUI_FAB_MENU_MAX + 1;
    ASSERT_FALSE(iui_button(ctx, &o));
    ASSERT_EQ(iui_get_status(ctx), IUI_ERR_CAPACITY);
    ASSERT_EQ(g_draw_box_calls, 0);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* Outside a window there is nothing to draw on */
    iui_begin_frame(ctx, 1.f / 60.f);
    o.count = 3;
    ASSERT_FALSE(iui_button(ctx, &o));
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

void run_fabmenu_tests(void)
{
    SECTION_BEGIN("FAB Menu");
    test_fab_menu_closed_and_opens();
    test_fab_menu_open_geometry();
    test_fab_menu_choose();
    test_fab_menu_closes();
    test_fab_menu_keyboard();
    test_fab_menu_invalid();
    SECTION_END();
}
