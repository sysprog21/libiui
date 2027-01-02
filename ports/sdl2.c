/*
 * SDL2 Backend Implementation for libiui
 *
 * This file implements the iui_port_t interface using SDL2. All HiDPI scaling
 * is handled transparently.
 *
 * Architecture:
 *   Unlike headless.c and wasm.c which use software rendering via port-sw.h's
 *   rasterizer, SDL2 uses hardware-accelerated SDL_Renderer for primitives.
 *   However, vector font path handling (Bezier tessellation) is shared via
 *   iui_path_state_t and the _scaled path functions from port-sw.h.
 *
 *   This design eliminates Bezier curve code duplication while allowing each
 *   port to use its optimal rendering approach for primitives.
 */

#include <SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "iui.h"
#include "port-sw.h"
#include "port.h"

/* SDL2 port context - holds all platform-specific state. */
struct iui_port_ctx {
    SDL_Window *window;
    SDL_Renderer *renderer;
    float scale; /* HiDPI scale factor */

    /* Vector path state for font rendering (uses shared state from port-sw.h)
     *
     * Note: Path points are stored in physical (scaled) coordinates.
     */
    iui_path_state_t path;

    /* Timing */
    Uint64 last_frame_ticks;
    float delta_time;

    /* Event state */
    bool running;
    bool exit_requested;

    /* Input queued by the events of poll_events, and this frame's input taken
     * from it at its end
     */
    iui_port_input queued_input, frame_input;
    iui_port_key_queue keys; /* keys and text not handed out yet */

    /* Callbacks (stored for get_renderer_callbacks) */
    iui_renderer_t render_ops;
    iui_vector_t vector_ops;
};

/* Internal Helper Functions */

static void set_color(SDL_Renderer *r, uint32_t srgb_color)
{
    uint8_t a = (srgb_color >> 24) & 0xFF;
    uint8_t rv = (srgb_color >> 16) & 0xFF;
    uint8_t g = (srgb_color >> 8) & 0xFF;
    uint8_t b = srgb_color & 0xFF;
    SDL_SetRenderDrawColor(r, rv, g, b, a);
}

static void draw_rounded_rect_scaled(SDL_Renderer *r,
                                     float x,
                                     float y,
                                     float w,
                                     float h,
                                     float radius,
                                     float scale)
{
    /* Scale to physical pixels */
    x *= scale, y *= scale;
    w *= scale, h *= scale;
    radius *= scale;

    int ix = (int) floorf(x), iy = (int) floorf(y);
    int iw = (int) ceilf(x + w) - ix;
    int ih = (int) ceilf(y + h) - iy;

    if (iw <= 0 || ih <= 0)
        return;

    if (radius <= 0.5f) {
        SDL_Rect rect = {ix, iy, iw, ih};
        SDL_RenderFillRect(r, &rect);
        return;
    }

    int iradius = (int) roundf(radius);
    if (iradius > iw / 2)
        iradius = iw / 2;
    if (iradius > ih / 2)
        iradius = ih / 2;
    if (iradius < 1)
        iradius = 1;

    float r2 = (float) iradius * (float) iradius;

    /* Rows between the corners span the full width: one fill */
    if (ih > 2 * iradius) {
        SDL_Rect band = {ix, iy + iradius, iw, ih - 2 * iradius};
        SDL_RenderFillRect(r, &band);
    }

    /* Corner rows, inset by the circle: the top ones and their mirror */
    for (int row = 0; row < iradius; row++) {
        int inset = 0;
        float dy = (float) (iradius - row) - 0.5f;
        if (dy * dy < r2)
            inset = iradius - (int) floorf(sqrtf(r2 - dy * dy));
        if (inset < 0)
            inset = 0;
        int x_start = ix + inset, x_end = ix + iw - inset;
        if (x_end <= x_start)
            continue;

        /* A box one pixel high has a single row: its mirror is itself, and
         * drawing it twice would darken a translucent color
         */
        int top = iy + row, bottom = iy + ih - 1 - row;
        SDL_RenderDrawLine(r, x_start, top, x_end - 1, top);
        if (bottom != top)
            SDL_RenderDrawLine(r, x_start, bottom, x_end - 1, bottom);
    }
}

/* Renderer Callbacks (iui_renderer_t implementation) */

