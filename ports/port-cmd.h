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
 *   // once, or per band; false: the target dropped path points, check it
 *   bool drew = iui_cmdbuf_replay(&buf, &real_renderer, real_vector);
 *
 * Capacity: each of the three tables (commands, distinct clip rectangles, text
 * bytes) has its own limit. A command that does not fit is dropped and the
 * buffer remembers it; iui_end_frame() then reports IUI_ERR_CAPACITY with
 * IUI_DETAIL_COMMAND_BUFFER through the renderer extension. Recording never
 * flushes early: a replay only ever sees whole frames, so every band of a frame
 * gets every command that was kept.
 *
 * Text: text_width is forwarded to the wrapped renderer (layout needs the
 * answer while recording). A raster-text frame records the string and copies it
 * into the text table. So does a vector-text frame of a context given
 * iui_cmdbuf_renderer_ext(): it records the string with its size and replays it
 * through the library's glyph emitter into the target's vector callbacks, a few
 * commands a text rather than a path of them per glyph stroke. Without the
 * extension the frame records the glyph path operations, as for any renderer.
 */

#ifndef IUI_PORT_CMD_H
#define IUI_PORT_CMD_H

#include <math.h>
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

/* 0 leaves out the row extents (iui_cmdbuf_set_extents()): the recorder then
 * computes none and a band replay walks every command. A port that never sets
 * them saves their code, about 0.8 KiB on a Cortex-M4.
 */
#ifndef IUI_CMD_BUF_EXTENTS
#define IUI_CMD_BUF_EXTENTS 1
#endif

/* 0 leaves out the recording and the replay of vector text as strings: the
 * extension then carries no vector-text hook, a frame records glyph paths as
 * before, and a replay skips a string command. A port whose text is always
 * raster saves their code, about 0.25 KiB on a Cortex-M4.
 */
#ifndef IUI_CMD_BUF_VECTOR_TEXT
#define IUI_CMD_BUF_VECTOR_TEXT 1
#endif

typedef enum {
    IUI_CMD_BOX = 1,
    IUI_CMD_TEXT,
    IUI_CMD_CLIP,
    IUI_CMD_LINE,
    IUI_CMD_CIRCLE,
    IUI_CMD_ARC,
    IUI_CMD_TEXT_VEC,
    IUI_CMD_PATH_MOVE,
    IUI_CMD_PATH_LINE,
    IUI_CMD_PATH_CURVE,
    IUI_CMD_PATH_STROKE,
    IUI_CMD_PATH_FILL,
} iui_cmd_kind_t;

/* One recorded call. @color is the call's (first) color; @aux is the second
 * color of a circle (stroke), the offset of a text in the text table, or the
 * index of a clip rectangle in the clip table. The kinds from IUI_CMD_PATH_MOVE
 * on are the ones of a path; a stroke or a fill ends it.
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
            float x, y, height, width; /* the box: width measured in the font */
            int ascent;
        } vtext;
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

    /* High-water marks since iui_cmdbuf_init() or the last reset of the marks
     * (iui_cmdbuf_get_memory_stats()), next to the capacities
     */
    uint32_t cmd_peak, clip_peak, text_peak;
    uint32_t dropped; /* commands dropped since the flag was last taken */
    uint32_t dropped_total;

    /* The path being recorded: a path is kept whole or not at all, so a replay
     * never leaves half a glyph in the target's path buffer
     */
    uint32_t path_start;
    bool path_open, path_dropped;
    float path_top, path_bottom;         /* rows the open path reaches */
    uint16_t path_clip_y0, path_clip_y1; /* the clip rows it started under */

    /* Optional row extents (iui_cmdbuf_set_extents()): per command the first
     * and one past the last row it can draw on, in the units of the commands,
     * cut to the clip in force when it was recorded
     */
    uint16_t (*rows)[2];
    float scale;               /* pixels per unit the extents are read at */
    uint16_t clip_y0, clip_y1; /* rows of the clip in force */

    iui_renderer_t inner;     /* measures text and says what is supported */
    iui_renderer_t renderer;  /* give this to iui_config_t.renderer */
    iui_vector_t vector_data; /* backs vector_ops */
    const iui_vector_t *vector_ops; /* give this to iui_config_t.vector */
} iui_cmdbuf_t;

/* Storage the buffer needs for the three tables, in bytes (the extent table of
 * iui_cmdbuf_set_extents() is iui_cmdbuf_extent_bytes() more)
 */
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

/* Bytes of the extent table for @commands commands */
static inline size_t iui_cmdbuf_extent_bytes(uint32_t commands)
{
    size_t bytes = (size_t) commands * sizeof(uint16_t[2]);
    return bytes / sizeof(uint16_t[2]) == commands ? bytes : SIZE_MAX;
}

/* A sum of sizes that saturates, as iui_cmdbuf_bytes() does, rather than wraps
 */
static inline size_t iui_cmdbuf_add_bytes(size_t a, size_t b)
{
    return b > SIZE_MAX - a ? SIZE_MAX : a + b;
}

/* Bytes of storage the buffer is using at most since iui_cmdbuf_init() or the
 * last iui_cmdbuf_get_memory_stats() with reset
 */
static inline size_t iui_cmdbuf_peak_bytes(const iui_cmdbuf_t *cb)
{
    return iui_cmdbuf_add_bytes(
        iui_cmdbuf_bytes(cb->cmd_peak, cb->clip_peak, cb->text_peak),
        cb->rows ? iui_cmdbuf_extent_bytes(cb->cmd_peak) : 0);
}

/* The buffer counted with the context: what iui_get_memory_stats() reports for
 * the context, the buffer's tables as marks in entries (the same peak and
 * capacity as the context's fixed tables), and the bytes of both together.
 */
typedef struct {
    iui_memory_stats_t context; /* all zero without a context */
    iui_memory_mark_t commands, clips, text_bytes;
    size_t buffer_bytes;      /* storage of the three tables, at capacity */
    size_t buffer_peak_bytes; /* the part of it used at most */
    size_t total_bytes;       /* iui_min_memory_size() + buffer_bytes */
} iui_cmdbuf_memory_t;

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
    cb->clip_y1 = UINT16_MAX;
}

/* Fill @out with the memory of the context @ctx (NULL for none: the context
 * part is then zero) and of the buffer @cb. With @reset set, the marks of both
 * restart from the current fill, as iui_get_memory_stats() does for the
 * context, so call it between frames.
 *
 * Returns false and writes nothing for a NULL @cb or @out.
 */
