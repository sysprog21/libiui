/*
 * Example Application Smoke Tests
 *
 * Runs every registered demo, and the template demo, for a few frames on the
 * headless port and checks that each one draws something.
 */

#include "common.h"

#include "../examples/components.h"
#include "../examples/demo.h"
#include "../ports/headless.h"

#ifdef CONFIG_DEMO_FONT_EDITOR
#include "../examples/font-editor.h"
#endif
#ifdef CONFIG_DEMO_FORTHSALON
#include "../examples/forthsalon.h"
#endif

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

/* Draw @a demo on two packed and on one padded framebuffer, frame by frame from
 * the same demo state, and require the pixels of the padded one to equal those
 * of the packed ones, with the padding of every row left alone. A demo whose
 * two packed renders differ (it reads the time of day, or draw changes its
 * animation) has no pixels to compare; the padding is still checked.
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

#define Q_W 400
#define Q_H 300

/* Limit on the largest per-channel difference between a demo rendered into an
 * RGB565 framebuffer and the same demo in ARGB32. A single write is off by at
 * most 4 (rounding to 5 bits) and every blend over an already rounded pixel
 * adds to that; the demos measured at most 9 at first, so this leaves a margin.
 * Scenes that stack many translucent layers have their own, looser limit in
 * test-blend.c. Dithering is out of scope.
 */
#define Q_LIMIT 12

/* Draw @a demo for a few frames into an ARGB32 and an RGB565 port (and an
 * ARGB32 twin, which tells a demo whose frames are not repeatable), and return
 * the largest per-channel difference of the two formats, or -1 when the scene
 * cannot be compared or the ports cannot be made.
 */
static int quality_measure(const demo_t *demo)
{
    iui_port_ctx *port[3] = {
        iui_headless_init_format(Q_W, Q_H, 0, IUI_PIXEL_ARGB8888),
        iui_headless_init_format(Q_W, Q_H, 0, IUI_PIXEL_ARGB8888),
        iui_headless_init_format(Q_W, Q_H, 0, IUI_PIXEL_RGB565),
    };
    void *buffer[3] = {NULL, NULL, NULL};
    iui_context *ui[3] = {NULL, NULL, NULL};
    bool ready = true;
    for (int i = 0; i < 3; i++) {
        ready = ready && port[i];
        if (!port[i])
            continue;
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

    int worst = -1;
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

        bool stable = true;
        int max_err = 0;
        for (int y = 0; y < Q_H; y++)
            for (int x = 0; x < Q_W; x++) {
                uint32_t a = iui_headless_get_pixel(port[0], x, y);
                uint32_t b = iui_headless_get_pixel(port[1], x, y);
                uint32_t c = iui_headless_get_pixel(port[2], x, y);
                stable = stable && a == b;
                for (int shift = 0; shift < 32; shift += 8) {
                    int err = abs((int) ((a >> shift) & 0xffu) -
                                  (int) ((c >> shift) & 0xffu));
                    if (shift == 24)
                        err =
                            0; /* RGB565 is opaque; the alpha is not compared */
                    if (err > max_err)
                        max_err = err;
                }
            }
        worst = stable ? max_err : -1;
    }
    if (ready && demo->shutdown)
        demo->shutdown();
    for (int i = 0; i < 3; i++) {
        free(buffer[i]);
        if (port[i])
            g_iui_port.shutdown(port[i]);
    }
    return ready ? worst : -2;
}

/* Every demo rendered in both formats stays within the limit. Demos whose
 * frames are not repeatable cannot be compared and are skipped.
 */
static void run_demo_quality(const demo_t *demo)
{
    TEST(example_demo_rgb565_quality);
    int worst = quality_measure(demo);
    int limit = Q_LIMIT;
    if (worst == -2) {
        FAIL("ports or contexts could not be made");
        return;
    }
    if (worst == -1) {
        /* Its two ARGB32 renders differ (it reads the clock): no pixels to
         * compare
         */
        printf("  [SKIP] demo '%s': frames are not repeatable\n", demo->id);
        PASS();
        return;
    }
    if (g_verbose)
        printf("    %-12s max error %d (limit %d)\n", demo->id, worst, limit);
    if (worst > limit) {
        printf("  [FAIL] demo '%s': RGB565 differs by %d, limit %d\n", demo->id,
               worst, limit);
        g_tests_failed++;
        return;
    }
    PASS();
}

