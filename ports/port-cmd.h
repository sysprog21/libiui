/*
 * ports/port-cmd.h - Fixed-capacity command buffer for libiui
 *
 * A renderer that records the draw callbacks of one frame instead of drawing
 * them, and replays them later into any other renderer. Replaying the frame
 * draws exactly what calling that renderer directly would have drawn, so a port
 * can render a frame once and then draw it in parts (bands, tiles) or hand it
 * to another thread.
 *
 * The buffer is header-only and lives on the port side: the core sees a
 * recorder as an ordinary iui_renderer_t and iui_vector_t. All storage is
 * provided by the caller; nothing is allocated and nothing grows.
 *
 * Use:
 *
 *   static iui_cmd_t cmds[IUI_CMD_BUF_COMMANDS];
 *   static iui_cmd_clip_t clips[IUI_CMD_BUF_CLIPS];
 *   static char text[IUI_CMD_BUF_TEXT_BYTES];
 *   iui_cmdbuf_t buf;
 *   iui_cmdbuf_init(&buf, cmds, IUI_CMD_BUF_COMMANDS, clips,
 *                   IUI_CMD_BUF_CLIPS, text, IUI_CMD_BUF_TEXT_BYTES);
 *
 *   // once: the context draws into the recorder
 *   iui_cmdbuf_wrap(&buf, &real_renderer, real_vector);
 *   config.renderer = buf.renderer;
 *   config.vector = buf.vector_ops;   // NULL if real_vector is NULL
 *   ctx = iui_init(&config);
 *   iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
 *   iui_set_renderer_ext(ctx, &ext);  // capacity overflow -> iui_get_status()
 *
 *   // every frame
 *   iui_cmdbuf_reset(&buf);
 *   iui_begin_frame(ctx, dt);  ...  iui_end_frame(ctx);
 *   iui_cmdbuf_replay(&buf, &real_renderer, real_vector);  // once, or per band
 *
 * Capacity: each of the three tables (commands, distinct clip rectangles, text
 * bytes) has its own limit. A command that does not fit is dropped and the
 * buffer remembers it; iui_end_frame() then reports IUI_ERR_CAPACITY with
 * IUI_DETAIL_COMMAND_BUFFER through the renderer extension. Recording never
 * flushes early: a replay only ever sees whole frames, so every band of a frame
 * gets every command that was kept.
 *
 * Text: text_width is forwarded to the wrapped renderer (layout needs the
 * answer while recording). A vector-text frame records the glyph path
 * operations, so a replay does not need the font; a raster-text frame records
 * the string and copies it into the text table.
 */

#ifndef IUI_PORT_CMD_H
#define IUI_PORT_CMD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "iui.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef IUI_CMD_BUF_COMMANDS
#define IUI_CMD_BUF_COMMANDS 1024
#endif

#ifndef IUI_CMD_BUF_CLIPS
#define IUI_CMD_BUF_CLIPS 32
#endif

#ifndef IUI_CMD_BUF_TEXT_BYTES
#define IUI_CMD_BUF_TEXT_BYTES 4096
#endif

typedef enum {
    IUI_CMD_BOX = 1,
    IUI_CMD_TEXT,
    IUI_CMD_CLIP,
    IUI_CMD_LINE,
    IUI_CMD_CIRCLE,
    IUI_CMD_ARC,
    IUI_CMD_PATH_MOVE,
    IUI_CMD_PATH_LINE,
    IUI_CMD_PATH_CURVE,
    IUI_CMD_PATH_STROKE,
} iui_cmd_kind_t;

/* One recorded call. @color is the call's (first) color; @aux is the second
 * color of a circle (stroke), the offset of a text in the text table, or the
 * index of a clip rectangle in the clip table.
 */