static inline bool iui_cmdbuf_get_memory_stats(iui_context *ctx,
                                               iui_cmdbuf_t *cb,
                                               iui_cmdbuf_memory_t *out,
                                               bool reset)
{
    if (!cb || !out)
        return false;
    *out = (iui_cmdbuf_memory_t) {0};
    if (ctx) {
        if (!iui_get_memory_stats(ctx, &out->context, reset))
            return false;
        out->total_bytes = iui_min_memory_size();
    }
    out->commands = (iui_memory_mark_t) {cb->cmd_peak, cb->cmd_cap};
    out->clips = (iui_memory_mark_t) {cb->clip_peak, cb->clip_cap};
    out->text_bytes = (iui_memory_mark_t) {cb->text_peak, cb->text_cap};
    out->buffer_bytes = iui_cmdbuf_add_bytes(
        iui_cmdbuf_bytes(cb->cmd_cap, cb->clip_cap, cb->text_cap),
        cb->rows ? iui_cmdbuf_extent_bytes(cb->cmd_cap) : 0);
    out->buffer_peak_bytes = iui_cmdbuf_peak_bytes(cb);
    out->total_bytes =
        iui_cmdbuf_add_bytes(out->total_bytes, out->buffer_bytes);
    if (reset) {
        cb->cmd_peak = cb->cmd_count;
        cb->clip_peak = cb->clip_count;
        cb->text_peak = cb->text_len;
    }
    return true;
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
    cb->clip_y0 = 0;
    cb->clip_y1 = UINT16_MAX;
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

/* Write the extent of command @index: the rows from @top to @bottom (units of
 * the commands), widened by a row each way for the edge pixels, cut to the clip
 * in force. NaN or infinity widens to the clip. A row of UINT16_MAX as the end
 * means "no end".
 */
static inline void iui_cmdbuf_store_rows(iui_cmdbuf_t *cb,
                                         uint32_t index,
                                         float top,
                                         float bottom)
{
    uint32_t r0 = 0, r1 = UINT16_MAX;

    /* Beyond a million rows single precision is too coarse to say where the
     * renderer's own rounding puts an edge: the command reaches the clip
     */
    if (top <= bottom && fabsf(top) <= 1e6f && fabsf(bottom) <= 1e6f) {
        float t = floorf(top) - 1.f, b = ceilf(bottom) + 1.f;
        r0 = t <= 0.f ? 0u : t >= 65535.f ? 65535u : (uint32_t) t;
        r1 = b <= 0.f ? 0u : b >= 65535.f ? 65535u : (uint32_t) b;
    }
    if (r0 < cb->clip_y0)
        r0 = cb->clip_y0;
    if (r1 > cb->clip_y1)
        r1 = cb->clip_y1;
    if (r1 < r0)
        r1 = r0;
    cb->rows[index][0] = (uint16_t) r0;
    cb->rows[index][1] = (uint16_t) r1;
}

/* Record that the command just pushed reaches rows @top to @bottom */
static inline void iui_cmdbuf_extent(iui_cmdbuf_t *cb,
                                     const iui_cmd_t *cmd,
                                     float top,
                                     float bottom)
{
#if IUI_CMD_BUF_EXTENTS
    if (cb->rows)
        iui_cmdbuf_store_rows(cb, (uint32_t) (cmd - cb->cmds), top, bottom);
#else
    (void) cb, (void) cmd, (void) top, (void) bottom;
#endif
}

/* Give the buffer a table of row extents, @rows with one entry per command of
 * the command table, read at @scale pixels per unit. With it,
 * iui_cmdbuf_replay_bands() leaves out the commands that cannot reach the band:
 * a command reaches the rows of its own geometry, cut to the clip in force
 * (text, whose size the buffer does not know, reaches the whole clip), and the
 * pass leaves two pixels of margin at @scale. It assumes a target that honors
 * the recorded clips, as every renderer does, and a skipped path reports no
 * overflow. Call it right after iui_cmdbuf_init(), or between frames: commands
 * recorded before it reach every row. A NULL table or a @scale outside (0,
 * 1024] turns it off.
 */
static inline void iui_cmdbuf_set_extents(iui_cmdbuf_t *cb,
                                          uint16_t (*rows)[2],
                                          float scale)
{
    bool usable = IUI_CMD_BUF_EXTENTS && rows && scale > 0.f && scale <= 1024.f;
    cb->rows = usable ? rows : NULL;
    cb->scale = usable ? scale : 0.f;
    for (uint32_t i = 0; usable && i < cb->cmd_count; i++) {
        rows[i][0] = 0;
        rows[i][1] = UINT16_MAX;
    }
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
#if IUI_CMD_BUF_EXTENTS
    /* Until the recorder says more, a command reaches every row */
    if (cb->rows) {
        cb->rows[cb->cmd_count - 1][0] = 0;
        cb->rows[cb->cmd_count - 1][1] = UINT16_MAX;
    }
#endif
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
    iui_cmdbuf_extent((iui_cmdbuf_t *) user, cmd, rect.y, rect.y + rect.height);
}

/* The library's vector font (src/font.c), which the recorder measures with and
 * a replay draws with
 */
#ifndef IUI_INTERNAL_H /* the library's own build declares them */
float iui_text_width_vec(const char *text, float font_height);
float iui_text_pen_width_vec(float font_height);
float iui_text_height_vec(float font_height);
bool iui_vector_text_emit(const iui_vector_t *vector,
                          void *user,
                          float x,
                          float y,
                          const char *text,
                          float font_height,
                          int ascent,
                          uint32_t color);
#endif

/* Reserve a command of @kind and copy @text into the text table for it (its
 * offset is @aux), or count a drop and return NULL when either does not fit
 */
static inline iui_cmd_t *iui_cmdbuf_push_text(iui_cmdbuf_t *cb,
                                              iui_cmd_kind_t kind,
                                              const char *text)
{
    size_t size = strlen(text) + 1;
    if (size > cb->text_cap - cb->text_len) {
        iui_cmdbuf_drop(cb);
        return NULL;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, kind);
    if (!cmd)
        return NULL;
    memcpy(cb->text + cb->text_len, text, size);
    cmd->aux = cb->text_len;
    cb->text_len += (uint32_t) size;
    if (cb->text_len > cb->text_peak)
        cb->text_peak = cb->text_len;
    return cmd;
}

/* The rows and columns past the box of a vector text that its strokes reach:
 * half the pen width, and a pixel where the baseline and glyph points snap. The
 * box is as tall as the glyphs, which is the font height only at the default
 * scale.
 */
static inline float iui_cmdbuf_vtext_pad(float font_height)
{
    return iui_text_pen_width_vec(font_height) * .5f + 1.f;
}

static inline void iui_cmdbuf_rec_text(float x,
                                       float y,
                                       const char *text,
                                       uint32_t color,
                                       void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    iui_cmd_t *cmd = iui_cmdbuf_push_text(cb, IUI_CMD_TEXT, text);
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.text.x = x;
    cmd->u.text.y = y;
    /* The size of the text is the renderer's: it reaches the whole clip */
    iui_cmdbuf_extent(cb, cmd, -INFINITY, INFINITY);
}

#if IUI_CMD_BUF_VECTOR_TEXT
/* The iui_renderer_ext_t.draw_text_vec hook: record the string with the size it
 * is drawn at. A replay draws it with the same strokes the core makes.
 */
static inline void iui_cmdbuf_rec_text_vec(float x,
                                           float y,
                                           const char *text,
                                           float font_height,
                                           int ascent,
                                           uint32_t color,
                                           void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    iui_cmd_t *cmd = iui_cmdbuf_push_text(cb, IUI_CMD_TEXT_VEC, text);
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.vtext.x = x;
    cmd->u.vtext.y = y;
    cmd->u.vtext.height = font_height;
    cmd->u.vtext.width = iui_text_width_vec(text, font_height);
    cmd->u.vtext.ascent = ascent;
    float pad = iui_cmdbuf_vtext_pad(font_height);
    iui_cmdbuf_extent(cb, cmd, y - pad,
                      y + iui_text_height_vec(font_height) + pad);
}
#endif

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
    cb->clip_y0 = min_y;
    cb->clip_y1 = max_y;
    iui_cmdbuf_extent(cb, cmd, -INFINITY, INFINITY);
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
    float pad = fabsf(width) * .5f + 1.f;
    /* fminf() and fmaxf() ignore a NaN: widen to the clip instead */
    if (y0 != y0 || y1 != y1)
        iui_cmdbuf_extent((iui_cmdbuf_t *) user, cmd, -INFINITY, INFINITY);
    else
        iui_cmdbuf_extent((iui_cmdbuf_t *) user, cmd, fminf(y0, y1) - pad,
                          fmaxf(y0, y1) + pad);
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
    float pad = fabsf(radius) + fabsf(stroke_width) + 1.f;
    iui_cmdbuf_extent((iui_cmdbuf_t *) user, cmd, cy - pad, cy + pad);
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
    float pad = fabsf(radius) + fabsf(width) + 1.f;
    iui_cmdbuf_extent((iui_cmdbuf_t *) user, cmd, cy - pad, cy + pad);
}

