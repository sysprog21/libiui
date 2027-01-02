/*
 * Button Group and Split Button Tests
 *
 * Geometry, selection, colors and input of iui_button_group.
 */

#include "common.h"

static const char *const g_labels[] = {"Day", "Week", "Month"};

/* Position of a button of a left-aligned row that starts at the layout origin
 * of window "Test" at (0, 0)
 */
typedef struct {
    float x[IUI_BUTTON_GROUP_MAX], w[IUI_BUTTON_GROUP_MAX];
    float y;
    float advance;
} row_geometry;

static int g_pressed;
static row_geometry g_row;

/* One frame of @opts; @click_x < 0 leaves the pointer alone, else presses it at
 * (@click_x, @click_y) for this frame. Records the row start and layout advance
 * in g_row and the result in g_pressed.
 */
static void group_frame(iui_context *ctx,
                        const iui_button_group_options *opts,
                        float click_x,
                        float click_y)
{
    if (click_x >= 0.f) {
        test_mouse_pos(ctx, click_x, click_y);
        test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    }
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    g_row.y = ctx->layout.y + ctx->padding;
    g_row.x[0] = ctx->layout.x;
    float y0 = ctx->layout.y;
    g_pressed = iui_button_group(ctx, opts);
    g_row.advance = ctx->layout.y - y0;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    if (click_x >= 0.f)
        test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
}

/* Compute the x and width of each button of a group of @n label buttons */
static void geometry(iui_context *ctx,
                     const char *const *labels,
                     uint32_t n,
                     float gap)
{
    float x = g_row.x[0];
    for (uint32_t i = 0; i < n; i++) {
        g_row.x[i] = x;
        g_row.w[i] =
            iui_get_text_width(ctx, labels[i]) + 2.f * IUI_BUTTON_GROUP_PADDING;
        x += g_row.w[i] + gap;
    }
}

static float center_x(uint32_t i)
{
    return g_row.x[i] + g_row.w[i] * 0.5f;
}

static float center_y(void)
{
    return g_row.y + IUI_BUTTON_GROUP_HEIGHT * 0.5f;
}

static void test_group_single_select(void)
{
    TEST(group_single_select);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t sel = 0;
    iui_button_group_options opts = {
        .labels = g_labels, .count = 3, .selected = &sel};
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(g_pressed, -1);
    ASSERT_NEAR(g_row.advance, IUI_BUTTON_GROUP_HEIGHT + ctx->padding, 0.01f);
    geometry(ctx, g_labels, 3, IUI_BUTTON_GROUP_GAP);

    group_frame(ctx, &opts, center_x(1), center_y());
    ASSERT_EQ(g_pressed, 1);
    ASSERT_EQ(sel, 1u);

    /* Pressing the chosen button keeps it chosen */
    group_frame(ctx, &opts, center_x(1), center_y());
    ASSERT_EQ(g_pressed, 1);
    ASSERT_EQ(sel, 1u);

    group_frame(ctx, &opts, center_x(0), center_y());
    ASSERT_EQ(sel, 0u);

    free(buffer);
    PASS();
}

static void test_group_multi_select(void)
{
    TEST(group_multi_select);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t mask = 0;
    iui_button_group_options opts = {
        .labels = g_labels, .count = 3, .selected = &mask, .multi = true};
    group_frame(ctx, &opts, -1.f, 0.f);
    geometry(ctx, g_labels, 3, IUI_BUTTON_GROUP_GAP);

    group_frame(ctx, &opts, center_x(0), center_y());
    group_frame(ctx, &opts, center_x(2), center_y());
    ASSERT_EQ(mask, 5u);
    group_frame(ctx, &opts, center_x(0), center_y());
    ASSERT_EQ(mask, 4u);

    free(buffer);
    PASS();
}

/* The pointer over a button tints it with the state layer: the boxes of the row
 * differ from those of an idle frame
 */
