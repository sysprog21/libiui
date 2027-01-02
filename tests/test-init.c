/*
 * Initialization & Configuration Tests
 *
 * Tests for iui_init(), iui_config_t validation, memory requirements, and
 * bounds/limit enforcement.
 */

#include "common.h"

/* Initialization Tests */

static void test_init_null_buffer(void)
{
    TEST(init_null_buffer);
    iui_config_t config = {
        .buffer = NULL,
        .font_height = 16.0f,
        .renderer =
            {
                .draw_box = mock_draw_box,
                .draw_text = mock_draw_text,
                .set_clip_rect = mock_set_clip,
                .text_width = mock_text_width,
            },
    };
    ASSERT_NULL(iui_init(&config));
    PASS();
}

static void test_init_zero_font_height(void)
{
    TEST(init_zero_font_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 0.0f,
        .renderer =
            {
                .draw_box = mock_draw_box,
                .draw_text = mock_draw_text,
                .set_clip_rect = mock_set_clip,
                .text_width = mock_text_width,
            },
    };
    ASSERT_NULL(iui_init(&config));
    free(buffer);
    PASS();
}

static void test_init_negative_font_height(void)
{
    TEST(init_negative_font_height);
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = -10.0f,
        .renderer =
            {
                .draw_box = mock_draw_box,
                .draw_text = mock_draw_text,
                .set_clip_rect = mock_set_clip,
                .text_width = mock_text_width,
            },
    };
    ASSERT_NULL(iui_init(&config));
    free(buffer);
    PASS();
}

static void test_init_missing_draw_box(void)
{
    TEST(init_missing_draw_box);
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.0f,
        .renderer =
            {
                .draw_box = NULL,
                .draw_text = mock_draw_text,
                .set_clip_rect = mock_set_clip,
                .text_width = mock_text_width,
            },
    };
    ASSERT_NULL(iui_init(&config));
    free(buffer);
    PASS();
}

static void test_init_missing_set_clip(void)
{
    TEST(init_missing_set_clip);
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.0f,
        .renderer =
            {
                .draw_box = mock_draw_box,
                .draw_text = mock_draw_text,
                .set_clip_rect = NULL,
                .text_width = mock_text_width,
            },
    };
    ASSERT_NULL(iui_init(&config));
    free(buffer);
    PASS();
}

static void test_def_is_valid(void)
{
    TEST(def_is_valid);
    void *buffer = malloc(iui_min_memory_size());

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
    ASSERT_NOT_NULL(iui_init(&config));
    ASSERT_NULL(iui_init(NULL));

    config.buffer_size--;
    ASSERT_NULL(iui_init(&config));
    config.buffer_size++;

    config.font_height = NAN;
    ASSERT_NULL(iui_init(&config));
    config.font_height = 16.f;

    const iui_vector_t incomplete_vector = {0};
    config.vector = &incomplete_vector;
    ASSERT_NULL(iui_init(&config));
    config.vector = NULL;

    config.renderer.draw_text = NULL;
    ASSERT_NULL(iui_init(&config));

    free(buffer);
    PASS();
}

static void test_min_memory_size(void)
{
    TEST(min_memory_size);
    size_t size = iui_min_memory_size();
    ASSERT_TRUE(size >= 1024);
    ASSERT_TRUE(size < 65536);
    PASS();
}

/* Bounds & Limit Enforcement Tests */