/* Take back the commands from the start of the open path, and the clip they
 * set, so the rows of the clip in force stay those of the commands that remain
 */
static inline void iui_cmdbuf_rollback_path(iui_cmdbuf_t *cb)
{
    cb->cmd_count = cb->path_start;
    cb->clip_y0 = cb->path_clip_y0;
    cb->clip_y1 = cb->path_clip_y1;
}

/* One command of a path. When it does not fit, the commands of the path so far
 * are taken back and the rest of the path, up to its stroke or fill, is
 * ignored.
 */
static inline iui_cmd_t *iui_cmdbuf_push_path(iui_cmdbuf_t *cb,
                                              iui_cmd_kind_t kind)
{
    if (cb->path_dropped)
        return NULL;
    if (!cb->path_open) {
        cb->path_open = true;
        cb->path_start = cb->cmd_count;
        cb->path_top = INFINITY;
        cb->path_bottom = -INFINITY;
        cb->path_clip_y0 = cb->clip_y0;
        cb->path_clip_y1 = cb->clip_y1;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, kind);
    if (!cmd) {
        iui_cmdbuf_rollback_path(cb);
        cb->path_dropped = true;
    }
    return cmd;
}

/* A point of the open path: the rows it reaches grow (a NaN widens them) */
static inline void iui_cmdbuf_path_reach(iui_cmdbuf_t *cb, float y)
{
    if (y != y) {
        cb->path_top = -INFINITY;
        cb->path_bottom = INFINITY;
        return;
    }
    cb->path_top = fminf(cb->path_top, y);
    cb->path_bottom = fmaxf(cb->path_bottom, y);
}

static inline void iui_cmdbuf_rec_point(iui_cmd_kind_t kind,
                                        float x,
                                        float y,
                                        void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    iui_cmd_t *cmd = iui_cmdbuf_push_path(cb, kind);
    if (cmd) {
        cmd->u.path.x1 = x;
        cmd->u.path.y1 = y;
        iui_cmdbuf_path_reach(cb, y);
    }
}

static inline void iui_cmdbuf_rec_move(float x, float y, void *user)
{
    iui_cmdbuf_rec_point(IUI_CMD_PATH_MOVE, x, y, user);
}

static inline void iui_cmdbuf_rec_path_line(float x, float y, void *user)
{
    iui_cmdbuf_rec_point(IUI_CMD_PATH_LINE, x, y, user);
}

static inline void iui_cmdbuf_rec_curve(float x1,
                                        float y1,
                                        float x2,
                                        float y2,
                                        float x3,
                                        float y3,
                                        void *user)
{
    iui_cmdbuf_t *cb = (iui_cmdbuf_t *) user;
    iui_cmd_t *cmd = iui_cmdbuf_push_path(cb, IUI_CMD_PATH_CURVE);
    if (!cmd)
        return;
    /* The curve stays within the hull of its control points */
    iui_cmdbuf_path_reach(cb, y1);
    iui_cmdbuf_path_reach(cb, y2);
    iui_cmdbuf_path_reach(cb, y3);
    cmd->u.path.x1 = x1;
    cmd->u.path.y1 = y1;
    cmd->u.path.x2 = x2;
    cmd->u.path.y2 = y2;
    cmd->u.path.x3 = x3;
    cmd->u.path.y3 = y3;
}

/* Whether @kind ends the path before it: the stroke or the fill that draws it
 */
static inline bool iui_cmdbuf_ends_path(uint32_t kind)
{
    return kind == IUI_CMD_PATH_STROKE || kind == IUI_CMD_PATH_FILL;
}

/* The command that draws the open path, a stroke of @width or (@kind
 * IUI_CMD_PATH_FILL, @width 0) a fill
 */
static inline void iui_cmdbuf_rec_path_end(iui_cmdbuf_t *cb,
                                           iui_cmd_kind_t kind,
                                           float width,
                                           uint32_t color)
{
    if (cb->path_dropped) {
        cb->path_dropped = cb->path_open = false;
        return;
    }
    iui_cmd_t *cmd = iui_cmdbuf_push(cb, kind);
    if (!cmd && cb->path_open)
        iui_cmdbuf_rollback_path(cb);
#if IUI_CMD_BUF_EXTENTS
    bool had_path = cb->path_open;
#endif
    cb->path_open = false;
    if (!cmd)
        return;
    cmd->color = color;
    cmd->u.stroke.width = width;
#if IUI_CMD_BUF_EXTENTS
    if (cb->rows) {
        /* The whole path gets one extent, so a replay keeps or skips all of it
         */
        float pad = fabsf(width) + 1.f;
        float top = had_path ? cb->path_top - pad : -INFINITY;
        float bottom = had_path ? cb->path_bottom + pad : INFINITY;
        uint32_t last = (uint32_t) (cmd - cb->cmds);
        for (uint32_t i = had_path ? cb->path_start : last; i <= last; i++)
            if (cb->cmds[i].kind >= IUI_CMD_PATH_MOVE)
                iui_cmdbuf_store_rows(cb, i, top, bottom);
    }
#endif
}

