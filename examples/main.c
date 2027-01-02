/*
 * examples/main.c - libiui example application: port, input and frame loop
 *
 * Everything that is not a demo lives here and in panel.c. The demos are
 * discovered through the registry (registry.c, demo-list.def).
 */

#define _POSIX_C_SOURCE 200809L

#include "demo.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

/* Main loop state. emscripten_set_main_loop_arg() passes all state through a
 * void pointer, so it is collected in one struct.
 */
typedef struct {
    iui_port_ctx *port;
    iui_context *ui;
    void *iui_buffer;
    int window_w, window_h;
    bool dark;

    /* FPS tracking */
    float fps_display;
    float fps_accumulator;
    int fps_frame_count;

    bool running; /* cleared to leave the native loop */
} app_t;

/* Release the demos, the UI buffer and the port, once */
static void app_shutdown(app_t *app)
{
    demos_shutdown();
    free(app->iui_buffer);
    app->iui_buffer = NULL;
    g_iui_port.shutdown(app->port);
    app->port = NULL;
    app->ui = NULL;
}

/* Frame callback. Called from the native loop or emscripten_set_main_loop_arg
 */
static void app_frame(void *arg)
{
    app_t *app = (app_t *) arg;
    iui_port_ctx *port = app->port;
    iui_context *ui = app->ui;

    /* Poll events - for Emscripten this always returns true */
    if (!g_iui_port.poll_events(port)) {
        app->running = false;
#ifdef __EMSCRIPTEN__
        /* emscripten_set_main_loop_arg() with simulate_infinite_loop never
         * returns to main(), so the browser loop releases everything itself
         */
        emscripten_cancel_main_loop();
        app_shutdown(app);
#endif
        return;
    }

    iui_port_input input;
    g_iui_port.get_input(port, &input);
    iui_port_apply_input(ui, &input);

    float delta_time = g_iui_port.get_delta_time(port);

    app->fps_accumulator += delta_time;
    app->fps_frame_count++;
    if (app->fps_accumulator >= 1.f) {
        app->fps_display = (float) app->fps_frame_count / app->fps_accumulator;
        app->fps_accumulator = 0.f;
        app->fps_frame_count = 0;
    }

    demos_update(delta_time);

    g_iui_port.get_window_size(port, &app->window_w, &app->window_h);

    g_iui_port.begin_frame(port);
    iui_begin_frame(ui, delta_time);

    demo_env_t env = {.ui = ui, .port = port, .dt = delta_time};
    panel_draw(&env, &app->dark, app->fps_display);
    env.dark = app->dark; /* the panel may have switched the theme */
    demos_draw(&env);
    overlay_draw(ui, app->window_w, app->window_h);

    iui_end_frame(ui);
    g_iui_port.end_frame(port);
}

int main(int argc, char *argv[])
{
    (void) argc;
    (void) argv;

    static app_t app = {0};

    /* What the example allocates comes before the port opens, so that the
     * port's framebuffer is the last block of the heap: a browser that changes
     * its pixel ratio then frees it and allocates the new one in its place
     * (ports/wasm.c). Every demo window starts hidden; the control panel turns
     * them on.
     */
    demos_init(false);

    app.iui_buffer = malloc(iui_min_memory_size());
    if (!app.iui_buffer) {
        fprintf(stderr, "Failed to allocate UI buffer\n");
        demos_shutdown();
        return 1;
    }

    app.port = g_iui_port.init(800, 600, "libiui Example (Port)");
    if (!app.port) {
        fprintf(stderr, "Failed to initialize port\n");
        free(app.iui_buffer);
        demos_shutdown();
        return 1;
    }

    g_iui_port.configure(app.port);

    iui_config_t config = {
        .buffer = app.iui_buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 21.f,
        .renderer = g_iui_port.get_renderer_callbacks(app.port),
        .vector = g_iui_port.get_vector_callbacks(app.port),
    };

    app.ui = iui_init(&config);
    if (!app.ui) {
        fprintf(stderr, "Failed to initialize libiui\n");
        free(app.iui_buffer);
        g_iui_port.shutdown(app.port);
        demos_shutdown();
        return 1;
    }

    g_iui_port.get_window_size(app.port, &app.window_w, &app.window_h);

    app.dark = true;
    iui_set_theme(app.ui, iui_theme_dark());
    app.running = true;

#ifdef __EMSCRIPTEN__
    /* 0 = use requestAnimationFrame; 1 = simulate an infinite loop (ASYNCIFY)
     */
    emscripten_set_main_loop_arg(app_frame, &app, 0, 1);
#else
    while (app.running)
        app_frame(&app);

    app_shutdown(&app);
#endif

    return 0;
}