static void sdl2_draw_box(iui_rect_t rect,
                          float radius,
                          uint32_t srgb_color,
                          void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    set_color(ctx->renderer, srgb_color);
    draw_rounded_rect_scaled(ctx->renderer, rect.x, rect.y, rect.width,
                             rect.height, radius, ctx->scale);
}

static void sdl2_set_clip_rect(uint16_t min_x,
                               uint16_t min_y,
                               uint16_t max_x,
                               uint16_t max_y,
                               void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;

    if (min_x == 0 && min_y == 0 && max_x == UINT16_MAX &&
        max_y == UINT16_MAX) {
        SDL_RenderSetClipRect(ctx->renderer, NULL);
    } else {
        SDL_Rect clip = {(int) (min_x * ctx->scale), (int) (min_y * ctx->scale),
                         (int) ((max_x - min_x) * ctx->scale),
                         (int) ((max_y - min_y) * ctx->scale)};
        SDL_RenderSetClipRect(ctx->renderer, &clip);
    }
}

static void sdl2_draw_line(float x0,
                           float y0,
                           float x1,
                           float y1,
                           float width,
                           uint32_t srgb_color,
                           void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    set_color(ctx->renderer, srgb_color);

    float sx0 = x0 * ctx->scale, sy0 = y0 * ctx->scale;
    float sx1 = x1 * ctx->scale, sy1 = y1 * ctx->scale;
    float sw = width * ctx->scale;

    if (sw <= 1.5f) {
        SDL_RenderDrawLineF(ctx->renderer, sx0, sy0, sx1, sy1);
    } else {
        float dx = sx1 - sx0, dy = sy1 - sy0;
        float len = sqrtf(dx * dx + dy * dy);
        if (len < 0.001f)
            return;

        float px = -dy / len, py = dx / len;

        int thickness = (int) (sw + 0.5f);
        for (int i = -thickness / 2; i <= thickness / 2; i++) {
            float offset = (float) i;
            SDL_RenderDrawLineF(ctx->renderer, sx0 + px * offset,
                                sy0 + py * offset, sx1 + px * offset,
                                sy1 + py * offset);
        }
    }
}

static void sdl2_draw_circle(float cx,
                             float cy,
                             float radius,
                             uint32_t fill_color,
                             uint32_t stroke_color,
                             float stroke_width,
                             void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;

    float scx = cx * ctx->scale;
    float scy = cy * ctx->scale;
    float sr = radius * ctx->scale;
    float sw = stroke_width * ctx->scale;

    if (fill_color != 0) {
        set_color(ctx->renderer, fill_color);

        /* Rounding the radius can put the outer rows past it (sr = 2.6): clamp,
         * so the square root is never of a negative number and the NaN never
         * converted to int
         */
        int ir = (int) (sr + 0.5f);
        for (int y = -ir; y <= ir; y++) {
            float fy = (float) y;
            float half_width = sqrtf(fmaxf(0.f, sr * sr - fy * fy));
            int x_start = (int) (scx - half_width);
            int x_end = (int) (scx + half_width);
            SDL_RenderDrawLine(ctx->renderer, x_start, (int) scy + y, x_end,
                               (int) scy + y);
        }
    }

    if (stroke_color != 0 && sw > 0.f) {
        set_color(ctx->renderer, stroke_color);

        int segments = IUI_CIRCLE_SEGMENTS(sr);

        float angle_step = (float) IUI_PORT_PI * 2.f / (float) segments;
        float prev_x = scx + sr;
        float prev_y = scy;

        for (int i = 1; i <= segments; i++) {
            float angle = angle_step * (float) i;
            float curr_x = scx + cosf(angle) * sr;
            float curr_y = scy + sinf(angle) * sr;

            if (sw <= 1.5f) {
                SDL_RenderDrawLineF(ctx->renderer, prev_x, prev_y, curr_x,
                                    curr_y);
            } else {
                int thickness = (int) (sw + 0.5f);
                float dx = curr_x - prev_x;
                float dy = curr_y - prev_y;
                float len = sqrtf(dx * dx + dy * dy);
                if (len > 0.001f) {
                    float px = -dy / len;
                    float py = dx / len;
                    for (int j = -thickness / 2; j <= thickness / 2; j++) {
                        float offset = (float) j;
                        SDL_RenderDrawLineF(ctx->renderer, prev_x + px * offset,
                                            prev_y + py * offset,
                                            curr_x + px * offset,
                                            curr_y + py * offset);
                    }
                }
            }
            prev_x = curr_x;
            prev_y = curr_y;
        }
    }
}

