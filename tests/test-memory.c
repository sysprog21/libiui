/*
 * Memory budget and configuration signature tests
 *
 * The context must fit the byte budget of the configured capacity preset, and a
 * client built with other capacities than the library must be refused by
 * iui_init() without touching the buffer.
 */

#include "common.h"

/* The budgets of the presets (configs/tiny_defconfig and configs/defconfig).
 * Other capacity choices have no budget; their size is only reported.
 */
#if IUI_MAX_WINDOWS == 2 && IUI_MAX_FOCUSABLE_WIDGETS == 32 && \
    IUI_STRING_BUFFER_SIZE == 256 && IUI_TEXT_CACHE_SIZE == 8
#define CONTEXT_BUDGET 8192u /* tiny: 8 KiB */
#elif IUI_MAX_WINDOWS == 16 && IUI_MAX_FOCUSABLE_WIDGETS == 256 && \
    IUI_STRING_BUFFER_SIZE == 2048 && IUI_TEXT_CACHE_SIZE == 64
#define CONTEXT_BUDGET 16384u /* default: 16 KiB */
#endif

/* The test build adds the runtime validation state to the context; the budget
 * is for the shipped layout without it
 */
#ifdef IUI_MD3_RUNTIME_VALIDATION
#define VALIDATION_BYTES sizeof(iui_md3_validation_state_t)
#else
#define VALIDATION_BYTES 0u
#endif

static void test_context_fits_budget(void)
{
    TEST(context_fits_budget);
    ASSERT_EQ(iui_min_memory_size(), sizeof(iui_context));
    size_t shipped = sizeof(iui_context) - VALIDATION_BYTES;
#ifdef CONTEXT_BUDGET
    if (shipped > CONTEXT_BUDGET) {
        printf("  [FAIL] context is %zu bytes, budget %u\n", shipped,
               CONTEXT_BUDGET);
        FAIL("context over budget");
        return;
    }
#endif
    if (g_verbose)
        printf("(%zu bytes) ", shipped);
    PASS();
}

/* Every capacity argument of the signature changes it, and so does swapping two
 * arguments of different value
 */
static void test_signature_covers_every_capacity(void)
{
#define SIG(w, sb, bd, bc, tc, sq, is, cs, il, br, fw, fs, ce, ck, ps, cf)     \
    IUI_CONFIG_SIGNATURE_OF(w, sb, bd, bc, tc, sq, is, cs, il, br, fw, fs, ce, \
                            ck, ps, cf)
    TEST(signature_covers_every_capacity);
    uint32_t base = IUI_CONFIG_SIGNATURE;
    ASSERT_EQ(
        base,
        SIG(IUI_MAX_WINDOWS, IUI_STRING_BUFFER_SIZE, IUI_MAX_LAYOUT_DEPTH,
            IUI_MAX_LAYOUT_CHILDREN, IUI_MAX_TABLE_COLS, IUI_SEARCH_QUERY_SIZE,
            IUI_ID_STACK_SIZE, IUI_CLIP_STACK_SIZE, IUI_MAX_INPUT_LAYERS,
            IUI_MAX_BLOCKING_REGIONS, IUI_MAX_FOCUSABLE_WIDGETS,
            IUI_FRAME_ID_SLOTS, IUI_TEXT_CACHE_SIZE,
            (IUI_TEXT_CACHE_SIZE) ? (IUI_TEXT_CACHE_KEY_SIZE) : 0,
            IUI_STATE_SIGNATURE, sizeof(iui_config_t)));

    enum { N = 16 };
    uint32_t v[N] = {IUI_MAX_WINDOWS,
                     IUI_STRING_BUFFER_SIZE,
                     IUI_MAX_LAYOUT_DEPTH,
                     IUI_MAX_LAYOUT_CHILDREN,
                     IUI_MAX_TABLE_COLS,
                     IUI_SEARCH_QUERY_SIZE,
                     IUI_ID_STACK_SIZE,
                     IUI_CLIP_STACK_SIZE,
                     IUI_MAX_INPUT_LAYERS,
                     IUI_MAX_BLOCKING_REGIONS,
                     IUI_MAX_FOCUSABLE_WIDGETS,
                     IUI_FRAME_ID_SLOTS,
                     IUI_TEXT_CACHE_SIZE,
                     (IUI_TEXT_CACHE_SIZE) ? (IUI_TEXT_CACHE_KEY_SIZE) : 0,
                     IUI_STATE_SIGNATURE,
                     (uint32_t) sizeof(iui_config_t)};
    for (int i = 0; i < N; i++) {
        uint32_t w[N];
        memcpy(w, v, sizeof(w));
        w[i] += 1;
        ASSERT_TRUE(SIG(w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8],
                        w[9], w[10], w[11], w[12], w[13], w[14],
                        w[15]) != base);
    }
    /* A client with 8 windows where the library has IUI_MAX_WINDOWS */
    ASSERT_TRUE(IUI_MAX_WINDOWS == 8 ||
                SIG(8, v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9],
                    v[10], v[11], v[12], v[13], v[14], v[15]) != base);
    PASS();