static inline void iui_cmdbuf_rec_stroke(float width,
                                         uint32_t color,
                                         void *user)
{
    iui_cmdbuf_rec_path_end((iui_cmdbuf_t *) user, IUI_CMD_PATH_STROKE, width,
                            color);
}

static inline void iui_cmdbuf_rec_fill(uint32_t color, void *user)
{
    iui_cmdbuf_rec_path_end((iui_cmdbuf_t *) user, IUI_CMD_PATH_FILL, 0.f,
                            color);
}

static inline float iui_cmdbuf_text_width(const char *text, void *user)
{
    const iui_cmdbuf_t *cb = (const iui_cmdbuf_t *) user;
    return cb->inner.text_width(text, cb->inner.user);
}

/* The extension to give iui_set_renderer_ext() for a context drawn into the
 * recorder: the drop report, and the vector text of a string (see the top of
 * this file)
 */
static inline iui_renderer_ext_t iui_cmdbuf_renderer_ext(void)
{
    return (iui_renderer_ext_t) {.size = sizeof(iui_renderer_ext_t),
                                 .version = IUI_RENDERER_EXT_VERSION,
#if IUI_CMD_BUF_VECTOR_TEXT
                                 .draw_text_vec = iui_cmdbuf_rec_text_vec,
#endif
                                 .overflowed = iui_cmdbuf_take_overflow};
}

/* Make buf->renderer and buf->vector_ops record. @renderer is the renderer a
 * replay will draw into; the recorder supports the callbacks it has, so the
 * core takes the same drawing paths as it would with @renderer itself. Its
 * text_width is used while recording. @vector is the vector font a replay will
 * draw into (NULL = none); the recorder has the path callbacks it has. Neither
 * is kept by pointer.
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
        /* Only the callbacks the target has, so a vector it lacks a callback of
         * stays incomplete and iui_init() refuses it, as it would the target's
         * own
         */
        cb->vector_data = (iui_vector_t) {0};
        if (vector->path_move)
            cb->vector_data.path_move = iui_cmdbuf_rec_move;
        if (vector->path_line)
            cb->vector_data.path_line = iui_cmdbuf_rec_path_line;
        if (vector->path_curve)
            cb->vector_data.path_curve = iui_cmdbuf_rec_curve;
        if (vector->path_stroke)
            cb->vector_data.path_stroke = iui_cmdbuf_rec_stroke;
        if (vector->path_fill)
            cb->vector_data.path_fill = iui_cmdbuf_rec_fill;
        cb->vector_ops = &cb->vector_data;
    }
}

/* The edges in pixels of a box at @scale, rounded outward as the software
 * rasterizer does (iui_raster_rounded_rect()). False when they could be
 * clamped, or when the far edges depend on whether the compiler fuses the
 * multiply and the add of x * scale + width * scale (each sum is taken the
 * three ways it can be computed, and they must round to the same pixel).
 */
static inline bool iui_cmdbuf_box_edges(const iui_cmd_t *cmd,
                                        float scale,
                                        float *left,
                                        float *top,
                                        float *right,
                                        float *bottom)
{
    float x = cmd->u.box.rect.x, y = cmd->u.box.rect.y;
    float w = cmd->u.box.rect.width, h = cmd->u.box.rect.height;
    *left = floorf(x * scale);
    *top = floorf(y * scale);
    *right = ceilf(x * scale + w * scale);
    *bottom = ceilf(y * scale + h * scale);
    if (*right != ceilf(fmaf(x, scale, w * scale)) ||
        *right != ceilf(fmaf(w, scale, x * scale)) ||
        *bottom != ceilf(fmaf(y, scale, h * scale)) ||
        *bottom != ceilf(fmaf(h, scale, y * scale)))
        return false;
    const float limit = 1000000.f; /* below IUI_RASTER_COORD_LIMIT */
    return fabsf(*left) < limit && fabsf(*top) < limit &&
           fabsf(*right) < limit && fabsf(*bottom) < limit && *left < *right &&
           *top < *bottom;
}

/* A coordinate that is a whole number small enough for sums to be exact */
static inline bool iui_cmdbuf_whole(float v)
{
    return fabsf(v) <= 1048576.f && v == floorf(v);
}

/* Try to make @a and @b, two consecutive boxes drawn at @scale, one box in @a.
 * They merge when drawing the one box sets exactly the pixels the two set: both
 * are opaque, square and of one color (so pixels they share do not matter),
 * they meet edge to edge with the same extent on the other axis, their
 * coordinates are whole numbers (the sums are exact, the edges that touch are
 * the same number), and the pixel edges of the result are the outer edges of
 * the two with no row or column between them.
 */
static inline bool iui_cmdbuf_merge_pair(iui_cmd_t *a,
                                         const iui_cmd_t *b,
                                         float scale)
{
    if (a->kind != IUI_CMD_BOX || b->kind != IUI_CMD_BOX ||
        a->color != b->color || (a->color >> 24) != 0xFFu ||
        !(a->u.box.radius <= 0.f) || !(b->u.box.radius <= 0.f))
        return false;
    const iui_rect_t ra = a->u.box.rect, rb = b->u.box.rect;
    if (!iui_cmdbuf_whole(ra.x) || !iui_cmdbuf_whole(ra.y) ||
        !iui_cmdbuf_whole(ra.width) || !iui_cmdbuf_whole(ra.height) ||
        !iui_cmdbuf_whole(rb.x) || !iui_cmdbuf_whole(rb.y) ||
        !iui_cmdbuf_whole(rb.width) || !iui_cmdbuf_whole(rb.height) ||
        !(ra.width > 0.f) || !(ra.height > 0.f) || !(rb.width > 0.f) ||
        !(rb.height > 0.f) || !(scale > 0.f) || !(scale <= 1024.f))
        return false;

    iui_rect_t m = ra;
    bool horizontal;
    if (ra.y == rb.y && ra.height == rb.height &&
        (ra.x + ra.width == rb.x || rb.x + rb.width == ra.x)) {
        horizontal = true;
        m.x = ra.x < rb.x ? ra.x : rb.x;
        m.width = ra.width + rb.width;
    } else if (ra.x == rb.x && ra.width == rb.width &&
               (ra.y + ra.height == rb.y || rb.y + rb.height == ra.y)) {
        horizontal = false;
        m.y = ra.y < rb.y ? ra.y : rb.y;
        m.height = ra.height + rb.height;
    } else {
        return false;
    }

    iui_cmd_t merged = *a;
    merged.u.box.rect = m;
    float al, at, ar, ab, bl, bt, br, bb, ml, mt, mr, mb;
    if (!iui_cmdbuf_box_edges(a, scale, &al, &at, &ar, &ab) ||
        !iui_cmdbuf_box_edges(b, scale, &bl, &bt, &br, &bb) ||
        !iui_cmdbuf_box_edges(&merged, scale, &ml, &mt, &mr, &mb))
        return false;
    bool same;
    if (horizontal)
        same = ml == (al < bl ? al : bl) && mr == (ar > br ? ar : br) &&
               mt == at && mb == ab && at == bt && ab == bb &&
               (al < bl ? bl <= ar : al <= br);
    else
        same = mt == (at < bt ? at : bt) && mb == (ab > bb ? ab : bb) &&
               ml == al && mr == ar && al == bl && ar == br &&
               (at < bt ? bt <= ab : at <= bb);
    if (!same)
        return false;
    a->u.box.rect = m;
    return true;
}

