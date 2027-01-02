/*
 * Replay Harness
 *
 * Runs a scripted input stream through a port's real event path, renders a
 * fixed scene with a fixed time step, and records what each frame drew (RGBA
 * bytes) and what each widget reported (action log). Two runs of the same
 * script on ports that share the rasterizer must record the same bytes and the
 * same log; scripts/check-parity.py compares them.
 *
 * The script format is in docs/replay.md.
 */

#ifndef TEST_REPLAY_H
#define TEST_REPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Before iui.h, so the capacities match the library (see IUI_CONFIG_SIGNATURE)
 */
#include <iui_config.h>

#include "../ports/port.h"
#include "iui.h"

/* The scene draws widgets of four modules: the same set as REPLAY_NEEDS in
 * mk/modules.mk, which leaves the replay tests out of a build without one
 */
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) && \
    defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_LIST)
#define REPLAY_SCENE_AVAILABLE 1
#endif

/* The scene is drawn in a window of this size, in logical pixels */
#define REPLAY_WIDTH 320
#define REPLAY_HEIGHT 360

/* iui_config_t.font_height of the scene, for every port */
#define REPLAY_FONT_HEIGHT 18

/* The most bytes of a log line, its terminator included */
#define REPLAY_LOG_MAX 512

/* Frame time of a step without a duration, in milliseconds */
#define REPLAY_DEFAULT_STEP_MS 16u

typedef enum {
    REPLAY_MOVE,
    REPLAY_PRESS,
    REPLAY_RELEASE,
    REPLAY_KEY,
    REPLAY_CHAR,
    REPLAY_TEXT,
    REPLAY_WHEEL,
    REPLAY_STEP,
    REPLAY_MOVE_TO, /* a move to a named widget of the scene */
} replay_event_type;

/* The widgets of the scene a script can name in a move (`move @save`) */
typedef enum {
    REPLAY_TARGET_SAVE,
    REPLAY_TARGET_OPEN,
    REPLAY_TARGET_AGREE,
    REPLAY_TARGET_WIFI,
    REPLAY_TARGET_SLIDER,
    REPLAY_TARGET_FIELD,
    REPLAY_TARGET_LIST,
    REPLAY_TARGET_MODAL,
    REPLAY_TARGET_NO,
    REPLAY_TARGET_YES,
    REPLAY_TARGET_COUNT,
} replay_target;

typedef struct {
    replay_event_type type;
    unsigned line; /* source line, for messages */
    float x, y; /* MOVE: position; WHEEL: steps in x and y; MOVE_TO: offset */
    int target; /* MOVE_TO: a replay_target */
    uint8_t buttons;    /* PRESS, RELEASE: iui_mouse_button_t bits */
    int key;            /* KEY: iui_key_code_t */
    uint8_t modifiers;  /* KEY: iui_modifier_t bits */
    uint32_t codepoint; /* CHAR */
    unsigned step_ms;   /* STEP: frame time */
    char text[64];      /* TEXT: UTF-8 */
} replay_event;

typedef struct {
    replay_event *events;
    size_t count;
} replay_script;

/* Decode the UTF-8 sequence at @s into @cp.
 *
 * Returns its length, or 0 if it is not well-formed (overlong, surrogate, past
 * U+10FFFF or cut short).
 */
size_t replay_utf8_decode(const char *s, uint32_t *cp);

/* Encode @cp as UTF-8 into @out (4 bytes at most).
 *
 * Returns its length, or 0 if @cp is not a scalar value.
 */
size_t replay_utf8_encode(uint32_t cp, char *out);

/* Parse @text (script source). On a bad line, fills @err (when not NULL) with a
 * message naming it and returns false. Free with replay_script_free().
 */
bool replay_script_parse(const char *text,
                         replay_script *out,
                         char *err,
                         size_t err_size);
/* Read and parse the file at @path */
bool replay_script_load(const char *path,
                        replay_script *out,
                        char *err,
                        size_t err_size);