static void test_id_stack_underflow(void)
{
    TEST(id_stack_underflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 200, 200, 0);

    iui_pop_id(ctx);
    iui_pop_id(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_window_limit(void)
{
    TEST(window_limit);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);

    char name[32];
    for (int i = 0; i < IUI_MAX_WINDOWS; i++) {
        snprintf(name, sizeof(name), "Window%d", i);
        ASSERT_TRUE(iui_begin_window(ctx, name, (float) (i * 10),
                                     (float) (i * 10), 100, 100, 0));
        iui_end_window(ctx);
    }

    ASSERT_FALSE(iui_begin_window(ctx, "Overflow", 0, 0, 100, 100, 0));
    iui_end_window(ctx);

    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

static void test_box_children_limit(void)
{
    TEST(box_children_limit);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 800, 600, 0);

    /* child_count > IUI_MAX_LAYOUT_CHILDREN should be rejected */
    ASSERT_FALSE(iui_layout_begin(
        ctx, &(iui_layout_opts_t) {.child_count = 32, .cross = 30.0f}));
    ASSERT_EQ(ctx->box_depth, 0);

    /* Valid count should work */
    iui_layout_begin(
        ctx, &(iui_layout_opts_t) {.child_count = IUI_MAX_LAYOUT_CHILDREN,
                                   .cross = 30.0f,
                                   .gap = 4.0f});
    for (int i = 0; i < IUI_MAX_LAYOUT_CHILDREN; i++)
        iui_layout_next(ctx, NULL);
    iui_layout_end(ctx);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

/* String Buffer Safety Tests */

static void test_text_format_overflow(void)
{
    TEST(text_format_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    char long_str[4096];
    memset(long_str, 'A', sizeof(long_str) - 1);
    long_str[sizeof(long_str) - 1] = '\0';

    iui_text(ctx, IUI_ALIGN_LEFT, "%s", long_str);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
static void test_slider_format_overflow(void)
{
    TEST(slider_format_overflow);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_begin_frame(ctx, 1.0f / 60.0f);
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0);

    char long_fmt[256];
    memset(long_fmt, '%', sizeof(long_fmt) - 2);
    long_fmt[sizeof(long_fmt) - 2] = 'f';
    long_fmt[sizeof(long_fmt) - 1] = '\0';

    float value = 50.0f;
    iui_slider(
        ctx, &value, 0.0f, 100.0f, 1.0f,
        &(iui_slider_options) {.start_text = "Test", .value_format = long_fmt});
    ASSERT_NEAR(value, 50.0f, 0.001f);

    iui_end_window(ctx);
    iui_end_frame(ctx);

    free(buffer);
    PASS();
}
#endif

static void test_text_width_vec_edge_cases(void)
{
    TEST(text_width_vec_edge_cases);

    float w = iui_text_width_vec("", 16.0f);
    ASSERT_NEAR(w, 0.0f, 0.001f);

    w = iui_text_width_vec("Hello", 16.0f);
    ASSERT_TRUE(w > 0.0f);

    w = iui_text_width_vec("Hello", 0.0f);
    ASSERT_TRUE(w >= 0.0f);

    w = iui_text_width_vec("A", 0.001f);
    ASSERT_TRUE(w >= 0.0f);

    ASSERT_NEAR(iui_text_width_vec(NULL, 16.f), 0.f, 0.001f);
    ASSERT_NEAR(iui_text_width_vec("\xc3\xa9", 16.f),
                iui_text_width_vec("\x01", 16.f), 0.001f);

    PASS();
}

/* The extension's size, alignment and offsets are fixed: it can only grow at
 * the end, so an application built against an older header stays valid
 */
static void test_renderer_ext_layout(void)
{
    TEST(renderer_ext_layout);
    ASSERT_TRUE(sizeof(iui_renderer_ext_t) >= 16u + 2 * sizeof(void *));
    ASSERT_EQ(_Alignof(iui_renderer_ext_t), _Alignof(uint64_t));
    ASSERT_EQ(offsetof(iui_renderer_ext_t, size), 0u);
    ASSERT_EQ(offsetof(iui_renderer_ext_t, version), 4u);
    ASSERT_EQ(offsetof(iui_renderer_ext_t, caps), 8u);
    ASSERT_EQ(offsetof(iui_renderer_ext_t, overflowed), 16u);
    ASSERT_EQ(offsetof(iui_renderer_ext_t, draw_text_vec),
              16u + sizeof(void *));
    ASSERT_EQ(IUI_RENDERER_EXT_VERSION, 3u);
    PASS();
}

static void vec_nop_move(float x, float y, void *user)
{
    (void) x, (void) y, (void) user;
}

static void
vec_nop_curve(float a, float b, float c, float d, float e, float f, void *user)
{
    (void) a, (void) b, (void) c, (void) d, (void) e, (void) f, (void) user;
}

static void vec_nop_stroke(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
}

static bool vec_nop_hook(void *user)
{
    (void) user;
    return false;
}

static void vec_nop_text(float x,
                         float y,
                         const char *text,
                         float font_height,
                         int ascent,
                         uint32_t color,
                         void *user)
{
    (void) x, (void) y, (void) text, (void) font_height, (void) ascent;
    (void) color, (void) user;
}

/* NULL context or extension, a size below the header, unknown bits and a newer
 * version, and setting the extension twice
 */
static void test_renderer_ext_contract(void)
{
    TEST(renderer_ext_contract);
    void *buffer = malloc(iui_min_memory_size());
    ASSERT_NOT_NULL(buffer);
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    ASSERT_FALSE(iui_set_renderer_ext(NULL, NULL));
    ASSERT_FALSE(iui_set_renderer_ext(
        NULL, &(iui_renderer_ext_t) {.size = sizeof(iui_renderer_ext_t)}));
    ASSERT_EQ(ctx->renderer_caps, 0u);

    /* NULL means the defaults */
    ASSERT_TRUE(iui_set_renderer_ext(ctx, NULL));
    ASSERT_EQ(ctx->renderer_caps, 0u);

    /* A size below the header is refused and changes nothing */
    iui_renderer_ext_t ext = {.size = sizeof(ext),
                              .version = IUI_RENDERER_EXT_VERSION,
                              .caps = IUI_RENDERER_CAP_VECTOR_TEXT};
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &ext));
    ASSERT_EQ(ctx->renderer_caps, IUI_RENDERER_CAP_VECTOR_TEXT);
    iui_renderer_ext_t small = ext;
    small.caps = 0;
    small.size = offsetof(iui_renderer_ext_t, caps) - 1;
    ASSERT_FALSE(iui_set_renderer_ext(ctx, &small));
    ASSERT_EQ(ctx->renderer_caps, IUI_RENDERER_CAP_VECTOR_TEXT);

    /* A size that stops before caps reads caps as zero, whatever memory holds
     */
    small.size = offsetof(iui_renderer_ext_t, caps);
    small.caps = ~UINT64_C(0);
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &small));
    ASSERT_EQ(ctx->renderer_caps, 0u);
    /* ... and so does one that covers only part of it */
    small.size = offsetof(iui_renderer_ext_t, caps) + 1;
    small.caps = IUI_RENDERER_CAP_VECTOR_TEXT;
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &small));
    ASSERT_EQ(ctx->renderer_caps, 0u);

    /* Unknown bits and a future version are ignored; a larger size is read only
     * up to the known fields
     */
    struct {
        iui_renderer_ext_t base;
        uint64_t future[4];
    } big = {
        .base = {.size = sizeof(big),
                 .version = IUI_RENDERER_EXT_VERSION + 7,
                 .caps = IUI_RENDERER_CAP_VECTOR_TEXT | (UINT64_C(1) << 40)},
        .future = {~UINT64_C(0), ~UINT64_C(0), ~UINT64_C(0), ~UINT64_C(0)}};
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &big.base));
    ASSERT_EQ(ctx->renderer_caps, IUI_RENDERER_CAP_VECTOR_TEXT);
    small.caps = UINT64_C(1) << 63;
    small.size = sizeof(small);
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &small));
    ASSERT_EQ(ctx->renderer_caps, 0u);

    /* The drop report is read only when it lies whole within the size, and is
     * cleared by NULL like the capabilities
     */
    iui_renderer_ext_t hook = {.size = sizeof(hook),
                               .version = IUI_RENDERER_EXT_VERSION,
                               .overflowed = vec_nop_hook};
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &hook));
    ASSERT_TRUE(ctx->renderer_overflowed == vec_nop_hook);
    hook.size = offsetof(iui_renderer_ext_t, overflowed);
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &hook));
    ASSERT_TRUE(ctx->renderer_overflowed == NULL);
    hook.size = sizeof(hook);
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &hook));
    ASSERT_TRUE(iui_set_renderer_ext(ctx, NULL));
    ASSERT_TRUE(ctx->renderer_overflowed == NULL);

    /* The vector text hook needs version 3 and a size that covers it, and is
     * cleared by NULL
     */
    iui_renderer_ext_t text = {.size = sizeof(text),
                               .version = IUI_RENDERER_EXT_VERSION,
                               .draw_text_vec = vec_nop_text};
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &text));
    ASSERT_TRUE(ctx->renderer_text_vec == vec_nop_text);
    text.version = 2u;
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &text));
    ASSERT_TRUE(ctx->renderer_text_vec == NULL);
    text.version = IUI_RENDERER_EXT_VERSION;
    text.size = offsetof(iui_renderer_ext_t, draw_text_vec) + 1;
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &text));
    ASSERT_TRUE(ctx->renderer_text_vec == NULL);
    text.size = sizeof(text);
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &text));
    ASSERT_TRUE(iui_set_renderer_ext(ctx, NULL));
    ASSERT_TRUE(ctx->renderer_text_vec == NULL);

    /* The library keeps a copy, not the pointer */
    iui_renderer_ext_t temp = ext;
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &temp));
    temp.caps = 0;
    ASSERT_EQ(ctx->renderer_caps, IUI_RENDERER_CAP_VECTOR_TEXT);
    ASSERT_TRUE(iui_set_renderer_ext(ctx, NULL));
    ASSERT_EQ(ctx->renderer_caps, 0u);
    free(buffer);
    PASS();
}