static void sdl2_draw_arc(float cx,
                          float cy,
                          float radius,
                          float start_angle,
                          float end_angle,
                          float width,
                          uint32_t srgb_color,
                          void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    set_color(ctx->renderer, srgb_color);

    float scx = cx * ctx->scale, scy = cy * ctx->scale;
    float sr = radius * ctx->scale;
    float sw = width * ctx->scale;

    if (!isfinite(start_angle) || !isfinite(end_angle))
        return;

    /* Full turn or more draws a whole ring. Reduce the start angle so huge
     * values cannot collapse the per-segment steps to zero.
     */
    const float two_pi = (float) IUI_PORT_PI * 2.f;
    float arc_angle = end_angle - start_angle;
    start_angle = fmodf(start_angle, two_pi);
    if (arc_angle >= two_pi) {
        arc_angle = two_pi;
    } else {
        arc_angle = fmodf(end_angle, two_pi) - start_angle;
        /* Both operands lie in (-2*PI, 2*PI): the difference can need two
         * corrections to land in [0, 2*PI).
         */
        if (arc_angle < 0)
            arc_angle += two_pi;
        if (arc_angle < 0)
            arc_angle += two_pi;
    }

    int segments = IUI_ARC_SEGMENTS(sr, arc_angle);

    float angle_step = arc_angle / (float) segments;
    float prev_x = scx + cosf(start_angle) * sr;
    float prev_y = scy + sinf(start_angle) * sr;

    for (int i = 1; i <= segments; i++) {
        float angle = start_angle + angle_step * (float) i;
        float curr_x = scx + cosf(angle) * sr;
        float curr_y = scy + sinf(angle) * sr;

        if (sw <= 1.5f) {
            SDL_RenderDrawLineF(ctx->renderer, prev_x, prev_y, curr_x, curr_y);
        } else {
            int thickness = (int) (sw + 0.5f);
            float dx = curr_x - prev_x;
            float dy = curr_y - prev_y;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > 0.001f) {
                float px = -dy / len;
                float py = dx / len;
                for (int j = -thickness / 2; j <= thickness / 2; j++) {
                    float offset = (float) j;
                    SDL_RenderDrawLineF(ctx->renderer, prev_x + px * offset,
                                        prev_y + py * offset,
                                        curr_x + px * offset,
                                        curr_y + py * offset);
                }
            }
        }
        prev_x = curr_x;
        prev_y = curr_y;
    }
}

/* Vector Font Callbacks (iui_vector_t implementation)
 *
 * Uses shared path state and Bezier tessellation from port-sw.h. Path points
 * are stored in physical (scaled) coordinates for direct rendering to
 * SDL_Renderer without per-point scaling overhead.
 */

static void sdl2_path_move(float x, float y, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    iui_path_move_to_scaled(&ctx->path, x, y, ctx->scale);
}

static void sdl2_path_line(float x, float y, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    iui_path_line_to_scaled(&ctx->path, x, y, ctx->scale);
}

static void sdl2_path_curve(float x1,
                            float y1,
                            float x2,
                            float y2,
                            float x3,
                            float y3,
                            void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    iui_path_curve_to_scaled(&ctx->path, x1, y1, x2, y2, x3, y3, ctx->scale);
}

/* Geometry rendering macros and helpers for antialiased strokes.
 *
 * Design notes:
 * - Primary use case is vector font rendering where Bezier curves are
 *   tessellated into dense polylines. The high point density means adjacent
 *   segments are nearly collinear, so explicit miter/bevel joins are not
 *   needed (round caps at endpoints suffice).
 * - For general-purpose polyline rendering with sharp corners, per-vertex
 *   round joins would be needed to avoid gaps.
 */
#define TWO_PI 6.2831853f
#define AA_FRINGE 0.5f /* Antialiasing fringe width in pixels */

/* Batched geometry limits: 8 vertices + 18 indices per segment */
#define STROKE_MAX_VERTS 2040   /* 255 segments × 8 */
#define STROKE_MAX_INDICES 4590 /* 255 segments × 18 */

