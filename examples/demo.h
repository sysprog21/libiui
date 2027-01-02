/*
 * examples/demo.h - contract between the example application and its demos
 *
 * A demo is one file in examples/ that exports one `const demo_t demo_<id>`.
 * examples/demo-list.def names every demo that can be shown; the registry, the
 * control panel and the per-frame dispatch are all generated from that list.
 * See docs/adding-a-demo.md.
 */

#pragma once

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <iui_config.h>
#include "../include/iui.h"
#include "../ports/port.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* What every demo receives for one frame */
typedef struct demo_env {
    iui_context *ui;
    iui_port_ctx *port;
    float dt;  /* seconds since the previous frame */
    bool dark; /* dark theme active */
} demo_env_t;

typedef struct demo {
    const char *id;    /* stable key: "clock", "nyancat", ... */
    const char *title; /* window title */
    const char *label; /* toggle label in the control panel; NULL = title */
    float width;       /* default window width */
    float height;      /* default window height; 0 = match the control panel */
    unsigned window_flags;               /* IUI_WINDOW_* flags */
    void (*init)(void);                  /* optional, once */
    void (*shutdown)(void);              /* optional, frees what init made */
    void (*update)(float dt);            /* optional, animation clock */
    void (*draw)(const demo_env_t *env); /* draws its window */
} demo_t;

/* Declare demo_<id> for every listed demo */
#define DEMO(id) extern const demo_t demo_##id;
#include "demo-list.def"
#undef DEMO

/* Registry (registry.c) */
size_t demo_count(void);
const demo_t *demo_at(size_t index);
bool *demo_shown(size_t index);         /* visibility flag of a demo */
void demo_show_only(size_t index);      /* hide every other demo */
void demos_init(bool shown);            /* run init(); set initial visibility */
void demos_shutdown(void);              /* run shutdown() of every demo */
void demos_update(float dt);            /* run update() of every demo */
void demos_draw(const demo_env_t *env); /* draw the shown demos */

/* Window helper: owns the shared position, title and size of a demo window */
bool demo_window_begin(const demo_env_t *env, const demo_t *demo);
void demo_window_end(const demo_env_t *env);

/* Control panel (panel.c) */
float demo_panel_height(void); /* default height of every demo window */
void panel_draw(const demo_env_t *env, bool *dark, float fps);

/* Overlays owned by the panel: menus, dialogs, pickers, snackbar (overlays.c)
 */
void overlay_open_menu(bool file, float x, float y);
void overlay_open_dialog(void);
void overlay_open_date_picker(void);
void overlay_open_time_picker(void);
void overlay_open_search(void);
void overlay_open_fullscreen(void);
void overlay_show_snackbar(void);
void overlay_draw(iui_context *ui, int win_w, int win_h);
