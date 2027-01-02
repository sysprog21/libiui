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

/* Each family runs for a few frames in a window of its own; none may misuse
 * the API (nesting, pairing, sizes) or fill a table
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

void run_api_example_tests(void)
{
    SECTION_BEGIN("API Examples");
    test_api_examples_run();
    test_api_examples_standalone();
    SECTION_END();
}