static void test_group_hover_tints_button(void)
{
    TEST(group_hover_tints_button);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    iui_button_group_options opts = {.labels = g_labels, .count = 3};
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    geometry(ctx, g_labels, 3, IUI_BUTTON_GROUP_GAP);
    int idle_count = g_box_log_count;
    uint32_t idle[64];
    ASSERT_TRUE(idle_count > 0 && idle_count <= 64);
    for (int i = 0; i < idle_count; i++)
        idle[i] = g_box_log[i].color;

    test_mouse_pos(ctx, center_x(1), center_y());
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    bool differs = g_box_log_count != idle_count;
    for (int i = 0; !differs && i < idle_count; i++)
        differs = g_box_log[i].color != idle[i];
    ASSERT_TRUE(differs);

    free(buffer);
    PASS();
}

static void test_group_actions_keep_no_state(void)
{
    TEST(group_actions_keep_no_state);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_button_group_options opts = {
        .kind = IUI_BUTTON_GROUP_STANDARD, .labels = g_labels, .count = 3};
    group_frame(ctx, &opts, -1.f, 0.f);
    geometry(ctx, g_labels, 3, IUI_BUTTON_GROUP_STANDARD_GAP);

    group_frame(ctx, &opts, center_x(2), center_y());
    ASSERT_EQ(g_pressed, 2);

    /* The 8dp gap between two standard buttons is no button */
    float gap_x =
        g_row.x[0] + g_row.w[0] + IUI_BUTTON_GROUP_STANDARD_GAP * 0.5f;
    group_frame(ctx, &opts, gap_x, center_y());
    ASSERT_EQ(g_pressed, -1);

    free(buffer);
    PASS();
}

/* A connected row is round at its ends and 8dp at the joins; a selected button
 * is round all over. Corner shapes are boxes of radius 20 under boxes of radius
 * 8, so look for both radii in the log.
 */
static float g_radius_seen[8];
static int g_radius_count;
static void log_radius(iui_rect_t rect, float r, uint32_t color, void *user)
{
    (void) rect, (void) color, (void) user;
    if (g_radius_count < 8)
        g_radius_seen[g_radius_count++] = r;
}

static void test_group_corners_and_colors(void)
{
    TEST(group_corners_and_colors);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    /* Tonal toggle: the selected button is secondary, the rest are the
     * container color
     */
    uint32_t sel = 1;
    iui_button_group_options opts = {
        .labels = g_labels, .count = 3, .selected = &sel};
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    int on = 0, off = 0;
    for (int i = 0; i < g_box_log_count; i++) {
        on += g_box_log[i].color == ctx->colors.secondary;
        off += g_box_log[i].color == ctx->colors.secondary_container;
    }
    ASSERT_EQ(on, 1);
    ASSERT_TRUE(off >= 2);

    /* Filled toggle: primary when on */
    opts.style = IUI_BUTTON_FILLED;
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    on = 0;
    for (int i = 0; i < g_box_log_count; i++)
        on += g_box_log[i].color == ctx->colors.primary;
    ASSERT_EQ(on, 1);

    /* Radii: the pill and the join corner both occur in a connected row */
    ctx->renderer.draw_box = log_radius;
    opts.selected = NULL;
    g_radius_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    bool pill = false, join = false;
    for (int i = 0; i < g_radius_count; i++) {
        pill |= fabsf(g_radius_seen[i] - IUI_BUTTON_GROUP_HEIGHT * 0.5f) < .01f;
        join |= fabsf(g_radius_seen[i] - IUI_BUTTON_GROUP_INNER_CORNER) < .01f;
    }
    ASSERT_TRUE(pill && join);

    free(buffer);
    PASS();
}

/* An elevated group or split button is lifted by a shadow under each of its
 * buttons; the other styles cast none.
 */
