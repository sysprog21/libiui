/*
 * Memory budget and configuration signature tests
 *
 * The context must fit the byte budget of the configured capacity preset, and
 * a client built with other capacities than the library must be refused by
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
#define SIG(w, sb, bd, bc, tc, sq, is, cs, il, br, fw, fs, ce, ck, st, ss, se) \
    IUI_CONFIG_SIGNATURE_OF(w, sb, bd, bc, tc, sq, is, cs, il, br, fw, fs, ce, \
                            ck, st, ss, se)
    TEST(signature_covers_every_capacity);
    uint32_t base = IUI_CONFIG_SIGNATURE;
    ASSERT_EQ(
        base,
        SIG(IUI_MAX_WINDOWS, IUI_STRING_BUFFER_SIZE, IUI_MAX_BOX_DEPTH,
            IUI_MAX_BOX_CHILDREN, IUI_MAX_TABLE_COLS, IUI_SEARCH_QUERY_SIZE,
            IUI_ID_STACK_SIZE, IUI_CLIP_STACK_SIZE, IUI_MAX_INPUT_LAYERS,
            IUI_MAX_BLOCKING_REGIONS, IUI_MAX_FOCUSABLE_WIDGETS,
            IUI_FRAME_ID_SLOTS, IUI_TEXT_CACHE_SIZE, IUI_TEXT_CACHE_KEY_SIZE,
            sizeof(iui_table_state), sizeof(iui_search_view_state),
            sizeof(iui_edit_state)));

    enum { N = 17 };
    uint32_t v[N] = {IUI_MAX_WINDOWS,
                     IUI_STRING_BUFFER_SIZE,
                     IUI_MAX_BOX_DEPTH,
                     IUI_MAX_BOX_CHILDREN,
                     IUI_MAX_TABLE_COLS,
                     IUI_SEARCH_QUERY_SIZE,
                     IUI_ID_STACK_SIZE,
                     IUI_CLIP_STACK_SIZE,
                     IUI_MAX_INPUT_LAYERS,
                     IUI_MAX_BLOCKING_REGIONS,
                     IUI_MAX_FOCUSABLE_WIDGETS,
                     IUI_FRAME_ID_SLOTS,
                     IUI_TEXT_CACHE_SIZE,
                     IUI_TEXT_CACHE_KEY_SIZE,
                     (uint32_t) sizeof(iui_table_state),
                     (uint32_t) sizeof(iui_search_view_state),
                     (uint32_t) sizeof(iui_edit_state)};
    for (int i = 0; i < N; i++) {
        uint32_t w[N];
        memcpy(w, v, sizeof(w));
        w[i] += 1;
        ASSERT_TRUE(SIG(w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8],
                        w[9], w[10], w[11], w[12], w[13], w[14], w[15],
                        w[16]) != base);
    }
    /* A client with 8 windows where the library has IUI_MAX_WINDOWS */
    ASSERT_TRUE(IUI_MAX_WINDOWS == 8 ||
                SIG(8, v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9],
                    v[10], v[11], v[12], v[13], v[14], v[15], v[16]) != base);
    PASS();
#undef SIG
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

void run_memory_tests(void)
{
    SECTION_BEGIN("Memory Budget & Configuration Signature");
    test_context_fits_budget();
    test_signature_covers_every_capacity();
    test_init_refuses_signature_mismatch();
    test_text_width_without_cache();
    SECTION_END();
}
