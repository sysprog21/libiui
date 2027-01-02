/*
 * API example tests
 *
 * The blocks in tests/api-examples/ are the examples that
 * scripts/gen-api-map.py copies into docs/api-map.md and docs/embedding.md.
 * They are compiled here and run in live frames, so a documented call that no
 * longer builds or that breaks the call order fails the suite.
 */

#include "common.h"

/* Keep this order: the examples use the host callbacks defined first */
/* clang-format off */
#include "api-examples/host.inc"
#include "api-examples/frame.inc"
#include "api-examples/context.inc"
#include "api-examples/layout.inc"
#include "api-examples/widgets.inc"
#include "api-examples/overlays.inc"
#include "api-examples/embedding.inc"
#include "api-examples/customization.inc"
/* clang-format on */

typedef struct {
    const char *name;
    void (*run)(iui_context *ctx);
} api_example;

static const api_example api_examples[] = {
    {"context", api_example_context},
    {"layout", api_example_layout},
    {"widgets", api_example_widgets},
    {"overlays", api_example_overlays},
};

/* Each family runs for a few frames in a window of its own; none may misuse the
 * API (nesting, pairing, sizes) or fill a table
 */
static void test_api_examples_run(void)
{
    for (size_t i = 0; i < sizeof(api_examples) / sizeof(api_examples[0]);
         i++) {
        TEST(api_examples_run);
        void *buffer = malloc(iui_min_memory_size());
        ASSERT_NOT_NULL(buffer);
        iui_context *ctx = create_test_context(buffer, true);
        if (!ctx) {
            free(buffer);
            FAIL("create_test_context returned NULL");
            return;
        }
        bool frames_ok = true;
        for (int frame = 0; frame < 3; frame++) {
            iui_begin_frame(ctx, 1.f / 60.f);
            if (iui_begin_window(ctx, api_examples[i].name, 0, 0, 320, 480,
                                 IUI_WINDOW_PINNED)) {
                api_examples[i].run(ctx);
                iui_end_window(ctx);
            }
            iui_end_frame(ctx);
            frames_ok &= test_frame_status_ok(ctx, api_examples[i].name);
        }
        free(buffer);
        if (!frames_ok)
            return;
        PASS();
    }
}

/* The frame skeleton and the lifecycle examples build their own context */
static void test_api_examples_standalone(void)
{
    TEST(api_examples_standalone);
    ASSERT_TRUE(api_example_frame());
    ASSERT_TRUE(api_example_lifecycle());
    ASSERT_TRUE(api_example_embedding());
    PASS();
}

/* The theme recipe installs its theme (and, with the accessibility feature,
 * passes the contrast check), and the widgets then draw with its roles
 */
static void test_recipe_theme(void)
{
    TEST(recipe_theme);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ASSERT_EQ(recipe_theme(ctx), 0);
    ASSERT_EQ(iui_get_theme(ctx)->primary, 0xff7fd6a2u);
    ASSERT_TRUE(iui_get_theme(ctx)->surface == iui_theme_dark()->surface);

#if defined(CONFIG_MODULE_BASIC)
    ctx->renderer.draw_box = test_log_draw_box;
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 320, 200, IUI_WINDOW_PINNED);
    iui_button(
        ctx, &(iui_button_options) {.label = "Go", .style = IUI_BUTTON_FILLED});
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(test_last_box_of(0xff7fd6a2u).width > 0.f);
#endif
    free(buffer);
    PASS();
}

/* A role's text is drawn at the role's size and moves the layout by 1.2 times
 * it; the base font height of the config scales the row height
 */
static void test_recipe_type_and_size(void)
{
    TEST(recipe_type_and_size);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 320, 400, IUI_WINDOW_PINNED);
    float y0 = iui_get_layout_rect(ctx).y;
    recipe_type(ctx);
    float y1 = iui_get_layout_rect(ctx).y;
    iui_end_window(ctx);
    iui_end_frame(ctx);
    ASSERT_TRUE(iui_get_status(ctx) == IUI_OK);