#undef SIG
}

/* The size of every caller-owned struct of the signature changes the signature
 */
static void test_signature_covers_every_state_struct(void)
{
#define STATES(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u) \
    IUI_STATE_SIGNATURE_OF(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, \
                           r, s, t, u)
    TEST(signature_covers_every_state_struct);
    enum { N = 21 };
    uint32_t v[N] = {sizeof(iui_edit_state),
                     sizeof(iui_range_slider_state),
                     sizeof(iui_snackbar_state),
                     sizeof(iui_scroll_state),
                     sizeof(iui_menu_state),
                     sizeof(iui_dialog_state),
                     sizeof(iui_date_picker_state),
                     sizeof(iui_time_picker_state),
                     sizeof(iui_fullscreen_dialog_state),
                     sizeof(iui_search_view_state),
                     sizeof(iui_nav_rail_state),
                     sizeof(iui_nav_bar_state),
                     sizeof(iui_nav_drawer_state),
                     sizeof(iui_side_sheet_state),
                     sizeof(iui_carousel_state),
                     sizeof(iui_table_state),
                     sizeof(iui_bottom_sheet_state),
                     sizeof(iui_bottom_app_bar_state),
                     sizeof(iui_toolbar_state),
                     sizeof(iui_memory_stats_t),
                     sizeof(iui_theme_t)};
    ASSERT_EQ(IUI_STATE_SIGNATURE,
              STATES(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9],
                     v[10], v[11], v[12], v[13], v[14], v[15], v[16], v[17],
                     v[18], v[19], v[20]));
    for (int i = 0; i < N; i++) {
        uint32_t w[N];
        memcpy(w, v, sizeof(w));
        w[i] += 4;
        ASSERT_TRUE(STATES(w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8],
                           w[9], w[10], w[11], w[12], w[13], w[14], w[15],
                           w[16], w[17], w[18], w[19],
                           w[20]) != IUI_STATE_SIGNATURE);
    }
    PASS();
#undef STATES
}

static void test_init_refuses_signature_mismatch(void)
{
    TEST(init_refuses_signature_mismatch);
    void *buffer = malloc(iui_min_memory_size());
    ASSERT_NOT_NULL(buffer);
    memset(buffer, 0xA5, iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer =
            {
                .draw_box = mock_draw_box,
                .draw_text = mock_draw_text,
                .set_clip_rect = mock_set_clip,
                .text_width = mock_text_width,
            },
    };

    /* A mismatch fails cleanly and leaves the buffer alone */
    ASSERT_NULL(iui_init_checked(&config, IUI_CONFIG_SIGNATURE ^ 1u));
    ASSERT_EQ(iui_init_result(), IUI_INIT_ERR_MISMATCH);
    const unsigned char *bytes = buffer;
    for (size_t i = 0; i < iui_min_memory_size(); i++) {
        if (bytes[i] != 0xA5) {
            FAIL("buffer written on mismatch");
            free(buffer);
            return;
        }
    }

    /* A bad configuration is told apart from a mismatch */
    iui_config_t bad = config;
    bad.font_height = 0.f;
    ASSERT_NULL(iui_init(&bad));
    ASSERT_EQ(iui_init_result(), IUI_INIT_ERR_CONFIG);
    bad = config;
    bad.renderer.draw_box = NULL;
    ASSERT_NULL(iui_init(&bad));
    ASSERT_EQ(iui_init_result(), IUI_INIT_ERR_RENDERER);

    /* The header's signature, and the unchecked symbol, both work */
    iui_context *ctx = iui_init(&config);
    ASSERT_NOT_NULL(ctx);
    ASSERT_EQ(iui_init_result(), IUI_INIT_OK);
    ASSERT_NOT_NULL((iui_init) (&config));
    ASSERT_EQ(iui_init_result(), IUI_INIT_OK);
    free(buffer);
    PASS();
}

/* The text width is the same with and without the cache compiled in, and the
 * hooks never fail when it is compiled out
 */