typedef struct {
    uint32_t kind; /* iui_cmd_kind_t */
    uint32_t color;
    uint32_t aux;
    union {
        struct {
            iui_rect_t rect;
            float radius;
        } box;
        struct {
            float x, y;
        } text;
        struct {
            float x0, y0, x1, y1, width;
        } line;
        struct {
            float cx, cy, radius, stroke_width;
        } circle;
        struct {
            float cx, cy, radius, start, end, width;
        } arc;
        struct {
            float x1, y1, x2, y2, x3, y3; /* a move or line uses x1, y1 */
        } path;
        struct {
            float width;
        } stroke;
    } u;
} iui_cmd_t;

/* A clip rectangle as set_clip_rect() takes it; the clip table holds each
 * distinct one once
 */
typedef struct {
    uint16_t min_x, min_y, max_x, max_y;
} iui_cmd_clip_t;

typedef struct {
    iui_cmd_t *cmds;
    iui_cmd_clip_t *clips;
    char *text;
    uint32_t cmd_cap, clip_cap, text_cap;
    uint32_t cmd_count, clip_count, text_len;
    /* High-water marks since iui_cmdbuf_init(), next to the capacities */
    uint32_t cmd_peak, clip_peak, text_peak;
    uint32_t dropped; /* commands dropped since the flag was last taken */
    uint32_t dropped_total;

    /* The path being recorded: a path is kept whole or not at all, so a replay
     * never leaves half a glyph in the target's path buffer
     */
    uint32_t path_start;
    bool path_open, path_dropped;

    iui_renderer_t inner;     /* measures text and says what is supported */
    iui_renderer_t renderer;  /* give this to iui_config_t.renderer */
    iui_vector_t vector_data; /* backs vector_ops */
    const iui_vector_t *vector_ops; /* give this to iui_config_t.vector */
} iui_cmdbuf_t;

/* Storage the buffer needs for the three tables, in bytes */
static inline size_t iui_cmdbuf_bytes(uint32_t commands,
                                      uint32_t clips,
                                      uint32_t text_bytes)
{
    /* SIZE_MAX, which no allocation satisfies, rather than a wrapped size */
    size_t cmd_size = sizeof(iui_cmd_t), clip_size = sizeof(iui_cmd_clip_t);
    if (commands > (SIZE_MAX - text_bytes) / cmd_size ||
        clips >
            (SIZE_MAX - text_bytes - (size_t) commands * cmd_size) / clip_size)
        return SIZE_MAX;
    return (size_t) commands * cmd_size + (size_t) clips * clip_size +
           text_bytes;
}

/* Bytes of storage the buffer is using at most since iui_cmdbuf_init() */
static inline size_t iui_cmdbuf_peak_bytes(const iui_cmdbuf_t *cb)
{
    return iui_cmdbuf_bytes(cb->cmd_peak, cb->clip_peak, cb->text_peak);
}

/* Attach caller-owned storage. A capacity of 0 (or NULL storage) makes the
 * table drop everything. The clip table holds at most 65535 rectangles.
 */
static inline void iui_cmdbuf_init(iui_cmdbuf_t *cb,
                                   iui_cmd_t *cmds,
                                   uint32_t cmd_cap,
                                   iui_cmd_clip_t *clips,
                                   uint32_t clip_cap,
                                   char *text,
                                   uint32_t text_cap)
{
    memset(cb, 0, sizeof(*cb));
    cb->cmds = cmds;
    cb->cmd_cap = cmds ? cmd_cap : 0;
    cb->clips = clips;
    cb->clip_cap = clips ? (clip_cap > UINT16_MAX ? UINT16_MAX : clip_cap) : 0;
    cb->text = text;
    cb->text_cap = text ? text_cap : 0;
}

/* Start a new frame: forget the recorded commands. The marks and the drop flag
 * stay: the flag is taken by the frame's end.
 */
static inline void iui_cmdbuf_reset(iui_cmdbuf_t *cb)
{
    cb->cmd_count = 0;
    cb->clip_count = 0;
    cb->text_len = 0;
    cb->path_open = cb->path_dropped = false;
}