void replay_script_free(replay_script *script);

/* Write @script in the form of replay-wire.h to @out.
 *
 * Returns false if it cannot be written.
 */
bool replay_script_pack(const replay_script *script, FILE *out);

/* What a port has to provide to be replayed. The frame itself goes through
 * g_iui_port, so a port only says how an event enters it and how its finished
 * frame is read.
 */
typedef struct {
    const char *name;

    /* Open the port for the scene size.
     *
     * Returns NULL if it cannot be opened; @reason (static text) says why a
     * port is unavailable.
     */
    iui_port_ctx *(*open)(const char **reason);
    void (*close)(iui_port_ctx *port);

    /* Feed one event through the port's own event path. The frame time of a
     * STEP is not fed: the replay passes it to the library itself.
     *
     * Returns false if the port dropped the event (a full queue), which fails
     * the run.
     */
    bool (*send)(iui_port_ctx *port, const replay_event *ev);
    /* Hand what was sent to the port, before poll_events() */
    void (*deliver)(iui_port_ctx *port);

    /* Pixel (x, y) of the finished frame as 0xAARRGGBB: what the port rendered
     * before it presented.
     */
    uint32_t (*pixel)(iui_port_ctx *port, int x, int y);
} replay_adapter;

/* Recorded output of a run. @frames and @log are optional. */
typedef struct {
    FILE *frames; /* RGBA bytes of every frame, in order */
    FILE *log;    /* one action log line per frame */
    uint64_t pixel_digest;
    uint64_t log_digest;
    unsigned frame_count;
    bool unavailable;              /* the port could not be opened */
    char last_log[REPLAY_LOG_MAX]; /* the last log line */
} replay_result;

/* Run @script on @adapter.
 *
 * Returns false if the port could not be opened or a frame misused the API
 * (@reason then says which).
 */
bool replay_run(const replay_adapter *adapter,
                const replay_script *script,
                replay_result *res,
                const char **reason);

/* The scene's own state: the widget values and counters it keeps from one frame
 * to the next. A port that draws a frame in several passes, one band at a time,
 * saves it and the context before the first pass and puts both back before each
 * later one, so that every pass sees the frame's input once.
 */
void *replay_scene_state(size_t *size);

/* The scene and its action log. The scene calls replay_scene_frame() once per
 * frame (once per band, for a port that draws a frame in bands), between
 * iui_begin_frame() and iui_end_frame(). After the last call of a frame,
 * replay_scene_log() builds the log line of frame number @a frame in @a line,
 * with no printf and no floating-point arithmetic.
 */
void replay_scene_reset(void);
void replay_scene_frame(iui_context *ui);
void replay_scene_log(unsigned frame, char *line, size_t line_size);

/* The index of the target @name (`save`), or -1 */
int replay_scene_target(const char *name);

/* Turn a MOVE_TO into the MOVE to the top left corner of its target as the last
 * frame drew it, rounded to a whole pixel, plus the offset the event carries;
 * any other event is left alone.
 *
 * Returns false if the target was not drawn in the last frame, or no frame has
 * run yet.
 */
bool replay_scene_resolve(replay_event *ev);

/* Shift the scene's windows by (@dx, @dy) and push the widgets below `Open`
 * down a row when @dy is positive, for a test of the scripts; 0, 0 is the scene
 * as drawn
 */
void replay_scene_shift(float dx, float dy);

/* The headless port in ARGB8888 or RGB565 */
const replay_adapter *replay_adapter_headless(iui_pixel_format_t format);

/* The SDL2 port, in the replay client built with REPLAY_SDL2 */
const replay_adapter *replay_adapter_sdl2(void);

/* The WebAssembly port, in the replay client built with REPLAY_WASM (ARGB8888,
 * or RGB565 with REPLAY_WASM_RGB565 and IUI_PORT_SURFACE_FORMAT)
 */
const replay_adapter *replay_adapter_wasm(void);

#endif /* TEST_REPLAY_H */