static void test_text_width_without_cache(void)
{
    TEST(text_width_without_cache);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_text_cache_enable(ctx, true);
    float w = iui_get_text_width(ctx, "Hello");
    ASSERT_NEAR(w, mock_text_width("Hello", NULL), 0.001f);
    ASSERT_NEAR(iui_get_text_width(ctx, "Hello"), w, 0.001f);
    int hits = -1, misses = -1;
    iui_text_cache_stats(ctx, &hits, &misses);
#if IUI_TEXT_CACHE_SIZE == 0
    ASSERT_EQ(hits, 0);
    ASSERT_EQ(misses, 0);
#else
    ASSERT_EQ(hits, 1);
    ASSERT_EQ(misses, 1);
#endif
    iui_text_cache_clear(ctx);
    free(buffer);
    PASS();
}

/* Each byte of the context is in one category: the listed members do not
 * overlap, and the categories sum to the context size the application allocates
 */
static void test_memory_categories_sum(void)
{
    TEST(memory_categories_sum);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_memory_stats_t stats;
    ASSERT_TRUE(iui_get_memory_stats(ctx, &stats, false));
    ASSERT_EQ(stats.core + stats.text_cache + stats.focus_tables +
                  stats.layer_stacks + stats.windows + stats.other,
              iui_min_memory_size());

    /* The accounted members are disjoint byte ranges of the context */
    struct {
        size_t begin, end;
    } range[32];
    size_t n = 0;
    size_t listed = 0;
#define RANGE(category, member)                                  \
    do {                                                         \
        if (n < sizeof(range) / sizeof(range[0])) {              \
            range[n].begin = offsetof(iui_context, member);      \
            range[n].end = range[n].begin + sizeof(ctx->member); \
        }                                                        \
        listed += sizeof(ctx->member);                           \
        n++;                                                     \
    } while (0);
    IUI_CONTEXT_ACCOUNTED(RANGE)
#undef RANGE
    ASSERT_TRUE(n <= sizeof(range) / sizeof(range[0]));
    for (size_t i = 0; i < n; i++)
        for (size_t j = i + 1; j < n; j++)
            ASSERT_TRUE(range[i].end <= range[j].begin ||
                        range[j].end <= range[i].begin);
    ASSERT_EQ(stats.core, sizeof(iui_context) - listed);

    /* What is not in a named category is the core; it is not empty */
    ASSERT_TRUE(stats.core > 0);
    ASSERT_TRUE(stats.windows >= IUI_MAX_WINDOWS * sizeof(iui_window));
    ASSERT_TRUE(stats.other >= IUI_STRING_BUFFER_SIZE);
#if IUI_TEXT_CACHE_SIZE == 0
    ASSERT_EQ(stats.text_cache, 0u);
#else
    ASSERT_TRUE(stats.text_cache > 0);
#endif

    ASSERT_FALSE(iui_get_memory_stats(NULL, &stats, false));
    ASSERT_FALSE(iui_get_memory_stats(ctx, NULL, false));
    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
/* A known workload reaches exact marks; reset restarts them from zero (not from
 * the fill in use), and a fresh context starts at zero
 */
static void test_memory_high_water_marks(void)
{
    TEST(memory_high_water_marks);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_memory_stats_t stats;
    ASSERT_TRUE(iui_get_memory_stats(ctx, &stats, false));
    ASSERT_EQ(stats.windows_used.peak, 0u);
    ASSERT_EQ(stats.box_depth.peak, 0u);
    ASSERT_EQ(stats.focus_widgets.peak, 0u);
    ASSERT_EQ(stats.windows_used.capacity, (uint32_t) IUI_MAX_WINDOWS);
    ASSERT_EQ(stats.box_depth.capacity, (uint32_t) IUI_MAX_LAYOUT_DEPTH);
    ASSERT_EQ(stats.id_depth.capacity, (uint32_t) IUI_ID_STACK_SIZE);

#define MIN_OF(a, b) ((a) < (b) ? (a) : (b))
    enum {
        WINDOWS = MIN_OF(2, IUI_MAX_WINDOWS),
        BOXES = MIN_OF(2, IUI_MAX_LAYOUT_DEPTH),
        IDS = MIN_OF(3, IUI_ID_STACK_SIZE),
        CLIPS = MIN_OF(2, IUI_CLIP_STACK_SIZE - 1),
        BUTTONS = MIN_OF(3, IUI_MAX_FOCUSABLE_WIDGETS),
    };

    /* Two windows, two nested boxes, three nested IDs, two clips, three buttons
     * in the first frame, one in the next
     */
    iui_layout_opts_t box = {.child_count = 1};
    for (int frame = 0; frame < 2; frame++) {
        iui_begin_frame(ctx, 1.f / 60.f);
        ASSERT_TRUE(iui_begin_window(ctx, "A", 0, 0, 300, 300, 0));
        if (frame == 0) {
            for (int i = 0; i < BOXES; i++) {
                ASSERT_TRUE(iui_layout_begin(ctx, &box));
                iui_layout_next(ctx, NULL);
            }
            for (int i = 0; i < IDS; i++)
                ASSERT_TRUE(iui_push_id(ctx, &i, sizeof(i)));
            for (int i = 0; i < IDS; i++)
                iui_pop_id(ctx);
            for (int i = 0; i < CLIPS; i++)
                ASSERT_TRUE(iui_push_clip(
                    ctx, (iui_rect_t) {0, 0, 50.f - i, 50.f - i}));
            for (int i = 0; i < CLIPS; i++)
                iui_pop_clip(ctx);
            for (int i = 0; i < BOXES; i++)
                iui_layout_end(ctx);
            for (int i = 0; i < BUTTONS; i++) {
                char label[8];
                snprintf(label, sizeof(label), "B%d", i);
                iui_button(ctx, &(iui_button_options) {.label = label});
                iui_newline(ctx);
            }
        } else {
            iui_button(ctx, &(iui_button_options) {.label = "B0"});
        }
        iui_end_window(ctx);
        if (frame == 0 && WINDOWS > 1) {
            ASSERT_TRUE(iui_begin_window(ctx, "B", 0, 0, 100, 100, 0));
            iui_end_window(ctx);
        }
        iui_end_frame(ctx);
        ASSERT_EQ(iui_get_status(ctx), IUI_OK);
    }

    ASSERT_TRUE(iui_get_memory_stats(ctx, &stats, false));
    ASSERT_EQ(stats.windows_used.peak, (uint32_t) WINDOWS);
    ASSERT_EQ(stats.box_depth.peak, (uint32_t) BOXES);
    ASSERT_EQ(stats.id_depth.peak, (uint32_t) IDS);
    ASSERT_EQ(stats.clip_depth.peak,
              (uint32_t) CLIPS + 1u); /* + the window's */
    ASSERT_EQ(stats.focus_widgets.peak, (uint32_t) BUTTONS);
    ASSERT_TRUE(stats.frame_ids.peak >= (uint32_t) BUTTONS);

    /* Reading does not lower the marks; a frame does not either */
    iui_memory_stats_t again;
    ASSERT_TRUE(iui_get_memory_stats(ctx, &again, true));
    ASSERT_EQ(memcmp(&stats, &again, sizeof(stats)), 0);

    /* After the reset the marks restart from zero, except the window table,
     * which only grows
     */
    ASSERT_TRUE(iui_get_memory_stats(ctx, &stats, false));
    ASSERT_EQ(stats.box_depth.peak, 0u);
    ASSERT_EQ(stats.id_depth.peak, 0u);
    ASSERT_EQ(stats.clip_depth.peak, 0u);
    ASSERT_EQ(stats.focus_widgets.peak, 0u);
    ASSERT_EQ(stats.windows_used.peak, (uint32_t) WINDOWS);

    /* And they count again from there */
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_TRUE(iui_begin_window(ctx, "A", 0, 0, 300, 300, 0));
    iui_button(ctx, &(iui_button_options) {.label = "B0"});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_get_memory_stats(ctx, &stats, false));
    ASSERT_EQ(stats.focus_widgets.peak, 1u);
    free(buffer);
    PASS();
}
#endif

