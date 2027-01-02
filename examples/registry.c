/*
 * examples/registry.c - table of demos built from demo-list.def
 */

#include "demo.h"

#define DEMO(id) &demo_##id,
static const demo_t *const demos[] = {
#include "demo-list.def"
};
#undef DEMO

#define DEMO_COUNT (sizeof(demos) / sizeof(demos[0]))

static bool shown[DEMO_COUNT];

size_t demo_count(void)
{
    return DEMO_COUNT;
}

const demo_t *demo_at(size_t index)
{
    return index < DEMO_COUNT ? demos[index] : NULL;
}

bool *demo_shown(size_t index)
{
    return index < DEMO_COUNT ? &shown[index] : NULL;
}

void demo_show_only(size_t index)
{
    for (size_t i = 0; i < DEMO_COUNT; i++)
        shown[i] = (i == index);
}

void demos_init(bool visible)
{
    for (size_t i = 0; i < DEMO_COUNT; i++) {
        shown[i] = visible;
        if (demos[i]->init)
            demos[i]->init();
    }
}

void demos_shutdown(void)
{
    for (size_t i = 0; i < DEMO_COUNT; i++) {
        if (demos[i]->shutdown)
            demos[i]->shutdown();
    }
}

void demos_update(float dt)
{
    for (size_t i = 0; i < DEMO_COUNT; i++) {
        if (demos[i]->update)
            demos[i]->update(dt);
    }
}

void demos_draw(const demo_env_t *env)
{
    for (size_t i = 0; i < DEMO_COUNT; i++) {
        if (shown[i])
            demos[i]->draw(env);
    }
}

/* Every window opens at the same spot, 10dp right of the control panel
 * (x=30+340), top-aligned with it.
 */
#define DEMO_WIN_X 380
#define DEMO_WIN_Y 30

bool demo_window_begin(const demo_env_t *env, const demo_t *demo)
{
    float height = demo->height > 0.f ? demo->height : demo_panel_height();
    return iui_begin_window(env->ui, demo->title, DEMO_WIN_X, DEMO_WIN_Y,
                            demo->width, height, demo->window_flags);
}

void demo_window_end(const demo_env_t *env)
{
    iui_end_window(env->ui);
}
