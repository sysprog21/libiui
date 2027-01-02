/*
 * Example Application Smoke Tests
 *
 * Runs every registered demo, and the template demo, for a few frames on the
 * headless port and checks that each one draws something.
 */

#include "common.h"

#include "../examples/demo.h"
#include "../ports/headless.h"

extern const demo_t demo_template;

#define SMOKE_FRAMES 3

static void run_demo(const demo_t *demo)
{
    TEST(example_demo_smoke);

    iui_port_ctx *port = g_iui_port.init(800, 600, "example smoke");
    ASSERT_NOT_NULL(port);
    g_iui_port.configure(port);
    void *buffer = malloc(iui_min_memory_size());
    ASSERT_NOT_NULL(buffer);
    iui_context *ui = iui_init(&(iui_config_t) {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 21.f,
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .vector = g_iui_port.get_vector_callbacks(port),
    });
    if (!ui) {
        free(buffer);
        g_iui_port.shutdown(port);
        FAIL("iui_init failed");
        return;
    }

    if (demo->init)
        demo->init();

    iui_headless_reset_stats(port);
    const float dt = 1.f / 60.f;
    bool misuse = false;
    for (int i = 0; i < SMOKE_FRAMES; i++) {
        demo_env_t env = {.ui = ui, .port = port, .dt = dt, .dark = false};
        g_iui_port.begin_frame(port);
        iui_begin_frame(ui, dt);
        if (demo->update)
            demo->update(dt);
        demo->draw(&env);
        iui_end_frame(ui);
        if (!test_frame_status_ok(ui, demo->id))
            misuse = true;
        g_iui_port.end_frame(port);
    }

    iui_headless_stats_t stats;
    iui_headless_get_stats(port, &stats);
    bool drew = stats.total_pixels_drawn > 0;

    free(buffer);
    g_iui_port.shutdown(port);

    if (misuse)
        return;
    if (!drew) {
        printf("  [FAIL] demo '%s' drew no pixels\n", demo->id);
        g_tests_failed++;
        return;
    }
    PASS();
}

void run_example_tests(void)
{
    printf("\n--- Example Demo Smoke Tests ---\n");
    for (size_t i = 0; i < demo_count(); i++)
        run_demo(demo_at(i));
    run_demo(&demo_template);
}