/* Create SDL_Vertex with position and color (tex coords unused) */
#define VERT(px, py, c) ((SDL_Vertex) {{(px), (py)}, (c), {0, 0}})

/* Extract SDL_Color from packed ARGB uint32_t */
#define COLOR_FROM_U32(c)   \
    ((SDL_Color) {          \
        ((c) >> 16) & 0xFF, \
        ((c) >> 8) & 0xFF,  \
        (c) & 0xFF,         \
        ((c) >> 24) & 0xFF, \
    })

/* Emit a triangle (3 indices) */
#define TRI(arr, i, a, b, c) \
    do {                     \
        (arr)[(i)++] = (a);  \
        (arr)[(i)++] = (b);  \
        (arr)[(i)++] = (c);  \
    } while (0)

/* Emit a quad as 2 triangles (6 indices): vertices in CCW order */
#define QUAD(arr, i, a, b, c, d)  \
    do {                          \
        TRI((arr), (i), a, b, c); \
        TRI((arr), (i), c, d, a); \
    } while (0)

/* Clamp adaptive segment count for circles/caps (MSVC-compatible) */
static inline int clamp_segs(float radius, int lo, int hi)
{
    int s = (int) (radius * 2.5f);
    return (s < lo) ? lo : ((s > hi) ? hi : s);
}

/* Draw antialiased round cap at endpoint using geometry triangles. Uses a
 * center vertex + inner ring (solid) + outer ring (transparent fringe).
 */
static void draw_aa_cap(SDL_Renderer *r,
                        float cx,
                        float cy,
                        float radius,
                        SDL_Color solid,
                        SDL_Color trans)
{
    if (radius < AA_FRINGE)
        return;

    int segs = clamp_segs(radius, 8, 24);

    /* Vertex layout: center(1) + inner_ring(segs) + outer_ring(segs) */
    SDL_Vertex v[49]; /* 1 + 24 + 24 max */
    int idx[216];     /* 24 * 9 max */
    int ii = 0;

    float r_inner = radius - AA_FRINGE, r_outer = radius + AA_FRINGE;
    if (r_inner < 0.f)
        r_inner = 0.f;

    float step = TWO_PI / (float) segs;

    v[0] = VERT(cx, cy, solid);

    for (int i = 0; i < segs; i++) {
        float a = (float) i * step;
        float cs = cosf(a), sn = sinf(a);
        int next = (i + 1) % segs;

        v[1 + i] = VERT(cx + cs * r_inner, cy + sn * r_inner, solid);
        v[1 + segs + i] = VERT(cx + cs * r_outer, cy + sn * r_outer, trans);

        /* Core fan triangle + fringe quad */
        TRI(idx, ii, 0, 1 + i, 1 + next);
        QUAD(idx, ii, 1 + i, 1 + segs + i, 1 + segs + next, 1 + next);
    }

    SDL_RenderGeometry(r, NULL, v, 1 + 2 * segs, idx, ii);
}