/* A table past its capacity is refused, and its mark stops at the capacity */
static void test_memory_mark_stops_at_capacity(void)
{
    TEST(memory_mark_stops_at_capacity);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_begin_frame(ctx, 1.f / 60.f);
    ASSERT_TRUE(iui_begin_window(ctx, "A", 0, 0, 300, 300, 0));
    for (int i = 0; i < IUI_ID_STACK_SIZE + 2; i++)
        iui_push_id(ctx, &i, sizeof(i));
    iui_memory_stats_t stats;
    ASSERT_TRUE(iui_get_memory_stats(ctx, &stats, false));
    ASSERT_EQ(stats.id_depth.peak, stats.id_depth.capacity);
    ASSERT_EQ(iui_get_status(ctx), IUI_ERR_CAPACITY);
    for (int i = 0; i < IUI_ID_STACK_SIZE; i++)
        iui_pop_id(ctx);
    iui_end_window(ctx);
    iui_end_frame(ctx);
    free(buffer);
    PASS();
}

/* Bytes of state that one widget, window or table entry costs. The table in
 * docs/capacity.md must list (checked for the default capacities only) these
 * numbers.
 */
typedef struct {
    const char *name;
    size_t bytes;
} cost_row;

#define STATE_COST(type) {#type, sizeof(type)}
#define MEMBER_COST(name, member) {name, sizeof(((iui_context *) 0)->member[0])}
#if defined(CONTEXT_BUDGET) && CONTEXT_BUDGET == 16384u
static const cost_row cost_rows[] = {
    {"iui_window", sizeof(iui_window)},
    {"focusable widget", sizeof(((iui_context *) 0)->focus_order[0]) +
                             sizeof(((iui_context *) 0)->focus_keys[0]) +
                             sizeof(((iui_context *) 0)->focus_windows[0]) +
                             sizeof(((iui_context *) 0)->focus_centers[0])},
    MEMBER_COST("frame ID slot", frame_ids),
    MEMBER_COST("clip stack entry", clip.stack),
    MEMBER_COST("ID stack entry", id_stack),
    MEMBER_COST("box stack entry", box_stack),
    MEMBER_COST("modal stack entry", modal.stack),
    STATE_COST(iui_edit_state),
    STATE_COST(iui_range_slider_state),
    STATE_COST(iui_snackbar_state),
    STATE_COST(iui_scroll_state),
    STATE_COST(iui_menu_state),
    STATE_COST(iui_dialog_state),
    STATE_COST(iui_date_picker_state),
    STATE_COST(iui_time_picker_state),
    STATE_COST(iui_fullscreen_dialog_state),
    STATE_COST(iui_search_view_state),
    STATE_COST(iui_table_state),
    STATE_COST(iui_nav_rail_state),
    STATE_COST(iui_nav_bar_state),
    STATE_COST(iui_nav_drawer_state),
    STATE_COST(iui_side_sheet_state),
    STATE_COST(iui_carousel_state),
    STATE_COST(iui_bottom_sheet_state),
    STATE_COST(iui_bottom_app_bar_state),
};