/* A set bit overrides the raster-text inference, a clear bit restores it, and a
 * bit with nothing to switch to has no effect
 */
static void test_renderer_ext_vector_text(void)
{
    TEST(renderer_ext_vector_text);
    static const iui_vector_t vector = {.path_move = vec_nop_move,
                                        .path_line = vec_nop_move,
                                        .path_curve = vec_nop_curve,
                                        .path_stroke = vec_nop_stroke};
    const iui_renderer_ext_t on = {.size = sizeof(on),
                                   .version = IUI_RENDERER_EXT_VERSION,
                                   .caps = IUI_RENDERER_CAP_VECTOR_TEXT};
    void *buffer = malloc(iui_min_memory_size());
    ASSERT_NOT_NULL(buffer);
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->vector = &vector;

    float raster = mock_text_width("Hello", NULL);
    float builtin = iui_text_width_vec("Hello", 16.f);
    ASSERT_TRUE(fabsf(raster - builtin) > 0.01f);
    ASSERT_NEAR(iui_get_text_width(ctx, "Hello"), raster, 0.001f);

    ASSERT_TRUE(iui_set_renderer_ext(ctx, &on));
    ASSERT_NEAR(iui_get_text_width(ctx, "Hello"), builtin, 0.001f);
    /* setting it again changes nothing */
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &on));
    ASSERT_NEAR(iui_get_text_width(ctx, "Hello"), builtin, 0.001f);

    g_draw_text_calls = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_begin_window(ctx, "Text", 0, 0, 200, 100, IUI_WINDOW_PINNED)) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
    ASSERT_EQ(g_draw_text_calls, 0);

    ASSERT_TRUE(iui_set_renderer_ext(ctx, NULL));
    ASSERT_NEAR(iui_get_text_width(ctx, "Hello"), raster, 0.001f);
    iui_begin_frame(ctx, 1.f / 60.f);
    if (iui_begin_window(ctx, "Text", 0, 0, 200, 100, IUI_WINDOW_PINNED)) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
    ASSERT_TRUE(g_draw_text_calls > 0);

    /* No vector font configured: the bit has nothing to select */
    ctx->vector = NULL;
    ASSERT_TRUE(iui_set_renderer_ext(ctx, &on));
    ASSERT_NEAR(iui_get_text_width(ctx, "Hello"), raster, 0.001f);
    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_LIST)