static void sdl2_path_stroke(float width, uint32_t color, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    int n = ctx->path.count;

    if (n < 2) {
        iui_path_reset(&ctx->path);
        return;
    }

    SDL_Color solid = COLOR_FROM_U32(color);
    SDL_Color trans = solid;
    trans.a = 0;

    float stroke_w = width * ctx->scale;
    if (stroke_w < 1.0f)
        stroke_w = 1.0f;

    float r_total = stroke_w * 0.5f;
    float r_inner = r_total - AA_FRINGE, r_outer = r_total + AA_FRINGE;
    if (r_inner < 0.f)
        r_inner = 0.f;

    /* Batched geometry: 8 vertices and 18 indices per segment. Max 255 segments
     * per batch → 2040 verts, 4590 indices.
     */
    SDL_Vertex verts[STROKE_MAX_VERTS];
    int indices[STROKE_MAX_INDICES];
    int vi = 0, ii = 0;

    /* Track actual rendered endpoints for caps (skip degenerate segments) */
    float cap_start_x = 0, cap_start_y = 0;
    float cap_end_x = 0, cap_end_y = 0;
    int has_start_cap = 0;

    for (int i = 0; i < n - 1; i++) {
        /* Flush if buffer would overflow (8 verts + 18 indices per seg) */
        if (vi + 8 > STROKE_MAX_VERTS || ii + 18 > STROKE_MAX_INDICES) {
            SDL_RenderGeometry(ctx->renderer, NULL, verts, vi, indices, ii);
            vi = 0;
            ii = 0;
        }

        float x0 = ctx->path.points_x[i], y0 = ctx->path.points_y[i];
        float x1 = ctx->path.points_x[i + 1], y1 = ctx->path.points_y[i + 1];

        float dx = x1 - x0, dy = y1 - y0;
        float len = sqrtf(dx * dx + dy * dy);

        if (len < 0.001f)
            continue;

        /* Track first rendered segment's start for start cap */
        if (!has_start_cap) {
            cap_start_x = x0;
            cap_start_y = y0;
            has_start_cap = 1;
        }
        /* Always update end cap to last rendered segment's end */
        cap_end_x = x1;
        cap_end_y = y1;

        /* Perpendicular unit vector scaled by radii */
        float nx = -dy / len, ny = dx / len;
        float in_x = nx * r_inner, in_y = ny * r_inner;
        float out_x = nx * r_outer, out_y = ny * r_outer;

        int b = vi; /* Base vertex index for this segment */

        /* 8 vertices: outer/inner on left(+) and right(-) sides at both ends */
        verts[vi++] = VERT(x0 + out_x, y0 + out_y, trans); /* 0: start outer+ */
        verts[vi++] = VERT(x0 + in_x, y0 + in_y, solid);   /* 1: start inner+ */
        verts[vi++] = VERT(x1 + in_x, y1 + in_y, solid);   /* 2: end inner+ */
        verts[vi++] = VERT(x1 + out_x, y1 + out_y, trans); /* 3: end outer+ */
        verts[vi++] = VERT(x0 - in_x, y0 - in_y, solid);   /* 4: start inner- */
        verts[vi++] = VERT(x0 - out_x, y0 - out_y, trans); /* 5: start outer- */
        verts[vi++] = VERT(x1 - in_x, y1 - in_y, solid);   /* 6: end inner- */
        verts[vi++] = VERT(x1 - out_x, y1 - out_y, trans); /* 7: end outer- */

        /* 3 quads: left fringe, solid core, right fringe */
        QUAD(indices, ii, b + 0, b + 1, b + 2, b + 3); /* left fringe */
        QUAD(indices, ii, b + 1, b + 4, b + 6, b + 2); /* core */
        QUAD(indices, ii, b + 4, b + 5, b + 7, b + 6); /* right fringe */
    }

    /* Single batched draw call for all segments */
    if (vi > 0)
        SDL_RenderGeometry(ctx->renderer, NULL, verts, vi, indices, ii);

    /* Round caps at actual rendered endpoints only */
    if (has_start_cap) {
        draw_aa_cap(ctx->renderer, cap_start_x, cap_start_y, r_total, solid,
                    trans);
        draw_aa_cap(ctx->renderer, cap_end_x, cap_end_y, r_total, solid, trans);
    }

    iui_path_reset(&ctx->path);
}

#undef TWO_PI
#undef AA_FRINGE
#undef STROKE_MAX_VERTS
#undef STROKE_MAX_INDICES
#undef VERT
#undef COLOR_FROM_U32
#undef TRI
#undef QUAD

/* Port Interface Implementation (iui_port_t) */

static iui_port_ctx *sdl2_init(int width, int height, const char *title)
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return NULL;
    }

    SDL_Window *window = SDL_CreateWindow(
        title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
        SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return NULL;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return NULL;
    }

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_StartTextInput();

    iui_port_ctx *ctx = (iui_port_ctx *) calloc(1, sizeof(iui_port_ctx));
    if (!ctx) {
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return NULL;
    }

    ctx->window = window;
    ctx->renderer = renderer;
    ctx->running = true;
    ctx->exit_requested = false;
    ctx->last_frame_ticks = SDL_GetPerformanceCounter();

    return ctx;
}

static void sdl2_shutdown(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    SDL_StopTextInput();
    if (ctx->renderer)
        SDL_DestroyRenderer(ctx->renderer);
    if (ctx->window)
        SDL_DestroyWindow(ctx->window);
    SDL_Quit();
    free(ctx);
}

/* HiDPI scale factor: physical over logical width, 1:1 if the sizes are
 * unavailable. It changes when the window moves to a display with another pixel
 * ratio.
 */