/* The rows of the cost table in docs/capacity.md, between its markers: each is
 * "- `name`: bytes" and must match the row of the same name above
 */
static void test_memory_cost_table_matches_doc(void)
{
    TEST(memory_cost_table_matches_doc);
    if (sizeof(void *) != 8) {
        printf("(the table is for 64-bit pointers) ");
        PASS();
        return;
    }
    FILE *f = fopen("docs/capacity.md", "r");
    if (!f) {
        printf("(docs/capacity.md not found: run from the repository root) ");
        PASS();
        return;
    }
    size_t rows = sizeof(cost_rows) / sizeof(cost_rows[0]);
    bool seen[sizeof(cost_rows) / sizeof(cost_rows[0])] = {false};
    char line[256];
    bool inside = false;
    int bad = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "<!-- cost-table -->")) {
            inside = true;
            continue;
        }
        if (strstr(line, "<!-- /cost-table -->"))
            break;
        char name[64];
        unsigned long bytes;
        if (!inside || sscanf(line, "- `%63[^`]`: %lu", name, &bytes) != 2)
            continue;
        bool found = false;
        for (size_t i = 0; i < rows; i++) {
            if (strcmp(cost_rows[i].name, name))
                continue;
            found = seen[i] = true;
            if (cost_rows[i].bytes != bytes) {
                printf("\n  %s: doc says %lu, sizeof is %zu", name, bytes,
                       cost_rows[i].bytes);
                bad++;
            }
        }
        if (!found) {
            printf("\n  %s: in the doc, not in the test", name);
            bad++;
        }
    }
    fclose(f);
    for (size_t i = 0; i < rows; i++)
        if (!seen[i]) {
            printf("\n  %s (%zu bytes): missing from the doc",
                   cost_rows[i].name, cost_rows[i].bytes);
            bad++;
        }
    if (bad) {
        FAIL("docs/capacity.md cost table is out of date");
        return;
    }
    PASS();
}
#endif

void run_memory_tests(void)
{
    SECTION_BEGIN("Memory Budget & Configuration Signature");
    printf("  sizeof(iui_context) = %zu bytes\n", sizeof(iui_context));
    test_context_fits_budget();
    test_signature_covers_every_capacity();
    test_signature_covers_every_state_struct();
    test_init_refuses_signature_mismatch();
    test_text_width_without_cache();
    test_memory_categories_sum();
#if defined(CONFIG_MODULE_BASIC)
    test_memory_high_water_marks();
#endif
    test_memory_mark_stops_at_capacity();
#if defined(CONTEXT_BUDGET) && CONTEXT_BUDGET == 16384u
    test_memory_cost_table_matches_doc();
#endif
    SECTION_END();
}