static int text_draws, vector_strokes;

static void count_draw_text(float x,
                            float y,
                            const char *text,
                            uint32_t color,
                            void *user)
{
    (void) x, (void) y, (void) text, (void) color, (void) user;
    text_draws++;
}

static void count_stroke(float width, uint32_t color, void *user)
{
    (void) width, (void) color, (void) user;
    vector_strokes++;
}

/* Every renderer combination: the result code, and for an accepted one a frame
 * of text and a radio list row that draws without the optional primitives
 */
static void test_renderer_combinations(void)
{
    TEST(renderer_combinations);
    static const iui_vector_t vector = {.path_move = vec_nop_move,
                                        .path_line = vec_nop_move,
                                        .path_curve = vec_nop_curve,
                                        .path_stroke = count_stroke};
    static const iui_vector_t partial = {.path_move = vec_nop_move,
                                         .path_line = vec_nop_move,
                                         .path_curve = vec_nop_curve};
    const iui_renderer_t box_clip = {.draw_box = mock_draw_box,
                                     .set_clip_rect = mock_set_clip};
    iui_renderer_t full = box_clip, only_draw = box_clip, only_width = box_clip;
    full.draw_text = only_draw.draw_text = count_draw_text;
    full.text_width = only_width.text_width = mock_text_width;

    struct {
        const char *name;
        iui_renderer_t renderer;
        const iui_vector_t *vector;
        iui_init_result_t expect;
        bool raster_text; /* accepted: the raster pair draws the text */
    } cases[] = {
        {"box, clip, text pair", full, NULL, IUI_INIT_OK, true},
        {"box, clip, vector", box_clip, &vector, IUI_INIT_OK, false},
        {"text pair and vector", full, &vector, IUI_INIT_OK, true},
        {"box, clip only", box_clip, NULL, IUI_INIT_ERR_RENDERER, false},
        {"draw_text alone", only_draw, NULL, IUI_INIT_ERR_RENDERER, false},
        {"text pair, partial vector", full, &partial, IUI_INIT_ERR_RENDERER,
         false},
        {"half pair, vector", only_width, &vector, IUI_INIT_OK, false},
    };

    void *buffer = malloc(iui_min_memory_size());
    ASSERT_NOT_NULL(buffer);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        iui_config_t config = {
            .buffer = buffer,
            .buffer_size = iui_min_memory_size(),
            .font_height = 16.f,
            .renderer = cases[i].renderer,
            .vector = cases[i].vector,
        };
        memset(buffer, 0xA5, iui_min_memory_size());
        iui_context *ctx = iui_init(&config);
        ASSERT_EQ(iui_init_result(), cases[i].expect);
        ASSERT_TRUE((ctx != NULL) == (cases[i].expect == IUI_INIT_OK));
        if (!ctx) {
            /* A refusal leaves the buffer untouched */
            for (size_t b = 0; b < iui_min_memory_size(); b++)
                ASSERT_EQ(((unsigned char *) buffer)[b], 0xA5);
            continue;
        }
        /* A frame with text and a list row runs to its end */
        int radio = 0;
        iui_list_item_options item = {.headline = "Row",
                                      .leading_type = IUI_LIST_LEADING_RADIO,
                                      .radio_value = &radio,
                                      .radio_option = 1};
        text_draws = vector_strokes = 0;
        iui_begin_frame(ctx, 1.f / 60.f);
        ASSERT_TRUE(iui_begin_window(ctx, "Test", 0, 0, 200, 200, 0));
        iui_text(ctx, IUI_ALIGN_LEFT, "Hello");
        iui_list_item(ctx, &item);
        iui_end_window(ctx);
        iui_end_frame(ctx);
        ASSERT_EQ(iui_get_status(ctx), IUI_OK);
        /* The text went through the backend the contract names, not both */
        ASSERT_TRUE(cases[i].raster_text ? (text_draws > 0 && !vector_strokes)
                                         : (vector_strokes > 0 && !text_draws));
    }

    free(buffer);
    PASS();
}
#endif

/* Test Suite Runner */

void run_init_tests(void)
{
    SECTION_BEGIN("Initialization & Definition");
    test_init_null_buffer();
    test_init_zero_font_height();
    test_init_negative_font_height();
    test_init_missing_draw_box();
    test_init_missing_set_clip();
    test_def_is_valid();
    test_min_memory_size();
    test_renderer_ext_layout();
    test_renderer_ext_contract();
    test_renderer_ext_vector_text();
#if defined(CONFIG_MODULE_LIST)
    test_renderer_combinations();
#endif
    SECTION_END();
}

void run_bounds_tests(void)
{
    SECTION_BEGIN("Bounds & Limit Enforcement");
    test_id_stack_underflow();
    test_window_limit();
    test_box_children_limit();
    SECTION_END();
}

void run_string_tests(void)
{
    SECTION_BEGIN("String Buffer Safety");
    test_text_format_overflow();
#if defined(CONFIG_MODULE_BASIC)
    test_slider_format_overflow();
#endif
    test_text_width_vec_edge_cases();
    SECTION_END();
}