static void sdl2_update_scale(iui_port_ctx *ctx)
{
    ctx->scale = 1.f;
    int window_w, render_w;
    SDL_GetWindowSize(ctx->window, &window_w, NULL);
    if (window_w > 0 &&
        SDL_GetRendererOutputSize(ctx->renderer, &render_w, NULL) == 0 &&
        render_w > 0)
        ctx->scale = (float) render_w / (float) window_w;
}

static void sdl2_configure(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    sdl2_update_scale(ctx);

    /* Initialize renderer callbacks with port context as user data */
    ctx->render_ops.draw_box = sdl2_draw_box;
    ctx->render_ops.draw_text = NULL;  /* Use vector font */
    ctx->render_ops.text_width = NULL; /* Use vector font */
    ctx->render_ops.set_clip_rect = sdl2_set_clip_rect;
    ctx->render_ops.draw_line = sdl2_draw_line;
    ctx->render_ops.draw_circle = sdl2_draw_circle;
    ctx->render_ops.draw_arc = sdl2_draw_arc;
    ctx->render_ops.user = ctx;

    /* Initialize vector callbacks */
    ctx->vector_ops.path_move = sdl2_path_move;
    ctx->vector_ops.path_line = sdl2_path_line;
    ctx->vector_ops.path_curve = sdl2_path_curve;
    ctx->vector_ops.path_stroke = sdl2_path_stroke;
}

static bool sdl2_poll_events(iui_port_ctx *ctx)
{
    if (!ctx)
        return false;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            iui_port_request_exit(&ctx->running, &ctx->exit_requested);
            break;

        case SDL_WINDOWEVENT:
            /* Another display can have another pixel ratio */
            switch (event.window.event) {
            case SDL_WINDOWEVENT_SIZE_CHANGED:
#if SDL_VERSION_ATLEAST(2, 0, 18)
            case SDL_WINDOWEVENT_DISPLAY_CHANGED:
#endif
                sdl2_update_scale(ctx);
                break;
            default:
                break;
            }
            break;

        case SDL_MOUSEMOTION:
            ctx->queued_input.mouse_x = (float) event.motion.x;
            ctx->queued_input.mouse_y = (float) event.motion.y;
            break;

        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
            bool down = event.type == SDL_MOUSEBUTTONDOWN;
            float x = (float) event.button.x, y = (float) event.button.y;
            /* Preserve click position on quick clicks (down+up same frame) */
            if (down || ctx->queued_input.mouse_pressed == 0) {
                ctx->queued_input.mouse_x = x;
                ctx->queued_input.mouse_y = y;
            }
            uint8_t button = 0;
            if (event.button.button == SDL_BUTTON_LEFT)
                button = IUI_MOUSE_LEFT;
            else if (event.button.button == SDL_BUTTON_RIGHT)
                button = IUI_MOUSE_RIGHT;
            else if (event.button.button == SDL_BUTTON_MIDDLE)
                button = IUI_MOUSE_MIDDLE;
            iui_port_queue_button_after(&ctx->queued_input, &ctx->keys, button,
                                        down, x, y);
            break;
        }

        case SDL_KEYDOWN: {
            SDL_Keycode key = event.key.keysym.sym;
            iui_key_code_t code = IUI_KEY_NONE;
            if (key == SDLK_BACKSPACE) {
                code = IUI_KEY_BACKSPACE;
            } else if (key == SDLK_DELETE) {
                code = IUI_KEY_DELETE;
            } else if (key == SDLK_LEFT) {
                code = IUI_KEY_LEFT;
            } else if (key == SDLK_RIGHT) {
                code = IUI_KEY_RIGHT;
            } else if (key == SDLK_HOME) {
                code = IUI_KEY_HOME;
            } else if (key == SDLK_END) {
                code = IUI_KEY_END;
            } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                code = IUI_KEY_ENTER;
            } else if (key == SDLK_TAB) {
                code = IUI_KEY_TAB;
            } else if (key == SDLK_ESCAPE) {
                code = IUI_KEY_ESCAPE;
            } else if (key == SDLK_UP) {
                code = IUI_KEY_UP;
            } else if (key == SDLK_DOWN) {
                code = IUI_KEY_DOWN;
            }
            if (code == IUI_KEY_NONE)
                break;

            uint8_t modifiers = 0;
            Uint16 mod = event.key.keysym.mod;
            if (mod & KMOD_CTRL)
                modifiers |= IUI_MOD_CTRL;
            if (mod & KMOD_SHIFT)
                modifiers |= IUI_MOD_SHIFT;
            if (mod & KMOD_ALT)
                modifiers |= IUI_MOD_ALT;
            iui_port_key_queue_push(&ctx->keys, code, modifiers, 0);
            break;
        }

        case SDL_TEXTINPUT:
            if (event.text.text[0] != '\0') {
                /* Queue every code point, decoded with SDL's converter. "UCS-4"
                 * is big-endian by definition, so swap it to host order.
                 */
                const char *text = event.text.text;
                Uint32 *ucs4 = (Uint32 *) SDL_iconv_string(
                    "UCS-4", "UTF-8", text, SDL_strlen(text) + 1);
                if (ucs4) {
                    for (size_t i = 0; ucs4[i] != 0; i++)
                        iui_port_key_queue_push(&ctx->keys, IUI_KEY_NONE, 0,
                                                SDL_SwapBE32(ucs4[i]));
                    SDL_free(ucs4);
                }
            }
            break;

        case SDL_MOUSEWHEEL:
            /* Accumulate scroll deltas */
            ctx->queued_input.scroll_x += (float) event.wheel.x * 20.f;
            ctx->queued_input.scroll_y += (float) event.wheel.y * -20.f;
            break;
        }
    }

    /* This frame's events, with one key or code point, oldest first */
    iui_port_take_frame_input(&ctx->frame_input, &ctx->queued_input,
                              &ctx->keys);

    /* Update delta time */
    Uint64 now = SDL_GetPerformanceCounter();
    ctx->delta_time = (float) (now - ctx->last_frame_ticks) /
                      (float) SDL_GetPerformanceFrequency();
    ctx->last_frame_ticks = now;

    /* Cap delta time to prevent jumps (debugger breakpoints) */
    if (ctx->delta_time > 0.1f)
        ctx->delta_time = 0.016f;

    return ctx->running;
}