/* Merge the boxes of the recorded frame that can be merged, in place, for a
 * target that draws at @scale (1 for none). A run of consecutive boxes is
 * folded as far as iui_cmdbuf_merge_pair() allows. A clip call that sets the
 * clip already in force is dropped, so it does not part two boxes; the first
 * clip call of a frame is always kept. Nothing else moves: commands keep their
 * order, so a replay of the merged frame sets the same pixels as one of the
 * frame as recorded, which is checked for every benchmark scene.
 *
 * Returns the number of commands removed. The marks of the buffer are not
 * lowered.
 */
static inline uint32_t iui_cmdbuf_merge_boxes(iui_cmdbuf_t *cb, float scale)
{
    uint32_t out = 0, clip = UINT32_MAX;
    if (cb->path_open) /* path_start indexes the commands as recorded */
        return 0;
    for (uint32_t i = 0; i < cb->cmd_count; i++) {
        iui_cmd_t cmd = cb->cmds[i];
        uint16_t r0 = cb->rows ? cb->rows[i][0] : 0;
        uint16_t r1 = cb->rows ? cb->rows[i][1] : 0;
        if (cmd.kind == IUI_CMD_CLIP) {
            if (cmd.aux == clip)
                continue;
            clip = cmd.aux;
        } else if (out > 0 &&
                   iui_cmdbuf_merge_pair(&cb->cmds[out - 1], &cmd, scale)) {
            /* The box reaches the rows of both */
            if (cb->rows) {
                uint16_t(*kept) = cb->rows[out - 1];
                kept[0] = r0 < kept[0] ? r0 : kept[0];
                kept[1] = r1 > kept[1] ? r1 : kept[1];
            }
            continue;
        }
        if (cb->rows) {
            cb->rows[out][0] = r0;
            cb->rows[out][1] = r1;
        }
        cb->cmds[out++] = cmd;
    }
    uint32_t removed = cb->cmd_count - out;
    cb->cmd_count = out;
    return removed;
}

/* Replay commands [@first, @last) of the frame, as iui_cmdbuf_replay() replays
 * all of them: in order, with the recorded arguments, into @renderer and
 * @vector. @last past the end is the end, and an empty range (@first at or past
 * @last, or past the end of the frame) draws nothing. A port that hands the
 * stream to its target in pieces (a batch of boxes, one path) calls this once
 * per piece; consecutive ranges in order draw what one replay draws, the clip
 * being the target's state between them. A path (its points and its stroke)
 * must stay in one range.
 *
 * Returns false if the target reported dropped path points after a stroke or
 * fill of this range.
 */
static inline bool iui_cmdbuf_replay_range(const iui_cmdbuf_t *cb,
                                           uint32_t first,
                                           uint32_t last,
                                           const iui_renderer_t *renderer,
                                           const iui_vector_t *vector)
{
    void *user = renderer->user;
    bool path_ok = true;
    if (last > cb->cmd_count)
        last = cb->cmd_count;
    for (uint32_t i = first; i < last; i++) {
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
        case IUI_CMD_TEXT_VEC:
#if IUI_CMD_BUF_VECTOR_TEXT
            if (vector && vector->path_move && vector->path_line &&
                vector->path_curve && vector->path_stroke &&
                !iui_vector_text_emit(vector, user, cmd->u.vtext.x,
                                      cmd->u.vtext.y, cb->text + cmd->aux,
                                      cmd->u.vtext.height, cmd->u.vtext.ascent,
                                      cmd->color))
                path_ok = false;
#endif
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
        case IUI_CMD_PATH_FILL:
            if (vector && vector->path_fill) {
                vector->path_fill(cmd->color, user);
                if (vector->path_overflowed && vector->path_overflowed(user))
                    path_ok = false;
            }
            break;
        }
    }
    return path_ok;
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
    return iui_cmdbuf_replay_range(cb, 0, cb->cmd_count, renderer, vector);
}

/* Exchange the recorded frames of @a and @b: their tables, capacities and
 * counts. A port that keeps the frame on the display for iui_cmdbuf_diff()
 * records into @a (the one the context was wrapped with) and swaps it with @b
 * after the frame, so @b then holds the frame just recorded, and @a the older
 * one, ready for iui_cmdbuf_reset(). Nothing is copied; the marks and the drop
 * counts stay where they are.
 */
static inline void iui_cmdbuf_swap_frames(iui_cmdbuf_t *a, iui_cmdbuf_t *b)
{
    iui_cmdbuf_t t = *a;
    a->cmds = b->cmds, a->clips = b->clips, a->text = b->text;
    a->rows = b->rows, a->scale = b->scale;
    a->cmd_cap = b->cmd_cap, a->clip_cap = b->clip_cap;
    a->text_cap = b->text_cap;
    a->cmd_count = b->cmd_count, a->clip_count = b->clip_count;
    a->text_len = b->text_len;
    b->cmds = t.cmds, b->clips = t.clips, b->text = t.text, b->rows = t.rows,
    b->scale = t.scale;
    b->cmd_cap = t.cmd_cap, b->clip_cap = t.clip_cap, b->text_cap = t.text_cap;
    b->cmd_count = t.cmd_count, b->clip_count = t.clip_count;
    b->text_len = t.text_len;
}

/* Whether the recorded command @i of @a and the command @j of @b are the same
 * call: the same kind and arguments, text compared by content, a clip call by
 * its rectangle (the indexes into the two clip tables mean nothing across
 * buffers)
 */