/* Return true, and clear the flag, if a command was dropped since the last call
 * (the iui_renderer_ext_t.overflowed hook, @user is the buffer)
 */
static inline bool iui_cmdbuf_take_overflow(void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    bool dropped = cb->dropped != 0;
    cb->dropped = 0;
    return dropped;
}

static inline iui_renderer_ext_t iui_cmdbuf_renderer_ext(void)
{
    return (iui_renderer_ext_t) {.size = sizeof(iui_renderer_ext_t),
                                 .version = IUI_RENDERER_EXT_VERSION,
                                 .overflowed = iui_cmdbuf_take_overflow};
}

static inline void iui_cmdbuf_drop(iui_cmdbuf_t *cb)
{
    /* Saturate: a wrapped count would read as "nothing dropped" */
    if (cb->dropped != UINT32_MAX)
        cb->dropped++;
    if (cb->dropped_total != UINT32_MAX)
        cb->dropped_total++;
}

/* Reserve one command slot, or count a drop */
static inline iui_cmd_t *iui_cmdbuf_push(iui_cmdbuf_t *cb, iui_cmd_kind_t kind)
{
    if (cb->cmd_count >= cb->cmd_cap) {
        iui_cmdbuf_drop(cb);
        return NULL;
    }
    iui_cmd_t *cmd = &cb->cmds[cb->cmd_count++];
    memset(cmd, 0, sizeof(*cmd));
    cmd->kind = kind;
    if (cb->cmd_count > cb->cmd_peak)
        cb->cmd_peak = cb->cmd_count;
    return cmd;
}

static inline void iui_cmdbuf_rec_box(iui_rect_t rect,
                                      float radius,
                                      uint32_t color,
                                      void *user)
{
    iui_cmd_t *cmd = iui_cmdbuf_push((iui_cmdbuf_t *) user, IUI_CMD_BOX);
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.box.rect = rect;
    cmd->u.box.radius = radius;
}

static inline void iui_cmdbuf_rec_text(float x,
                                       float y,
                                       const char *text,
                                       uint32_t color,
                                       void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    size_t size = strlen(text) + 1;
    if (size > cb->text_cap - cb->text_len) {
        iui_cmdbuf_drop(cb);
        return;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, IUI_CMD_TEXT);
    if (!cmd)
        return;
    memcpy(cb->text + cb->text_len, text, size);
    cmd->color = color;
    cmd->aux = cb->text_len;
    cmd->u.text.x = x;
    cmd->u.text.y = y;
    cb->text_len += (uint32_t) size;
    if (cb->text_len > cb->text_peak)
        cb->text_peak = cb->text_len;
}

static inline void iui_cmdbuf_rec_clip(uint16_t min_x,
                                       uint16_t min_y,
                                       uint16_t max_x,
                                       uint16_t max_y,
                                       void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    uint32_t index = 0;
    while (index < cb->clip_count) {
        const iui_cmd_clip_t *c = &cb->clips[index];
        if (c->min_x == min_x && c->min_y == min_y && c->max_x == max_x &&
            c->max_y == max_y)
            break;
        index++;
    }
    bool is_new = index == cb->clip_count;
    if (is_new && cb->clip_count >= cb->clip_cap) {
        iui_cmdbuf_drop(cb);
        return;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, IUI_CMD_CLIP);
    if (!cmd)
        return;
    if (is_new) {
        cb->clips[index] = (iui_cmd_clip_t) {min_x, min_y, max_x, max_y};
        cb->clip_count++;
        if (cb->clip_count > cb->clip_peak)
            cb->clip_peak = cb->clip_count;
    }
    cmd->aux = index;
}