/* One frame of the Extras tab of the components demo */
static void extras_frame(iui_context *ui)
{
    iui_begin_frame(ui, 1.f / 60.f);
    iui_begin_window(ui, "Extras", 10, 10, 420, 900, 0);
    components_tab_extras(ui, 800.f, 600.f);
    iui_end_window(ui);
    iui_end_frame(ui);
}

/* The Extras tab shows a carousel and a button that opens a side sheet, which
 * shows once it is opened.
 */
static void run_demo_sheets(void)
{
    TEST(example_demo_carousel_and_side_sheet);

    void *buffer = NULL;
    iui_config_t cfg = {.renderer = {.draw_box = test_log_draw_box,
                                     .draw_text = test_log_draw_text,
                                     .set_clip_rect = mock_set_clip,
                                     .text_width = mock_text_width}};
    iui_context *ui = test_make_ctx(&buffer, &cfg);
    ASSERT_NOT_NULL(ui);

    g_text_log_count = 0;
    extras_frame(ui);
    ASSERT_TRUE(test_frame_status_ok(ui, "extras tab"));
    ASSERT_NOT_NULL(test_find_logged_text("Photo 1"));
    ASSERT_NULL(test_find_logged_text("Side sheet")); /* closed */
    const test_text_entry *open = test_find_logged_text("Open side sheet");
    ASSERT_NOT_NULL(open);

    test_simulate_click(ui, open->x + 2.f, open->y + 2.f);
    for (int i = 0; i < 20; i++) {
        g_text_log_count = 0;
        extras_frame(ui);
    }
    ASSERT_TRUE(test_frame_status_ok(ui, "extras tab with the side sheet"));
    ASSERT_NOT_NULL(test_find_logged_text("Side sheet"));

    /* Close dismisses it: the demo's state is static, so leave it closed */
    const test_text_entry *close = test_find_logged_text("Close");
    ASSERT_NOT_NULL(close);
    test_simulate_click(ui, close->x + 2.f, close->y + 2.f);
    for (int i = 0; i < 60; i++) {
        g_text_log_count = 0;
        extras_frame(ui);
    }
    ASSERT_NULL(test_find_logged_text("Side sheet"));

    free(buffer);
    PASS();
}

#ifdef CONFIG_DEMO_VECTOR
static int g_vector_arcs, g_vector_backward_arcs;

static void count_arc(float cx,
                      float cy,
                      float radius,
                      float start_angle,
                      float end_angle,
                      float width,
                      uint32_t color,
                      void *user)
{
    (void) cx, (void) cy, (void) radius, (void) width, (void) color;
    (void) user;
    g_vector_arcs++;
    if (end_angle < start_angle)
        g_vector_backward_arcs++; /* the rasterizer wraps it past 0 */
}

/* Every arc of the vector demo sweeps forward, so none wraps into a ring */
static void run_vector_arcs(void)
{
    TEST(vector_demo_arcs_sweep_forward);

    void *buffer = NULL;
    iui_config_t cfg = {.renderer = {.draw_box = test_log_draw_box,
                                     .draw_text = test_log_draw_text,
                                     .draw_arc = count_arc,
                                     .set_clip_rect = mock_set_clip,
                                     .text_width = mock_text_width}};
    iui_context *ui = test_make_ctx(&buffer, &cfg);
    ASSERT_NOT_NULL(ui);

    g_vector_arcs = g_vector_backward_arcs = 0;
    demo_env_t env = {.ui = ui};
    for (int i = 0; i < 3; i++) {
        iui_begin_frame(ui, 1.f / 60.f);
        demo_vector.draw(&env);
        iui_end_frame(ui);
    }
    ASSERT_TRUE(g_vector_arcs > 0);
    ASSERT_EQ(g_vector_backward_arcs, 0);
    free(buffer);
    PASS();
}
#endif

#ifdef CONFIG_DEMO_CALCULATOR
/* One frame of the calculator, logging its text */
static void calc_frame(iui_context *ui)
{
    demo_env_t env = {.ui = ui};
    g_text_log_count = 0;
    iui_begin_frame(ui, 1.f / 60.f);
    demo_calculator.draw(&env);
    iui_end_frame(ui);
}

/* Click the button named @a label */
static void calc_press(iui_context *ui, const char *label)
{
    calc_frame(ui);
    const test_text_entry *e = test_find_logged_text(label);
    if (e)
        test_simulate_click(ui, e->x + 2.f, e->y + 2.f);
    calc_frame(ui);
}