static inline bool iui_cmdbuf_same_command(const iui_cmdbuf_t *a,
                                           uint32_t i,
                                           const iui_cmdbuf_t *b,
                                           uint32_t j)
{
    const iui_cmd_t *ca = &a->cmds[i], *cb = &b->cmds[j];
    if (ca->kind != cb->kind)
        return false;
    if (ca->kind == IUI_CMD_CLIP)
        return !memcmp(&a->clips[ca->aux], &b->clips[cb->aux],
                       sizeof(iui_cmd_clip_t));
    if (ca->kind == IUI_CMD_TEXT)
        return ca->color == cb->color && ca->u.text.x == cb->u.text.x &&
               ca->u.text.y == cb->u.text.y &&
               !strcmp(a->text + ca->aux, b->text + cb->aux);

    if (ca->kind == IUI_CMD_TEXT_VEC)
        return ca->color == cb->color &&
               !memcmp(&ca->u.vtext, &cb->u.vtext, sizeof(ca->u.vtext)) &&
               !strcmp(a->text + ca->aux, b->text + cb->aux);

    /* Unused bytes of the union are zero (iui_cmdbuf_push()), so the bytes say
     * whether the arguments are the same, a NaN included
     */
    return !memcmp(ca, cb, sizeof(*ca));
}

/* True when @a and @b record the same frame: the same calls in the same order,
 * so rasterizing the second draws what the first drew and a port can skip both
 * the rasterizer and the flush. A frame that dropped commands compares as what
 * it kept. Frames read at different scales (iui_cmdbuf_set_extents()) are not
 * equal.
 */
static inline bool iui_cmdbuf_equal(const iui_cmdbuf_t *a,
                                    const iui_cmdbuf_t *b)
{
    if (a->cmd_count != b->cmd_count || a->scale != b->scale)
        return false;
    for (uint32_t i = 0; i < a->cmd_count; i++)
        if (!iui_cmdbuf_same_command(a, i, b, i))
            return false;
    return true;
}

/* Pixels beyond this (2^20) are where single precision cannot place an edge: a
 * command out there reaches its whole clip, and a clip with no end stops here
 */
#define IUI_CMD_BUF_PIXEL_LIMIT 1048576.f

/* The pixels the command @i can change, as the rectangle [*x0, *x1) x [*y0,
 * *y1) at @scale pixels per unit, cut to @clip (NULL: no clip yet). A path is
 * taken whole, from its first point to its stroke (@end is its last command, or
 * @i), and a text reaches the whole clip, as the extents do.
 *
 * Returns false when the command changes nothing (a clip call, or nothing is
 * left after the clip).
 */
static inline bool iui_cmdbuf_area(const iui_cmdbuf_t *cb,
                                   uint32_t i,
                                   float scale,
                                   const iui_cmd_clip_t *clip,
                                   uint32_t *end,
                                   float *x0,
                                   float *y0,
                                   float *x1,
                                   float *y1)
{
    const iui_cmd_t *cmd = &cb->cmds[i];
    *end = i;
    float lo_x = INFINITY, lo_y = INFINITY, hi_x = -INFINITY, hi_y = -INFINITY;
    float pad = 0.f;
    bool wide = false; /* reaches the clip */

    switch ((iui_cmd_kind_t) cmd->kind) {
    case IUI_CMD_CLIP:
        return false;
    case IUI_CMD_BOX:
        lo_x = cmd->u.box.rect.x, hi_x = lo_x + cmd->u.box.rect.width;
        lo_y = cmd->u.box.rect.y, hi_y = lo_y + cmd->u.box.rect.height;
        break;
    case IUI_CMD_LINE:
        lo_x = fminf(cmd->u.line.x0, cmd->u.line.x1);
        hi_x = fmaxf(cmd->u.line.x0, cmd->u.line.x1);
        lo_y = fminf(cmd->u.line.y0, cmd->u.line.y1);
        hi_y = fmaxf(cmd->u.line.y0, cmd->u.line.y1);
        pad = fabsf(cmd->u.line.width) * .5f + 1.f;
        /* fminf() and fmaxf() ignore a NaN */
        wide = cmd->u.line.x0 != cmd->u.line.x0 ||
               cmd->u.line.x1 != cmd->u.line.x1 ||
               cmd->u.line.y0 != cmd->u.line.y0 ||
               cmd->u.line.y1 != cmd->u.line.y1;
        break;
    case IUI_CMD_CIRCLE:
        lo_x = hi_x = cmd->u.circle.cx, lo_y = hi_y = cmd->u.circle.cy;
        pad = fabsf(cmd->u.circle.radius) + fabsf(cmd->u.circle.stroke_width) +
              1.f;
        break;
    case IUI_CMD_ARC:
        lo_x = hi_x = cmd->u.arc.cx, lo_y = hi_y = cmd->u.arc.cy;
        pad = fabsf(cmd->u.arc.radius) + fabsf(cmd->u.arc.width) + 1.f;
        break;
    case IUI_CMD_TEXT:
        wide = true;
        break;
    case IUI_CMD_TEXT_VEC:
        /* The box of the text, and what its strokes reach past it (see
         * iui_cmdbuf_rec_text_vec()); a NaN in it fails the range test below
         */
        lo_x = cmd->u.vtext.x, hi_x = lo_x + cmd->u.vtext.width;

        /* The pen advances from the snapped x, a sum the width alone does not
         * round the same way far from the origin
         */
        hi_x += fabsf(hi_x) * 1e-5f;
        lo_y = cmd->u.vtext.y;
        hi_y = lo_y + iui_text_height_vec(cmd->u.vtext.height);
        pad = iui_cmdbuf_vtext_pad(cmd->u.vtext.height);
        break;
    case IUI_CMD_PATH_MOVE:
    case IUI_CMD_PATH_LINE:
    case IUI_CMD_PATH_CURVE:
    case IUI_CMD_PATH_STROKE:
    case IUI_CMD_PATH_FILL: {
        /* From the stroke or fill before it to the one that draws it: other
         * calls may sit between the points of a path, and the clip it is drawn
         * under is the one at its stroke, so the clip is not used for it
         */
        uint32_t first = i, last = i;
        clip = NULL;
        while (first > 0 && !iui_cmdbuf_ends_path(cb->cmds[first - 1].kind))
            first--;
        while (last + 1 < cb->cmd_count &&
               !iui_cmdbuf_ends_path(cb->cmds[last].kind))
            last++;
        *end = last;
        for (uint32_t k = first; k <= last; k++) {
            const iui_cmd_t *p = &cb->cmds[k];
            if (p->kind < IUI_CMD_PATH_MOVE)
                continue;
            if (iui_cmdbuf_ends_path(p->kind)) {
                pad = fabsf(p->u.stroke.width) + 1.f;
                continue;
            }

            /* A move or a line has one point, a curve three (the hull of its
             * control points holds it); the fields a point does not use are 0
             */
            const float *pt = &p->u.path.x1;
            for (int n = 0; n < (p->kind == IUI_CMD_PATH_CURVE ? 3 : 1); n++) {
                wide = wide || pt[2 * n] != pt[2 * n] ||
                       pt[2 * n + 1] != pt[2 * n + 1];
                lo_x = fminf(lo_x, pt[2 * n]), hi_x = fmaxf(hi_x, pt[2 * n]);
                lo_y = fminf(lo_y, pt[2 * n + 1]);
                hi_y = fmaxf(hi_y, pt[2 * n + 1]);
            }
        }
        break;
    }
    }

    /* Beyond 2^20 pixels single precision is too coarse to say where the
     * renderer's own rounding puts an edge: the command reaches the whole clip.
     * A clip that ends at UINT16_MAX is the one that resets the clip (the
     * software rasterizer takes it so), whatever the scale.
     */
    const float limit = IUI_CMD_BUF_PIXEL_LIMIT;
    wide = wide || !(lo_x <= hi_x) || !(lo_y <= hi_y) ||
           !(fabsf(lo_x * scale) <= limit) || !(fabsf(hi_x * scale) <= limit) ||
           !(fabsf(lo_y * scale) <= limit) || !(fabsf(hi_y * scale) <= limit) ||
           !(pad * scale <= limit);
    float cx0 = 0.f, cy0 = 0.f, cx1 = limit, cy1 = limit;
    if (clip) {
        cx0 = floorf((float) clip->min_x * scale);
        cy0 = floorf((float) clip->min_y * scale);
        if (clip->max_x != UINT16_MAX)
            cx1 = fminf(ceilf((float) clip->max_x * scale), limit);
        if (clip->max_y != UINT16_MAX)
            cy1 = fminf(ceilf((float) clip->max_y * scale), limit);
    }
    /* A row or column more each way for the edge pixels, as the extents add */
    *x0 = wide ? cx0 : fmaxf(floorf((lo_x - pad) * scale) - 1.f, cx0);
    *y0 = wide ? cy0 : fmaxf(floorf((lo_y - pad) * scale) - 1.f, cy0);
    *x1 = wide ? cx1 : fminf(ceilf((hi_x + pad) * scale) + 1.f, cx1);
    *y1 = wide ? cy1 : fminf(ceilf((hi_y + pad) * scale) + 1.f, cy1);
    return *x0 < *x1 && *y0 < *y1;
}