static inline void iui_cmdbuf_rec_line(float x0,
                                       float y0,
                                       float x1,
                                       float y1,
                                       float width,
                                       uint32_t color,
                                       void *user)
{
    iui_cmd_t *cmd = iui_cmdbuf_push((iui_cmdbuf_t *) user, IUI_CMD_LINE);
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.line.x0 = x0;
    cmd->u.line.y0 = y0;
    cmd->u.line.x1 = x1;
    cmd->u.line.y1 = y1;
    cmd->u.line.width = width;
}

static inline void iui_cmdbuf_rec_circle(float cx,
                                         float cy,
                                         float radius,
                                         uint32_t fill,
                                         uint32_t stroke,
                                         float stroke_width,
                                         void *user)
{
    iui_cmd_t *cmd = iui_cmdbuf_push((iui_cmdbuf_t *) user, IUI_CMD_CIRCLE);
    if (!cmd)
        return;
    cmd->color = fill;
    cmd->aux = stroke;
    cmd->u.circle.cx = cx;
    cmd->u.circle.cy = cy;
    cmd->u.circle.radius = radius;
    cmd->u.circle.stroke_width = stroke_width;
}

static inline void iui_cmdbuf_rec_arc(float cx,
                                      float cy,
                                      float radius,
                                      float start,
                                      float end,
                                      float width,
                                      uint32_t color,
                                      void *user)
{
    iui_cmd_t *cmd = iui_cmdbuf_push((iui_cmdbuf_t *) user, IUI_CMD_ARC);
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.arc.cx = cx;
    cmd->u.arc.cy = cy;
    cmd->u.arc.radius = radius;
    cmd->u.arc.start = start;
    cmd->u.arc.end = end;
    cmd->u.arc.width = width;
}

/* One command of a path. When it does not fit, the commands of the path so far
 * are taken back and the rest of the path, up to its stroke, is ignored.
 */
static inline iui_cmd_t *iui_cmdbuf_push_path(iui_cmdbuf_t *cb,
                                              iui_cmd_kind_t kind)
{
    if (cb->path_dropped)
        return NULL;
    if (!cb->path_open) {
        cb->path_open = true;
        cb->path_start = cb->cmd_count;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, kind);
    if (!cmd) {
        cb->cmd_count = cb->path_start;
        cb->path_dropped = true;
    }
    return cmd;
}

static inline void iui_cmdbuf_rec_move(float x, float y, void *user)
{
    iui_cmd_t *cmd =
        iui_cmdbuf_push_path((iui_cmdbuf_t *) user, IUI_CMD_PATH_MOVE);
    if (cmd) {
        cmd->u.path.x1 = x;
        cmd->u.path.y1 = y;
    }
}

static inline void iui_cmdbuf_rec_path_line(float x, float y, void *user)
{
    iui_cmd_t *cmd =
        iui_cmdbuf_push_path((iui_cmdbuf_t *) user, IUI_CMD_PATH_LINE);
    if (cmd) {
        cmd->u.path.x1 = x;
        cmd->u.path.y1 = y;
    }
}

static inline void iui_cmdbuf_rec_curve(float x1,
                                        float y1,
                                        float x2,
                                        float y2,
                                        float x3,
                                        float y3,
                                        void *user)
{
    iui_cmd_t *cmd =
        iui_cmdbuf_push_path((iui_cmdbuf_t *) user, IUI_CMD_PATH_CURVE);
    if (!cmd)
        return;
    cmd->u.path.x1 = x1;
    cmd->u.path.y1 = y1;
    cmd->u.path.x2 = x2;
    cmd->u.path.y2 = y2;
    cmd->u.path.x3 = x3;
    cmd->u.path.y3 = y3;
}

static inline void iui_cmdbuf_rec_stroke(float width,
                                         uint32_t color,
                                         void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    if (cb->path_dropped) {
        cb->path_dropped = cb->path_open = false;
        return;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, IUI_CMD_PATH_STROKE);
    if (!cmd && cb->path_open)
        cb->cmd_count = cb->path_start;
    cb->path_open = false;
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.stroke.width = width;
}