/* The display is the text drawn right after the window title */
static const char *calc_display(iui_context *ui)
{
    calc_frame(ui);
    for (int i = 0; i + 1 < g_text_log_count; i++)
        if (!strcmp(g_text_log[i].text, demo_calculator.title))
            return g_text_log[i + 1].text;
    return "";
}

/* Keys are single characters; "n" is the +/- button, "C" clear all */
static const char *calc_keys(iui_context *ui, const char *keys)
{
    for (const char *k = keys; *k; k++) {
        char label[4] = {*k, 0, 0, 0};
        if (*k == 'n')
            strcpy(label, "+/-");
        else if (*k == 'C')
            strcpy(label, "AC");
        calc_press(ui, label);
    }
    return calc_display(ui);
}

/* A second operator completes the first operation, and +/- before the digits of
 * an operand gives that operand its sign
 */
static void run_calculator_keys(void)
{
    TEST(calculator_chains_operators_and_keeps_sign);

    void *buffer = NULL;
    iui_config_t cfg = {.renderer = {.draw_box = test_log_draw_box,
                                     .draw_text = test_log_draw_text,
                                     .set_clip_rect = mock_set_clip,
                                     .text_width = mock_text_width}};
    iui_context *ui = test_make_ctx(&buffer, &cfg);
    ASSERT_NOT_NULL(ui);
    demo_calculator.init();

    ASSERT_TRUE(!strcmp(calc_keys(ui, "2+3+"), "5"));
    ASSERT_TRUE(!strcmp(calc_keys(ui, "4="), "9"));
    ASSERT_TRUE(!strcmp(calc_keys(ui, "C"), "0"));
    ASSERT_TRUE(!strcmp(calc_keys(ui, "2+n3="), "-1")); /* 2 + (-3) */
    ASSERT_TRUE(!strcmp(calc_keys(ui, "C"), "0"));
    ASSERT_TRUE(!strcmp(calc_keys(ui, "2*3=+1="), "7")); /* 6 + 1 */
    ASSERT_TRUE(!strcmp(calc_keys(ui, "C"), "0"));
    ASSERT_TRUE(!strcmp(calc_keys(ui, "n5"), "-5"));
    ASSERT_TRUE(!strcmp(calc_keys(ui, "C"), "0"));
    ASSERT_TRUE(
        !strcmp(calc_keys(ui, "1/3*3="), "1")); /* no rounding between */
    free(buffer);
    PASS();
}
#endif

#ifdef CONFIG_DEMO_THEME
static void theme_frame(iui_context *ui)
{
    demo_env_t env = {.ui = ui};
    iui_begin_frame(ui, 1.f / 60.f);
    demo_theme.draw(&env);
    iui_end_frame(ui);
}

/* Dragging the corner of the color viewer narrower than its swatch grids stops
 * at the width they need, rather than opening no grid and drawing swatches
 * outside it
 */
static void run_theme_narrow(void)
{
    TEST(theme_demo_keeps_grid_width_when_resized);

    void *buffer = NULL;
    iui_config_t cfg = {.renderer = {.draw_box = test_log_draw_box,
                                     .draw_text = test_log_draw_text,
                                     .set_clip_rect = mock_set_clip,
                                     .text_width = mock_text_width}};
    iui_context *ui = test_make_ctx(&buffer, &cfg);
    ASSERT_NOT_NULL(ui);

    /* The demo window opens at (380, 30); its resize handle is the corner */
    const float right = 380.f + demo_theme.width;
    const float bottom = 30.f + demo_panel_height();
    theme_frame(ui);
    ASSERT_TRUE(test_frame_status_ok(ui, "theme demo"));
    test_mouse_pos(ui, right - 2.f, bottom - 2.f);
    test_mouse_buttons(ui, IUI_MOUSE_LEFT, 0);
    theme_frame(ui);
    test_mouse_pos(ui, 380.f + 80.f, bottom - 2.f);
    for (int i = 0; i < 3; i++) {
        theme_frame(ui);
        ASSERT_TRUE(test_frame_status_ok(ui, "theme demo, narrowed"));
    }
    test_mouse_buttons(ui, 0, IUI_MOUSE_LEFT);
    theme_frame(ui);
    ASSERT_TRUE(test_frame_status_ok(ui, "theme demo, released"));
    free(buffer);
    PASS();
}
#endif

