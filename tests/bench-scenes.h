/*
 * Benchmark Scenes
 *
 * Deterministic UI workloads shared by bench-render (simulated backend) and
 * bench-raster (software rasterizer), so both measure identical frames. Every
 * scene is a pure function of the frame index: no input, no clock, no
 * randomness. Text is followed by iui_newline(), since iui_text() does not move
 * the layout on. iui_text() also takes a printf format, so a string with a '%'
 * in it goes through "%s".
 */

#ifndef BENCH_SCENES_H
#define BENCH_SCENES_H

#include <stdbool.h>
#include <stddef.h>

#include <iui_config.h>
#include "iui.h"

/* The scenes draw with widgets of four modules. Where one is not built the
 * scenes are not either, and no test or benchmark that runs them exists.
 */
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) && \
    defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_SELECTION)
#define BENCH_SCENES_AVAILABLE 1
#endif

/* 480x800 mobile form factor */
#define BENCH_SCREEN_W 480
#define BENCH_SCREEN_H 800

/* How much of the "live" scene changes from one frame to the next */
typedef enum {
    BENCH_LIVE_IDLE,   /* nothing changes */
    BENCH_LIVE_ONE,    /* one progress bar changes */
    BENCH_LIVE_SUBSET, /* two progress bars and one slider change */
    BENCH_LIVE_FULL,   /* every progress bar, slider and switch changes */
} bench_live_mode_t;

/* Build one frame (begin_frame .. end_frame) of a scene. @frame counts from 0
 * in a fresh context.
 */
typedef void (*bench_scene_fn)(iui_context *ctx, unsigned frame);

typedef struct {
    const char *name;  /* short identifier, as --scene takes it */
    const char *title; /* one-line description for table headers */
    bench_scene_fn fn;
    bool needs_vector; /* needs draw_line/circle/arc in the renderer */
    unsigned windows;  /* distinct windows the scene opens over its frames */
} bench_scene_t;

/* Format the labels that stay the same between frames. Call once at startup. */
void bench_scenes_init(void);

size_t bench_scene_count(void);
const bench_scene_t *bench_scene_at(size_t index);

/* Untimed preflight, run by every benchmark before it measures: a self-test
 * that the checks below do fail, then each scene on a private context. A scene
 * passes when no frame reports an error (a full window table included) and the
 * peak number of windows in use is its windows field. Prints scene, frame and
 * detail for each failure and returns false if any scene failed.
 */
bool bench_scenes_check(void);

/* The same check for one scene that is not in the table (on a fresh context) */
bool bench_scene_preflight(const bench_scene_t *sc);

/* NULL when no scene has that name */
const bench_scene_t *bench_scene_find(const char *name);

/* Select what changes in the "live" scene. The default is BENCH_LIVE_SUBSET. */
void bench_live_set_mode(bench_live_mode_t mode);

#endif /* BENCH_SCENES_H */