static inline float iui_cmdbuf_text_width(const char *text, void *user)
{
    const iui_cmdbuf_t *cb = (const iui_cmdbuf_t *) user;
    return cb->inner.text_width(text, cb->inner.user);
}

/* Make buf->renderer and buf->vector_ops record. @renderer is the renderer a
 * replay will draw into; the recorder supports the callbacks it has, so the
 * core takes the same drawing paths as it would with @renderer itself. Its
 * text_width is used while recording. @vector is the vector font a replay will
 * draw into (NULL = none). Neither is kept by pointer.
 */
static inline void iui_cmdbuf_wrap(iui_cmdbuf_t *cb,
                                   const iui_renderer_t *renderer,
                                   const iui_vector_t *vector)
{
    cb->inner = *renderer;
    iui_renderer_t rec = {.user = cb};
    rec.draw_box = iui_cmdbuf_rec_box;
    rec.set_clip_rect = iui_cmdbuf_rec_clip;
    if (renderer->draw_text)
        rec.draw_text = iui_cmdbuf_rec_text;
    if (renderer->text_width)
        rec.text_width = iui_cmdbuf_text_width;
    if (renderer->draw_line)
        rec.draw_line = iui_cmdbuf_rec_line;
    if (renderer->draw_circle)
        rec.draw_circle = iui_cmdbuf_rec_circle;
    if (renderer->draw_arc)
        rec.draw_arc = iui_cmdbuf_rec_arc;
    cb->renderer = rec;

    cb->vector_ops = NULL;
    if (vector) {
        cb->vector_data = (iui_vector_t) {.path_move = iui_cmdbuf_rec_move,
                                          .path_line = iui_cmdbuf_rec_path_line,
                                          .path_curve = iui_cmdbuf_rec_curve,
                                          .path_stroke = iui_cmdbuf_rec_stroke};
        cb->vector_ops = &cb->vector_data;
    }
}

/* Draw the recorded frame into @renderer (and @vector for vector text), calling
 * its callbacks in recorded order with @renderer->user. May be called any
 * number of times, for example once per band; it does not change the buffer.
 * The recorded clip calls are replayed as they are, so a target that draws in
 * bands must intersect them with its band itself (a clip set on the target
 * before the replay is replaced by the first recorded one;
 * iui_cmdbuf_replay_bands() replays once per band). A callback the target lacks
 * is skipped.
 *
 * Returns false if @vector->path_overflowed reported dropped points (the
 * target's path buffer was full); the drawing is the same as a direct draw
 * would have done.
 */