static void test_group_elevated_shadow(void)
{
    TEST(group_elevated_shadow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    uint32_t shadow = iui_get_theme(ctx)->shadow & 0x00FFFFFFu;
    bool open = false;

    iui_button_group_options opts = {.labels = g_labels, .count = 3};
    for (int split = 0; split < 2; split++) {
        if (split) {
            opts.kind = IUI_BUTTON_GROUP_SPLIT;
            opts.menu_open = &open;
        }
        iui_button_style_t styles[] = {IUI_BUTTON_TONAL, IUI_BUTTON_ELEVATED};
        int casts[2];
        for (int k = 0; k < 2; k++) {
            opts.style = styles[k];
            g_box_log_count = 0;
            group_frame(ctx, &opts, -1.f, 0.f);
            casts[k] = 0;
            for (int i = 0; i < g_box_log_count; i++)
                casts[k] += (g_box_log[i].color & 0x00FFFFFFu) == shadow;
        }
        ASSERT_EQ(casts[0], 0);
#ifdef CONFIG_FEATURE_SHADOWS
        /* At least one box of shadow per button */
        ASSERT_TRUE(casts[1] >= (split ? 2 : 3));
#else
        ASSERT_EQ(casts[1], 0);
#endif
    }

    free(buffer);
    PASS();
}

/* Outlined and text groups rest on the surface: no container, an outline for
 * the outlined one; a selected outlined button is inverse_surface
 */
static void test_group_outlined_and_text(void)
{
    TEST(group_outlined_and_text);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    const iui_theme_t *t = iui_get_theme(ctx);
    uint32_t sel = 1;
    iui_button_group_options opts = {
        .labels = g_labels, .count = 3, .selected = &sel};

    opts.style = IUI_BUTTON_OUTLINED;
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(test_count_boxes_of(t->inverse_surface), 1);
    ASSERT_EQ(test_count_boxes_of(t->secondary_container), 0);
    ASSERT_TRUE(test_count_boxes_of(t->outline) > 0);

    /* Not selected: outlines only, no container at all */
    opts.selected = NULL;
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(test_count_boxes_of(t->inverse_surface), 0);
    ASSERT_TRUE(test_count_boxes_of(t->outline) > 0);
    int outlined = g_box_log_count;

    opts.style = IUI_BUTTON_TEXT;
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(test_count_boxes_of(t->outline), 0);
    ASSERT_EQ(test_count_boxes_of(t->secondary_container), 0);
    ASSERT_TRUE(g_box_log_count < outlined);

    /* A selected text button is the tonal accent */
    opts.selected = &sel;
    g_box_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(test_count_boxes_of(t->secondary), 1);

    free(buffer);
    PASS();
}

/* An icon-only button is 52dp wide, has no label text and works as a button */
static void test_group_icon_only(void)
{
    TEST(group_icon_only);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx =
        create_test_context(buffer, true); /* icons are drawn with strokes */
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_text = test_log_draw_text;
    static const char *const icons[] = {"edit", "share", "delete"};
    uint32_t sel = 0;
    iui_button_group_options opts = {
        .icons = icons, .count = 3, .selected = &sel};

    g_text_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    /* only the window title is text */
    ASSERT_EQ(g_text_log_count, 1);
    const iui_md3_tracked_t *row = iui_md3_get_tracked(ctx, 0);
    ASSERT_NOT_NULL(row);
    ASSERT_NEAR(row->bounds.width,
                3 * IUI_BUTTON_GROUP_ICON_WIDTH + 2 * IUI_BUTTON_GROUP_GAP,
                0.001f);
    ASSERT_EQ(iui_md3_get_violations(ctx), 0);

    /* Pressing the middle button chooses it */
    float x = g_row.x[0] + IUI_BUTTON_GROUP_ICON_WIDTH + IUI_BUTTON_GROUP_GAP +
              IUI_BUTTON_GROUP_ICON_WIDTH * 0.5f;
    group_frame(ctx, &opts, x, g_row.y + IUI_BUTTON_GROUP_HEIGHT * 0.5f);
    ASSERT_EQ(g_pressed, 1);
    ASSERT_EQ(sel, 1u);

    /* A label mixed in with icons keeps its text */
    static const char *const mixed[] = {NULL, "Two", NULL};
    opts.labels = mixed;
    g_text_log_count = 0;
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_NOT_NULL(test_find_logged_text("Two"));

    /* Neither labels nor icons: refused */
    opts.labels = NULL;
    opts.icons = NULL;
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(g_pressed, -1);

    free(buffer);
    PASS();
}

static void test_split_button(void)
{
    TEST(split_button);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);

    bool open = false;
    iui_button_group_options opts = {
        .kind = IUI_BUTTON_GROUP_SPLIT, .labels = g_labels, .menu_open = &open};
    group_frame(ctx, &opts, -1.f, 0.f);
    geometry(ctx, g_labels, 1, IUI_BUTTON_GROUP_GAP);
    g_row.x[1] = g_row.x[0] + g_row.w[0] + IUI_BUTTON_GROUP_GAP;
    g_row.w[1] = IUI_SPLIT_BUTTON_TRAILING_WIDTH;

    /* The label button is an action and leaves the menu alone */
    group_frame(ctx, &opts, center_x(0), center_y());
    ASSERT_EQ(g_pressed, 0);
    ASSERT_FALSE(open);

    /* The trailing button opens, then closes the menu */
    group_frame(ctx, &opts, center_x(1), center_y());
    ASSERT_EQ(g_pressed, 1);
    ASSERT_TRUE(open);
    group_frame(ctx, &opts, center_x(1), center_y());
    ASSERT_FALSE(open);

    /* Without a menu flag the trailing button only reports its press */
    opts.menu_open = NULL;
    group_frame(ctx, &opts, center_x(1), center_y());
    ASSERT_EQ(g_pressed, 1);

    free(buffer);
    PASS();
}