/* The damage table of the library (src/damage.c), which iui_cmdbuf_diff() uses
 * to merge rectangles
 */
#if !defined(IUI_INTERNAL_H) || !defined(CONFIG_FEATURE_DAMAGE)
/* the library's own build declares it when the damage table is built */
void iui_damage_insert(iui_rect_t *tab,
                       size_t *count,
                       size_t cap,
                       iui_rect_t r);
#endif

/* One side of iui_cmdbuf_diff(): the area of the command @i of @cb, if it
 * changes anything, goes into the damage table. A path is added once: the other
 * commands of it up to @done (the end of the last path added, UINT32_MAX for
 * none) are already in.
 */
static inline void iui_cmdbuf_diff_add(const iui_cmdbuf_t *cb,
                                       uint32_t i,
                                       float scale,
                                       const iui_cmd_clip_t *clip,
                                       uint32_t *done,
                                       iui_rect_t *rects,
                                       size_t *count,
                                       size_t max)
{
    float x0, y0, x1, y1;
    uint32_t end;
    if (cb->cmds[i].kind >= IUI_CMD_PATH_MOVE && *done != UINT32_MAX &&
        i <= *done)
        return;
    if (iui_cmdbuf_area(cb, i, scale, clip, &end, &x0, &y0, &x1, &y1))
        iui_damage_insert(rects, count, max,
                          (iui_rect_t) {x0, y0, x1 - x0, y1 - y0});
    if (cb->cmds[i].kind >= IUI_CMD_PATH_MOVE)
        *done = end;
}

/* How far ahead iui_cmdbuf_diff() looks for a command that moved by an
 * insertion or a deletion
 */
#define IUI_CMD_BUF_DIFF_LOOKAHEAD 8u

/* A draw call that leaves no state behind: not a clip, not part of a path. A
 * vector text is one: it builds and strokes paths of its own within the call.
 */
static inline bool iui_cmdbuf_stateless(const iui_cmd_t *cmd)
{
    return cmd->kind != IUI_CMD_CLIP && cmd->kind < IUI_CMD_PATH_MOVE;
}

/* Whether a path is being built after @cmd: its points open one, its stroke
 * closes it
 */
static inline void iui_cmdbuf_track_path(const iui_cmd_t *cmd, bool *open)
{
    if (iui_cmdbuf_ends_path(cmd->kind))
        *open = false;
    else if (cmd->kind >= IUI_CMD_PATH_MOVE)
        *open = true;
}

/* The distance k, 1 to IUI_CMD_BUF_DIFF_LOOKAHEAD, at which the command @ia + k
 * of @a is the command @ib of @b, with the commands @ia up to it all stateless:
 * those k commands of @a are the ones @b lacks. 0 when there is none.
 */
static inline uint32_t iui_cmdbuf_find_ahead(const iui_cmdbuf_t *a,
                                             uint32_t ia,
                                             const iui_cmdbuf_t *b,
                                             uint32_t ib)
{
    if (ib >= b->cmd_count || !iui_cmdbuf_stateless(&b->cmds[ib]))
        return 0;
    for (uint32_t k = 0;
         k <= IUI_CMD_BUF_DIFF_LOOKAHEAD && ia + k < a->cmd_count; k++) {
        if (!iui_cmdbuf_stateless(&a->cmds[ia + k]))
            return 0;
        if (k > 0 && iui_cmdbuf_same_command(a, ia + k, b, ib))
            return k;
    }
    return 0;
}

/* Compare two recorded frames, @prev the one on the display and @cur the new
 * one, command by command and write the pixels that can differ between them to
 * @rects (room for @max, whole pixels, in the pixels of the display at the
 * scale of @cur, see iui_cmdbuf_set_extents()). A command counts when it is not
 * the same call at the same place in both frames, or when the clip in force
 * differs; both its old and its new area are added, a path as a whole, a text
 * as the whole clip (a vector text as its box). A command inserted in one frame
 * or deleted from it is found again: when the commands differ, and no path is
 * being built in either frame, the next IUI_CMD_BUF_DIFF_LOOKAHEAD of either
 * frame are searched for the other's command, and if only stateless draw calls
 * lie between (no clip or path), only those are damage and the frames go on in
 * step. A change of clips or paths stays the conservative comparison by
 * position. Flushing these rectangles from a full redraw of @cur leaves the
 * display equal to that redraw, provided a target that honors the clips and
 * draws no miters. The rectangles are merged by the damage table's policy
 * (src/damage.c), so with @max of 1 there is one bounding box; they are not cut
 * to the screen, which a port does itself.
 *
 * Returns the number of rectangles, 0 for identical frames (see
 * iui_cmdbuf_equal()) and also for @max of 0 or a NULL @rects, which hold
 * nothing. It calls iui_damage_insert() of the library's damage table, so the
 * library must be built with CONFIG_FEATURE_DAMAGE (a port that does not call
 * this function links without it).
 *
 * The cost is the second frame: a port keeps the last recorded frame in a
 * second buffer and swaps the two (iui_cmdbuf_swap_frames()), so the command
 * storage doubles, 36 bytes a command (and 4 with extents).
 */
