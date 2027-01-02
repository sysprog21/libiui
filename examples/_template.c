/*
 * examples/_template.c - minimal demo; copy it to start a new one
 *
 * This file is compiled by 'make check' and smoke-tested, but it is not listed
 * in demo-list.def, so it never shows up in the control panel. See
 * docs/adding-a-demo.md for the steps to register a copy.
 */

#include "demo.h"

/* demo.h declares registered demos only; a copy that is listed in demo-list.def
 * can drop this line.
 */
extern const demo_t demo_template;

/* Per-demo state is static in this file, never in a shared struct */
static int clicks;
static float elapsed;

static void template_update(float dt)
{
    elapsed += dt;
}

static void template_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;

    demo_window_begin(env, &demo_template);
    iui_text(ui, IUI_ALIGN_LEFT, "Template demo, %.1f s", elapsed);
    iui_newline(ui);
    if (iui_button(ui, &(iui_button_options) {.label = "Click me",
                                              .alignment = IUI_ALIGN_LEFT}))
        clicks++;
    iui_text(ui, IUI_ALIGN_LEFT, "Clicks: %d", clicks);
    demo_window_end(env);
}

const demo_t demo_template = {
    .id = "template",
    .title = "Template",
    .width = 320,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .update = template_update,
    .draw = template_draw,
};