static inline bool iui_cmdbuf_replay(const iui_cmdbuf_t *cb,
                                     const iui_renderer_t *renderer,
                                     const iui_vector_t *vector)
{
    void *user = renderer->user;
    bool path_ok = true;
    for (uint32_t i = 0; i < cb->cmd_count; i++) {
        const iui_cmd_t *cmd = &cb->cmds[i];
        switch ((iui_cmd_kind_t) cmd->kind) {
        case IUI_CMD_BOX:
            if (renderer->draw_box)
                renderer->draw_box(cmd->u.box.rect, cmd->u.box.radius,
                                   cmd->color, user);
            break;
        case IUI_CMD_TEXT:
            if (renderer->draw_text)
                renderer->draw_text(cmd->u.text.x, cmd->u.text.y,
                                    cb->text + cmd->aux, cmd->color, user);
            break;
        case IUI_CMD_CLIP: {
            const iui_cmd_clip_t *c = &cb->clips[cmd->aux];
            if (renderer->set_clip_rect)
                renderer->set_clip_rect(c->min_x, c->min_y, c->max_x, c->max_y,
                                        user);
            break;
        }
        case IUI_CMD_LINE:
            if (renderer->draw_line)
                renderer->draw_line(cmd->u.line.x0, cmd->u.line.y0,
                                    cmd->u.line.x1, cmd->u.line.y1,
                                    cmd->u.line.width, cmd->color, user);
            break;
        case IUI_CMD_CIRCLE:
            if (renderer->draw_circle)
                renderer->draw_circle(
                    cmd->u.circle.cx, cmd->u.circle.cy, cmd->u.circle.radius,
                    cmd->color, cmd->aux, cmd->u.circle.stroke_width, user);
            break;
        case IUI_CMD_ARC:
            if (renderer->draw_arc)
                renderer->draw_arc(cmd->u.arc.cx, cmd->u.arc.cy,
                                   cmd->u.arc.radius, cmd->u.arc.start,
                                   cmd->u.arc.end, cmd->u.arc.width, cmd->color,
                                   user);
            break;
        case IUI_CMD_PATH_MOVE:
            if (vector && vector->path_move)
                vector->path_move(cmd->u.path.x1, cmd->u.path.y1, user);
            break;
        case IUI_CMD_PATH_LINE:
            if (vector && vector->path_line)
                vector->path_line(cmd->u.path.x1, cmd->u.path.y1, user);
            break;
        case IUI_CMD_PATH_CURVE:
            if (vector && vector->path_curve)
                vector->path_curve(cmd->u.path.x1, cmd->u.path.y1,
                                   cmd->u.path.x2, cmd->u.path.y2,
                                   cmd->u.path.x3, cmd->u.path.y3, user);
            break;
        case IUI_CMD_PATH_STROKE:
            if (vector && vector->path_stroke) {
                vector->path_stroke(cmd->u.stroke.width, cmd->color, user);
                /* The core asks after every stroke; so does the replay */
                if (vector->path_overflowed && vector->path_overflowed(user))
                    path_ok = false;
            }
            break;
        }
    }
    return path_ok;
}

/* Called around the replay of each band of iui_cmdbuf_replay_bands(): @y0 is
 * the first screen row of the band and @rows its height (less than the
 * requested one for the last band).
 *
 * Return false to stop.
 */
typedef bool (*iui_cmdbuf_band_fn)(int y0, int rows, void *user);

/* Replay the frame once per band of @band_rows rows over a screen @height rows
 * high, top to bottom. @begin prepares the target for the band (select it, for
 * example iui_sw_surface_set_band(), and clear it); @done hands the drawn band
 * on (send it to the display); either may be NULL. The frame is recorded once,
 * before the call: running the UI again per band would advance its animations
 * and consume its input twice.
 *
 * Every recorded clip reaches the target unchanged, so the target must cut it
 * to its band, as iui_raster_set_clip() does; a target that does not draws
 * outside its band. @begin should also reset the clip, as
 * iui_raster_ctx_set_band() does, so a band starts without the last band's
 * clip.
 *
 * Returns false when a band was refused by @begin or @done, or when a replay
 * reported a path overflow (see iui_cmdbuf_replay()); bands after a refused one
 * are not drawn.
 */
static inline bool iui_cmdbuf_replay_bands(const iui_cmdbuf_t *cb,
                                           const iui_renderer_t *renderer,
                                           const iui_vector_t *vector,
                                           int height,
                                           int band_rows,
                                           iui_cmdbuf_band_fn begin,
                                           iui_cmdbuf_band_fn done,
                                           void *user)
{
    if (height <= 0 || band_rows <= 0)
        return false;
    bool ok = true;
    for (int y0 = 0, rows; y0 < height; y0 += rows) {
        rows = band_rows < height - y0 ? band_rows : height - y0;
        if (begin && !begin(y0, rows, user))
            return false;
        if (!iui_cmdbuf_replay(cb, renderer, vector))
            ok = false;
        if (done && !done(y0, rows, user))
            return false;
    }
    return ok;
}

#ifdef __cplusplus
}
#endif

#endif /* IUI_PORT_CMD_H */
