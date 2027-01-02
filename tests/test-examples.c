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

    if (demo->shutdown)
        demo->shutdown();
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

#define STRIDE_W 801
#define STRIDE_H 599
#define STRIDE_PAD 12 /* bytes at the end of each row of the strided port */
#define STRIDE_CANARY 0xA5u

/* Draw @a demo on two packed and on one padded framebuffer, frame by frame
 * from the same demo state, and require the pixels of the padded one to equal
 * those of the packed ones, with the padding of every row left alone. A demo
 * whose two packed renders differ (it reads the time of day, or draw changes
 * its animation) has no pixels to compare; the padding is still checked.
 */
static void run_demo_stride(const demo_t *demo)
{
    TEST(example_demo_stride);

    const size_t stride = (size_t) STRIDE_W * 4 + STRIDE_PAD;
    iui_port_ctx *port[3] = {
        iui_headless_init_stride(STRIDE_W, STRIDE_H, 0),
        iui_headless_init_stride(STRIDE_W, STRIDE_H, 0),
        iui_headless_init_stride(STRIDE_W, STRIDE_H, stride),
    };
    for (int i = 0; i < 3; i++)
        ASSERT_NOT_NULL(port[i]);
    uint8_t *raw =
        (uint8_t *) (uintptr_t) iui_headless_get_framebuffer(port[2]);
    memset(raw, STRIDE_CANARY, stride * STRIDE_H);

    void *buffer[3];
    iui_context *ui[3];
    bool ready = true;
    for (int i = 0; i < 3; i++) {
        g_iui_port.configure(port[i]);
        buffer[i] = malloc(iui_min_memory_size());
        ui[i] =
            buffer[i]
                ? iui_init(&(iui_config_t) {
                      .buffer = buffer[i],
                      .buffer_size = iui_min_memory_size(),
                      .font_height = 21.f,
                      .renderer = g_iui_port.get_renderer_callbacks(port[i]),
                      .vector = g_iui_port.get_vector_callbacks(port[i]),
                  })
                : NULL;
        ready = ready && ui[i];
    }

    if (ready) {
        const float dt = 1.f / 60.f;
        if (demo->init)
            demo->init();
        for (int f = 0; f < SMOKE_FRAMES; f++) {
            for (int i = 0; i < 3; i++) {
                g_iui_port.begin_frame(port[i]);
                iui_begin_frame(ui[i], dt);
            }
            if (demo->update)
                demo->update(dt);
            for (int i = 0; i < 3; i++) {
                demo_env_t env = {.ui = ui[i], .port = port[i], .dt = dt};
                demo->draw(&env);
                iui_end_frame(ui[i]);
                g_iui_port.end_frame(port[i]);
            }
        }
    }

    const uint8_t *ref =
        (const uint8_t *) (uintptr_t) iui_headless_get_framebuffer(port[0]);
    const uint8_t *twin =
        (const uint8_t *) (uintptr_t) iui_headless_get_framebuffer(port[1]);
    bool stable =
        ready && memcmp(ref, twin, (size_t) STRIDE_W * STRIDE_H * 4) == 0;
    size_t bad_rows = 0, bad_pad = 0;
    for (int y = 0; ready && y < STRIDE_H; y++) {
        const uint8_t *a = ref + (size_t) y * STRIDE_W * 4;
        const uint8_t *b = raw + (size_t) y * stride;
        if (stable && memcmp(a, b, (size_t) STRIDE_W * 4) != 0)
            bad_rows++;
        for (size_t i = (size_t) STRIDE_W * 4; i < stride; i++)
            if (b[i] != STRIDE_CANARY)
                bad_pad++;
    }
    if (ready && demo->shutdown)
        demo->shutdown();
    for (int i = 0; i < 3; i++) {
        free(buffer[i]);
        g_iui_port.shutdown(port[i]);
    }

    if (!ready || bad_rows || bad_pad) {
        printf(
            "  [FAIL] demo '%s': %zu rows differ, %zu padding bytes written\n",
            demo->id, bad_rows, bad_pad);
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
    for (size_t i = 0; i < demo_count(); i++)
        run_demo_stride(demo_at(i));
    run_demo_stride(&demo_template);
}