static bool sdl2_should_exit(iui_port_ctx *ctx)
{
    return ctx ? ctx->exit_requested : true;
}

static void sdl2_request_exit(iui_port_ctx *ctx)
{
    if (ctx)
        iui_port_request_exit(&ctx->running, &ctx->exit_requested);
}

static void sdl2_get_input(iui_port_ctx *ctx, iui_port_input *input)
{
    if (!ctx || !input)
        return;
    *input = ctx->frame_input;
}

static void sdl2_begin_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    /* Clear with dark background */
    SDL_SetRenderDrawColor(ctx->renderer, 40, 44, 52, 255);
    SDL_RenderClear(ctx->renderer);
}

static void sdl2_end_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;
    SDL_RenderPresent(ctx->renderer);
}

static iui_renderer_t sdl2_get_renderer_callbacks(iui_port_ctx *ctx)
{
    if (!ctx) {
        iui_renderer_t empty = {0};
        return empty;
    }
    return ctx->render_ops;
}

static const iui_vector_t *sdl2_get_vector_callbacks(iui_port_ctx *ctx)
{
    if (!ctx)
        return NULL;
    return &ctx->vector_ops;
}

static float sdl2_get_delta_time(iui_port_ctx *ctx)
{
    return ctx ? ctx->delta_time : 0.016f;
}

static void sdl2_get_window_size(iui_port_ctx *ctx, int *width, int *height)
{
    if (!ctx)
        return;
    SDL_GetWindowSize(ctx->window, width, height);
}

/* Global Backend Instance */
const iui_port_t g_iui_port = {
    .init = sdl2_init,
    .shutdown = sdl2_shutdown,
    .configure = sdl2_configure,
    .poll_events = sdl2_poll_events,
    .should_exit = sdl2_should_exit,
    .request_exit = sdl2_request_exit,
    .get_input = sdl2_get_input,
    .begin_frame = sdl2_begin_frame,
    .end_frame = sdl2_end_frame,
    .get_renderer_callbacks = sdl2_get_renderer_callbacks,
    .get_vector_callbacks = sdl2_get_vector_callbacks,
    .get_delta_time = sdl2_get_delta_time,
    .get_window_size = sdl2_get_window_size,
};