static void test_group_keyboard_activation(void)
{
    TEST(group_keyboard_activation);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    uint32_t sel = 0;
    iui_button_group_options opts = {
        .labels = g_labels, .count = 3, .selected = &sel};
    group_frame(ctx, &opts, -1.f, 0.f);

    /* Focus the second button by name and press Enter */
    iui_set_focus(ctx, "Week");
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_TRUE(iui_has_focus(ctx, "Week"));
    test_key(ctx, IUI_KEY_ENTER);
    group_frame(ctx, &opts, -1.f, 0.f);
    ASSERT_EQ(g_pressed, 1);
    ASSERT_EQ(sel, 1u);

    free(buffer);
    PASS();
}

static void test_group_squeezes_into_narrow_layout(void)
{
    TEST(group_squeezes_into_narrow_layout);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;

    uint32_t sel = 0;
    iui_button_group_options opts = {
        .labels = g_labels, .count = 3, .selected = &sel};
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 120, 200, 0);
    float right = ctx->layout.x + ctx->layout.width;
    iui_button_group(ctx, &opts);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* No button draws past the layout */
    int buttons = 0;
    for (int i = 0; i < g_box_log_count; i++) {
        if (g_box_log[i].rect.height != IUI_BUTTON_GROUP_HEIGHT)
            continue;
        buttons++;
        ASSERT_TRUE(g_box_log[i].rect.x + g_box_log[i].rect.width <=
                    right + 0.5f);
    }
    ASSERT_TRUE(buttons >= 3);

    free(buffer);
    PASS();
}

/* Shapes drawn with the clip in effect, to see which corners a half shows */
typedef struct {
    float x, w, r; /* a box's left and width, or an arc's center and radius */
    uint16_t clip_min_x, clip_max_x;
    bool arc;
} shape_entry;
static shape_entry g_shapes[256];
static int g_shape_count;
static uint16_t g_cur_min_x, g_cur_max_x;

static void shape_clip(uint16_t min_x,
                       uint16_t min_y,
                       uint16_t max_x,
                       uint16_t max_y,
                       void *user)
{
    (void) min_y, (void) max_y, (void) user;
    g_cur_min_x = min_x, g_cur_max_x = max_x;
}

static void shape_box(iui_rect_t rect, float r, uint32_t color, void *user)
{
    (void) color, (void) user;
    if (g_shape_count < 256)
        g_shapes[g_shape_count++] = (shape_entry) {
            rect.x, rect.width, r, g_cur_min_x, g_cur_max_x, false};
}

static void shape_arc(float cx,
                      float cy,
                      float radius,
                      float start,
                      float end,
                      float width,
                      uint32_t color,
                      void *user)
{
    (void) cy, (void) start, (void) end, (void) width, (void) color;
    (void) user;
    if (g_shape_count < 256)
        g_shapes[g_shape_count++] =
            (shape_entry) {cx, 0.f, radius, g_cur_min_x, g_cur_max_x, true};
}

/* The end button of a connected row is round at the row's end and has the small
 * corner toward its neighbor: the fill, the outline and the focus ring are each
 * painted per half, and no full-radius shape reaches into the inner half
 */
