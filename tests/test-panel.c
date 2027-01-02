/*
 * Control panel layout without the overlay module
 *
 * examples/panel.c is compiled a second time here with CONFIG_MODULE_OVERLAY
 * off and its two entry points renamed, so the configuration without the menu
 * bar and the dialog, search and fullscreen actions is laid out by the same
 * build that runs the demos. The include takes panel.c whole: a non-static
 * symbol added there needs a rename below.
 */

#include "common.h"

/* demo.h has an include guard and iui_config.h has none: include the header
 * first, so that panel.c does not define the macro again
 */
#include "../examples/demo.h"

#undef CONFIG_MODULE_OVERLAY
float panel_plain_height(void);
void panel_plain_draw(const demo_env_t *env, bool *dark, float fps);
#define demo_panel_height panel_plain_height
#define panel_draw panel_plain_draw
#include "../examples/panel.c"
#undef demo_panel_height
#undef panel_draw

#define PANEL_WINDOW_Y 30.f /* the y panel_draw() opens its window at */

#ifdef CONFIG_MODULE_PICKER
#define PANEL_LAST_ACTION "Time Picker"
#else
#define PANEL_LAST_ACTION "Snackbar"
#endif

typedef struct {
    float height; /* window height asked for */
    float title_y, fps_y, last_action_y;
    bool ok;
} panel_frame_t;

static float logged_y(const char *text)
{
    const test_text_entry *t = test_find_logged_text(text);
    return t ? t->y : 0.f;
}

/* Draw one frame of a panel and read where it put its text */
static panel_frame_t draw_panel(float (*height)(void),
                                void (*draw)(const demo_env_t *, bool *, float),
                                const char *last_action)
{
    panel_frame_t f = {0};
    iui_config_t cfg = {.font_height = 21.f,
                        .renderer = {.draw_box = test_log_draw_box,
                                     .draw_text = test_log_draw_text,
                                     .set_clip_rect = mock_set_clip,
                                     .text_width = mock_text_width}};
    void *buffer = malloc(iui_min_memory_size());
    cfg.buffer = buffer;
    cfg.buffer_size = iui_min_memory_size();
    iui_context *ui = buffer ? iui_init(&cfg) : NULL;
    if (!ui) {
        free(buffer);
        return f;
    }

    bool dark = false;
    g_text_log_count = 0;
    iui_begin_frame(ui, 1.f / 60.f);
    demo_env_t env = {.ui = ui};
    draw(&env, &dark, 60.f);
    iui_end_frame(ui);
    f.ok = test_frame_status_ok(ui, "control panel");
    f.height = height();
    f.title_y = logged_y("libIUI Demo");
    f.fps_y = logged_y("FPS: 60.0");
    f.last_action_y = logged_y(last_action);
    free(buffer);
    return f;
}

/* Without the overlay module the panel draws no menu bar row, so it must not
 * ask for one: the window ends about as far below the FPS line as it does with
 * the module, and the last action button is above the FPS line.
 */
static void panel_no_overlay_layout(void)
{
    TEST(panel_no_overlay_layout);

    panel_frame_t on =
        draw_panel(demo_panel_height, panel_draw, PANEL_LAST_ACTION);
    panel_frame_t off =
        draw_panel(panel_plain_height, panel_plain_draw, PANEL_LAST_ACTION);
    ASSERT_TRUE(on.ok && off.ok);
    ASSERT_TRUE(on.title_y > 0.f && on.title_y == off.title_y);
    ASSERT_TRUE(off.last_action_y > 0.f && off.fps_y > off.last_action_y);

    /* fps_y is a screen coordinate and the window starts at PANEL_WINDOW_Y */
    float slack_on = PANEL_WINDOW_Y + on.height - on.fps_y;
    float slack_off = PANEL_WINDOW_Y + off.height - off.fps_y;

    /* The window ends under the FPS line by its padding and a little more; a
     * whole row more would mean the height still counts the menu bar. The bound
     * is absolute, so it holds in a build where both panels are one.
     */
    ASSERT_TRUE(slack_on >= PANEL_PADDING && slack_on < 2 * PANEL_ROW_HEIGHT);
    ASSERT_TRUE(slack_off >= PANEL_PADDING && slack_off < 2 * PANEL_ROW_HEIGHT);
    PASS();
}

void run_panel_tests(void)
{
    printf("\n--- Control Panel Tests ---\n");
    panel_no_overlay_layout();
}