static inline size_t iui_cmdbuf_diff(const iui_cmdbuf_t *prev,
                                     const iui_cmdbuf_t *cur,
                                     iui_rect_t *rects,
                                     size_t max)
{
    size_t count = 0;
    if (!rects || max == 0)
        return 0;
    /* Frames at different scales have no pixels in common: all of them */
    if (prev->scale != cur->scale) {
        rects[0] = (iui_rect_t) {0.f, 0.f, IUI_CMD_BUF_PIXEL_LIMIT,
                                 IUI_CMD_BUF_PIXEL_LIMIT};
        return 1;
    }
    float scale = cur->scale > 0.f ? cur->scale : 1.f;
    iui_cmd_clip_t clip_p, clip_c; /* the clip in force in each frame */
    bool set_p = false, set_c = false;
    uint32_t done_p = UINT32_MAX, done_c = UINT32_MAX; /* paths added */
    uint32_t ip = 0, ic = 0;
    bool open_p = false, open_c = false; /* a path is being built */
    while (ip < prev->cmd_count || ic < cur->cmd_count) {
        bool in_p = ip < prev->cmd_count, in_c = ic < cur->cmd_count;
        if (in_p && in_c && prev->cmds[ip].kind != IUI_CMD_CLIP &&
            set_p == set_c &&
            (!set_p || !memcmp(&clip_p, &clip_c, sizeof(clip_p)))) {
            /* Under one clip: the same call, or one that an insertion or a
             * deletion moved
             */
            if (iui_cmdbuf_same_command(prev, ip, cur, ic)) {
                iui_cmdbuf_track_path(&prev->cmds[ip], &open_p);
                iui_cmdbuf_track_path(&cur->cmds[ic], &open_c);
                ip++, ic++;
                continue;
            }
            /* Not inside a path, whose strokes would pair up differently */
            bool look = !open_p && !open_c;
            uint32_t ins = look ? iui_cmdbuf_find_ahead(cur, ic, prev, ip) : 0;
            uint32_t del = look ? iui_cmdbuf_find_ahead(prev, ip, cur, ic) : 0;
            if (ins && (!del || ins <= del)) {
                for (uint32_t k = 0; k < ins; k++)
                    iui_cmdbuf_diff_add(cur, ic + k, scale,
                                        set_c ? &clip_c : NULL, &done_c, rects,
                                        &count, max);
                ic += ins;
                continue;
            }
            if (del) {
                for (uint32_t k = 0; k < del; k++)
                    iui_cmdbuf_diff_add(prev, ip + k, scale,
                                        set_p ? &clip_p : NULL, &done_p, rects,
                                        &count, max);
                ip += del;
                continue;
            }
        }
        if (in_p)
            iui_cmdbuf_diff_add(prev, ip, scale, set_p ? &clip_p : NULL,
                                &done_p, rects, &count, max);
        if (in_c)
            iui_cmdbuf_diff_add(cur, ic, scale, set_c ? &clip_c : NULL, &done_c,
                                rects, &count, max);
        /* A clip call is state, and draws nothing itself */
        if (in_p && prev->cmds[ip].kind == IUI_CMD_CLIP)
            clip_p = prev->clips[prev->cmds[ip].aux], set_p = true;
        if (in_c && cur->cmds[ic].kind == IUI_CMD_CLIP)
            clip_c = cur->clips[cur->cmds[ic].aux], set_c = true;
        if (in_p)
            iui_cmdbuf_track_path(&prev->cmds[ip], &open_p);
        if (in_c)
            iui_cmdbuf_track_path(&cur->cmds[ic], &open_c);
        ip += in_p, ic += in_c;
    }
    return count;
}

/* Called around the replay of each band of iui_cmdbuf_replay_bands(): @y0 is
 * the first screen row of the band and @rows its height (less than the
 * requested one for the last band).
 *
 * Return false to stop.
 */
typedef bool (*iui_cmdbuf_band_fn)(int y0, int rows, void *user);

/* Whether command @i can reach the rows [@y0, @y0 + @rows) of the target: it
 * does unless its extent ends above the band or starts below it, with two
 * pixels of margin. A clip call always counts, it is state.
 */
static inline bool iui_cmdbuf_reaches(const iui_cmdbuf_t *cb,
                                      uint32_t i,
                                      int y0,
                                      int rows)
{
    if (cb->cmds[i].kind == IUI_CMD_CLIP)
        return true;
    uint16_t top = cb->rows[i][0], end = cb->rows[i][1];
    if (end != UINT16_MAX && (float) end * cb->scale + 2.f <= (float) y0)
        return false;
    return !((float) top * cb->scale - 2.f >= (float) y0 + (float) rows);
}

/* Replay the commands that reach the band, in runs, for a buffer with extents
 */
static inline bool iui_cmdbuf_replay_band(const iui_cmdbuf_t *cb,
                                          const iui_renderer_t *renderer,
                                          const iui_vector_t *vector,
                                          int y0,
                                          int rows)
{
#if IUI_CMD_BUF_EXTENTS
    if (!cb->rows)
        return iui_cmdbuf_replay(cb, renderer, vector);
    bool ok = true;
    for (uint32_t i = 0; i < cb->cmd_count;) {
        if (!iui_cmdbuf_reaches(cb, i, y0, rows)) {
            i++;
            continue;
        }
        uint32_t j = i + 1;
        while (j < cb->cmd_count && iui_cmdbuf_reaches(cb, j, y0, rows))
            j++;
        ok &= iui_cmdbuf_replay_range(cb, i, j, renderer, vector);
        i = j;
    }
    return ok;
#else
    (void) y0, (void) rows;
    return iui_cmdbuf_replay(cb, renderer, vector);
#endif
}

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
 * With row extents (iui_cmdbuf_set_extents()) a band replays only the commands
 * that can reach its rows, as runs through iui_cmdbuf_replay_range(); the
 * pixels are those of a replay of every command.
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
        if (!iui_cmdbuf_replay_band(cb, renderer, vector, y0, rows))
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