static void test_group_per_corner_shapes(void)
{
    TEST(group_per_corner_shapes);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, true);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.set_clip_rect = shape_clip;
    ctx->renderer.draw_box = shape_box;
    ctx->renderer.draw_arc = shape_arc;
    iui_button_group_options opts = {.labels = g_labels, .count = 3};
    float full = IUI_BUTTON_GROUP_HEIGHT * 0.5f;

    for (int outlined = 0; outlined < 2; outlined++) {
        opts.style = outlined ? IUI_BUTTON_OUTLINED : IUI_BUTTON_TONAL;
        iui_set_focus(ctx, "Day");
        g_shape_count = 0;
        g_cur_min_x = g_cur_max_x = 0;
        group_frame(ctx, &opts, -1.f, 0.f);
        geometry(ctx, g_labels, 3, IUI_BUTTON_GROUP_GAP);
        float mid = floorf(g_row.x[0] + g_row.w[0] * 0.5f);
        int inner_half = 0, round_half = 0;
        for (int i = 0; i < g_shape_count; i++) {
            const shape_entry *e = &g_shapes[i];
            /* Only what the first button paints: left of the second button */
            if (e->x > g_row.x[1] - 1.f)
                continue;
            bool inner_side = e->clip_min_x + 1.f >= mid;
            bool round_side = e->clip_max_x <= mid + 1.f;

            /* A shape of full radius must not show on the inner half; the focus
             * ring is larger by its offset and stroke
             */
            bool big = e->r > IUI_BUTTON_GROUP_INNER_CORNER +
                                  IUI_FOCUS_RING_OFFSET + IUI_FOCUS_RING_WIDTH +
                                  0.5f;
            /* An arc centered, or a box reaching, past the middle */
            bool past_mid = e->arc ? e->x > mid : e->x + e->w > mid;
            if (big && past_mid)
                ASSERT_TRUE(round_side);
            inner_half += inner_side && !big;
            round_half += round_side && e->r >= full - 0.5f;
        }
        /* Both halves are painted: inner corners right, round corners left */
        ASSERT_TRUE(inner_half > 0);
        ASSERT_TRUE(round_half > 0);
    }

    free(buffer);
    PASS();
}

static void test_group_invalid(void)
{
    TEST(group_invalid);
    ASSERT_EQ(iui_button_group(NULL, NULL), -1);

    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);
    ASSERT_EQ(iui_button_group(ctx, NULL), -1);
    ASSERT_EQ(iui_button_group(ctx, &(iui_button_group_options) {0}), -1);

    /* One button is no group; more than the maximum is a capacity error */
    float y = ctx->layout.y;
    ASSERT_EQ(
        iui_button_group(
            ctx, &(iui_button_group_options) {.labels = g_labels, .count = 1}),
        -1);
    ASSERT_EQ(iui_get_status(ctx), IUI_OK);
    const char *many[IUI_BUTTON_GROUP_MAX + 1];
    for (int i = 0; i <= IUI_BUTTON_GROUP_MAX; i++)
        many[i] = "x";
    ASSERT_EQ(iui_button_group(
                  ctx,
                  &(iui_button_group_options) {
                      .labels = many, .count = IUI_BUTTON_GROUP_MAX + 1}),
              -1);
    ASSERT_EQ(iui_get_status(ctx), IUI_ERR_CAPACITY);
    ASSERT_NEAR(ctx->layout.y, y, 0.001f);

    /* A null label is refused */
    static const char *const holes[] = {"a", NULL};
    ASSERT_EQ(
        iui_button_group(
            ctx, &(iui_button_group_options) {.labels = holes, .count = 2}),
        -1);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* Test Suite Runner */

void run_button_group_tests(void)
{
    SECTION_BEGIN("Button Group");
    test_group_single_select();
    test_group_multi_select();
    test_group_actions_keep_no_state();
    test_group_hover_tints_button();
    test_group_corners_and_colors();
    test_split_button();
    test_group_elevated_shadow();
    test_group_outlined_and_text();
    test_group_icon_only();
    test_group_keyboard_activation();
    test_group_squeezes_into_narrow_layout();
    test_group_per_corner_shapes();
    test_group_invalid();
    SECTION_END();
}