#ifdef CONFIG_DEMO_FONT_EDITOR
/* A glyph with a descender sits inside the canvas: its top, ascent above the
 * baseline, and its bottom, descent below it, both fall within the canvas
 */
static void run_font_editor_origin(void)
{
    TEST(font_editor_canvas_holds_descender);

    static fe_state_t st;
    memset(&st, 0, sizeof(st));
    st.zoom = 4.f;
    st.canvas_rect = (iui_rect_t) {10.f, 20.f, 400.f, 200.f};
    fe_parse_glyph(&st.glyph, 'g');
    ASSERT_TRUE(st.glyph.ascent > 0 && st.glyph.descent > 0);

    float ox, oy;
    fe_canvas_origin(&st, &ox, &oy);
    float top = oy - (float) st.glyph.ascent * st.zoom;
    float bottom = oy + (float) st.glyph.descent * st.zoom;
    ASSERT_TRUE(top >= st.canvas_rect.y);
    ASSERT_TRUE(bottom <= st.canvas_rect.y + st.canvas_rect.height);
    PASS();
}
#endif

#ifdef CONFIG_DEMO_FORTHSALON
static fs_program_t g_fs_prog;

/* Programs whose control flow is left open, or whose token is cut short, are
 * refused rather than compiled into a loop or into different literals.
 */
static void run_forthsalon_compile(void)
{
    TEST(forthsalon_compile_rejects_open_and_overlong);

    static const char *const bad[] = {
        "0 if 1",                                    /* if never closed */
        "1 then",                                    /* then without if */
        ": a 1 ; : b 1 if ; 2",                      /* if open at ; */
        ": a 1",                                     /* definition open */
        ":",                                         /* no name */
        "1 if : a 1 ; then",                         /* definition in an if */
        "12345678901234567890123456789012345678901", /* one literal, too long */
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        if (fs_compile(&g_fs_prog, bad[i])) {
            printf("  [FAIL] forthsalon accepted '%s'\n", bad[i]);
            g_tests_failed++;
            return;
        }
    }

    static const char *const good[] = {
        "0 if 1 else 2 then", ": a 1 if 2 else 3 then ; a a",
        "1234567890123456789012345678901", /* 31 characters fit */
    };
    for (size_t i = 0; i < sizeof(good) / sizeof(good[0]); i++) {
        if (!fs_compile(&g_fs_prog, good[i])) {
            printf("  [FAIL] forthsalon refused '%s'\n", good[i]);
            g_tests_failed++;
            return;
        }
    }
    PASS();
}

/* The memory words take any finite index, however large, modulo the slots */
static void run_forthsalon_memory(void)
{
    TEST(forthsalon_memory_index_out_of_int_range);

    /* 1e10+3 is exact as a double, and 3 modulo 16; -1e10-3 is 13 */
    ASSERT_TRUE(fs_compile(
        &g_fs_prog, "10000000003 7 ! -10000000003 9 ! 3 @ 13 @ 1e300 @"));
    fs_vars_t vars = {0};
    double stack[FS_D_STACK_SIZE];
    int top = 0;
    fs_run(&g_fs_prog, &vars, stack, &top);
    ASSERT_EQ(top, 3);
    ASSERT_TRUE(stack[0] == 7.0);
    ASSERT_TRUE(stack[1] == 9.0);
    PASS();
}
#endif

void run_example_tests(void)
{
    printf("\n--- Example Demo Smoke Tests ---\n");
    for (size_t i = 0; i < demo_count(); i++)
        run_demo(demo_at(i));
    run_demo(&demo_template);
    for (size_t i = 0; i < demo_count(); i++)
        run_demo_stride(demo_at(i));
    run_demo_stride(&demo_template);
    for (size_t i = 0; i < demo_count(); i++)
        run_demo_quality(demo_at(i));
    run_demo_quality(&demo_template);
    run_demo_sheets();
#ifdef CONFIG_DEMO_VECTOR
    run_vector_arcs();
#endif
#ifdef CONFIG_DEMO_CALCULATOR
    run_calculator_keys();
#endif
#ifdef CONFIG_DEMO_THEME
    run_theme_narrow();
#endif
#ifdef CONFIG_DEMO_FONT_EDITOR
    run_font_editor_origin();
#endif
#ifdef CONFIG_DEMO_FORTHSALON
    run_forthsalon_compile();
    run_forthsalon_memory();
#endif
}