#ifdef CONFIG_FEATURE_TYPOGRAPHY
    /* 24 + 14 + 11 px, each moving the layout by 1.2 times its size */
    ASSERT_NEAR(y1 - y0, 1.2f * (24.f + 14.f + 11.f), 0.01f);
#else
    (void) y0, (void) y1;
#endif
    free(buffer);

    float advance[2];
    float heights[2] = {14.f, 22.f};
    for (int i = 0; i < 2; i++) {
        void *storage = malloc(iui_min_memory_size());
        iui_context *c = recipe_config(storage, heights[i]);
        ASSERT_NOT_NULL(c);
        iui_begin_frame(c, 1.f / 60.f);
        iui_begin_window(c, "W", 0, 0, 320, 200, IUI_WINDOW_PINNED);
        float before = iui_get_layout_rect(c).y;
        iui_text(c, IUI_ALIGN_LEFT, "Row");
        iui_newline(c);
        advance[i] = iui_get_layout_rect(c).y - before;
        iui_end_window(c);
        iui_end_frame(c);
        free(storage);
    }
    ASSERT_TRUE(advance[1] > advance[0]);
    PASS();
}

#if defined(CONFIG_MODULE_BASIC)
/* A restyled instance draws its own colors and the next one is unchanged */
static void test_recipe_restyle(void)
{
    TEST(recipe_restyle);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ctx->renderer.draw_box = test_log_draw_box;
    float first = 30.f, second = 30.f;
    g_box_log_count = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 320, 300, IUI_WINDOW_PINNED);
    recipe_restyle(ctx, &first, &second);
    iui_end_window(ctx);
    iui_end_frame(ctx);

    /* the override is drawn */
    iui_rect_t track = test_last_box_of(0xffd9822bu);
    ASSERT_TRUE(track.width > 0.f);
    float second_y = -1.f;
    for (int i = 0; i < g_box_log_count; i++)
        if (g_box_log[i].color == iui_get_theme(ctx)->primary &&
            g_box_log[i].rect.y > track.y &&
            g_box_log[i].rect.height == track.height)
            second_y = g_box_log[i].rect.y;
    /* the later slider keeps the theme color */
    ASSERT_TRUE(second_y > track.y);
    free(buffer);
    PASS();
}
#endif

/* The style recipe changes its own context: the headline and the layout below
 * it follow the dense scale, and a second context keeps the defaults
 */
static void test_recipe_style(void)
{
    TEST(recipe_style);
    void *buffer = malloc(iui_min_memory_size());
    void *other_buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    iui_context *other = create_test_context(other_buffer, false);
    ASSERT_TRUE(ctx && other);
    ASSERT_TRUE(recipe_style(ctx));

    float advance[2];
    iui_context *pair[2] = {ctx, other};
    for (int i = 0; i < 2; i++) {
        iui_begin_frame(pair[i], 1.f / 60.f);
        iui_begin_window(pair[i], "W", 0, 0, 320, 400, IUI_WINDOW_PINNED);
        float y0 = iui_get_layout_rect(pair[i]).y;
        iui_text_styled(pair[i], IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT, "Hi");
        advance[i] = iui_get_layout_rect(pair[i]).y - y0;
        iui_end_window(pair[i]);
        iui_end_frame(pair[i]);
    }
#ifdef CONFIG_FEATURE_TYPOGRAPHY
    ASSERT_NEAR(advance[0], 1.2f * 20.f, 0.01f);
    ASSERT_NEAR(advance[1], 1.2f * 24.f, 0.01f);
#else
    (void) advance;
#endif
    ASSERT_NEAR(ctx->spacing.md, 8.f, 0.f);
    ASSERT_NEAR(other->spacing.md, 16.f, 0.f);
    free(buffer), free(other_buffer);
    PASS();
}

void run_api_example_tests(void)
{
    SECTION_BEGIN("API Examples");
    test_api_examples_run();
    test_api_examples_standalone();
    test_recipe_theme();
    test_recipe_type_and_size();
#if defined(CONFIG_MODULE_BASIC)
    test_recipe_restyle();
#endif
    test_recipe_style();
    SECTION_END();
}
