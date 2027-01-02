/*
 * Headless Backend Implementation
 *
 * This file implements the iui_port_t interface without any display output.
 * Useful for:
 *   - Automated testing (CI/CD pipelines)
 *   - Sanitizer runs (ASan, UBSan, MSan)
 *   - Benchmarking without GPU overhead
 *   - Headless servers
 *   - Visual regression testing (screenshot comparison)
 *
 * Features:
 *   - Software rasterizer for draw_box, draw_line, draw_circle, draw_arc
 *   - Framebuffer capture for screenshot export
 *   - Statistics tracking for performance analysis
 *   - Shared memory mode for external tool control (HEAD3)
 *
 * Build: No external dependencies required
 */

/* Enable POSIX features (clock_gettime, ftruncate, struct timespec) */
#define _POSIX_C_SOURCE 200809L
#if defined(__APPLE__)
/* macOS may hide mkstemp() and other non-base symbols under strict POSIX */
#define _DARWIN_C_SOURCE
#endif

#include "headless.h"
#include <iui_config.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "headless-shm.h"
#include "port-sw.h"
#include "port.h"

/* Platform-specific includes for shared memory */
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <stdint.h>
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Framebuffer rendering configuration */
#define HEADLESS_ENABLE_FRAMEBUFFER 1

/* Pixel format of a port made by g_iui_port.init(): ARGB32 unless the build
 * asks for RGB565 (Kconfig PORT_SW_RGB565, or -DPORT_SW_RGB565)
 */
#if defined(CONFIG_PORT_SW_RGB565) || defined(PORT_SW_RGB565)
#define IUI_HEADLESS_DEFAULT_FORMAT IUI_PIXEL_RGB565
#else
#define IUI_HEADLESS_DEFAULT_FORMAT IUI_PIXEL_ARGB8888
#endif

/* Headless port context - state for testing and framebuffer rendering. */
struct iui_port_ctx {
    int width, height;

    /* Timing (fixed for deterministic testing) */
    float delta_time;

    /* Exit state */
    bool running;
    bool exit_requested;

    /* Frame counter for automated testing */
    unsigned long frame_count;
    unsigned long max_frames; /* 0 = unlimited */

    /* Simulated input for testing */
    iui_port_input queued_input;
    iui_port_input pending_input; /* Set by test harness */
    iui_port_key_queue keys;      /* SHM keys and text not handed out yet */

    /* Callbacks (stored for get_renderer_callbacks) */
    iui_renderer_t render_ops;
    iui_vector_t vector_ops;


#if HEADLESS_ENABLE_FRAMEBUFFER
    /* Framebuffer for software rendering (ARGB32) */
    uint32_t *framebuffer;

    /* Rasterizer context (shared with port-sw.h) */
    iui_raster_ctx_t raster;

    /* Vector path state (shared with port-sw.h) */
    iui_path_state_t path;
#endif

    /* Statistics tracking */
    struct {
        uint32_t draw_box_calls;
        uint32_t draw_line_calls;
        uint32_t draw_circle_calls;
        uint32_t draw_arc_calls;
        uint32_t set_clip_calls;
        uint32_t path_stroke_calls;
        uint64_t total_pixels_drawn;
    } stats;

    /* Shared memory state (HEAD3) */
    struct {
        bool enabled;
        char name[64]; /* SHM name (e.g., "/libiui_shm") */
        void *base;    /* Mapped memory base pointer */
        size_t size;   /* Total mapped size */
#ifdef _WIN32
        HANDLE mapping;
#else
        int fd;
#endif
        uint32_t last_cmd_seq; /* Last processed command sequence */
        /* Directory screenshots requested through SHM are saved in, empty when
         * that command is refused
         */
        char screenshot_dir[256];
    } shm;
};

/* Renderer Callbacks */

static void headless_draw_box(iui_rect_t rect,
                              float radius,
                              uint32_t srgb_color,
                              void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    ctx->stats.draw_box_calls++;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx->framebuffer)
        iui_raster_rounded_rect(&ctx->raster, rect.x, rect.y, rect.width,
                                rect.height, radius, srgb_color);
#else
    (void) rect;
    (void) radius;
    (void) srgb_color;
#endif
}

static void headless_set_clip_rect(uint16_t min_x,
                                   uint16_t min_y,
                                   uint16_t max_x,
                                   uint16_t max_y,
                                   void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    ctx->stats.set_clip_calls++;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (min_x == 0 && min_y == 0 && max_x == UINT16_MAX &&
        max_y == UINT16_MAX) {
        iui_raster_reset_clip(&ctx->raster);
    } else {
        iui_raster_set_clip(&ctx->raster, min_x, min_y, max_x, max_y);
    }
#else
    (void) min_x;
    (void) min_y;
    (void) max_x;
    (void) max_y;
#endif
}

static void headless_draw_line(float x0,
                               float y0,
                               float x1,
                               float y1,
                               float width,
                               uint32_t srgb_color,
                               void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    ctx->stats.draw_line_calls++;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx->framebuffer)
        iui_raster_line(&ctx->raster, x0, y0, x1, y1, width, srgb_color);
#else
    (void) x0;
    (void) y0;
    (void) x1;
    (void) y1;
    (void) width;
    (void) srgb_color;
#endif
}

static void headless_draw_circle(float cx,
                                 float cy,
                                 float radius,
                                 uint32_t fill_color,
                                 uint32_t stroke_color,
                                 float stroke_width,
                                 void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    ctx->stats.draw_circle_calls++;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx->framebuffer) {
        if (fill_color != 0)
            iui_raster_circle_fill(&ctx->raster, cx, cy, radius, fill_color);
        if (stroke_color != 0 && stroke_width > 0.f)
            iui_raster_circle_stroke(&ctx->raster, cx, cy, radius, stroke_width,
                                     stroke_color);
    }
#else
    (void) cx;
    (void) cy;
    (void) radius;
    (void) fill_color;
    (void) stroke_color;
    (void) stroke_width;
#endif
}

static void headless_draw_arc(float cx,
                              float cy,
                              float radius,
                              float start_angle,
                              float end_angle,
                              float width,
                              uint32_t srgb_color,
                              void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    ctx->stats.draw_arc_calls++;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx->framebuffer)
        iui_raster_arc(&ctx->raster, cx, cy, radius, start_angle, end_angle,
                       width, srgb_color);
#else
    (void) cx;
    (void) cy;
    (void) radius;
    (void) start_angle;
    (void) end_angle;
    (void) width;
    (void) srgb_color;
#endif
}

/* Vector Font Callbacks */

static bool headless_path_overflowed(void *user)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    return iui_path_take_overflow(&((iui_port_ctx *) user)->path);
#else
    (void) user;
    return false;
#endif
}

static void headless_path_move(float x, float y, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
#if HEADLESS_ENABLE_FRAMEBUFFER
    iui_path_move_to(&ctx->path, x, y);
#else
    (void) ctx;
    (void) x;
    (void) y;
#endif
}

static void headless_path_line(float x, float y, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
#if HEADLESS_ENABLE_FRAMEBUFFER
    iui_path_line_to(&ctx->path, x, y);
#else
    (void) ctx;
    (void) x;
    (void) y;
#endif
}

static void headless_path_curve(float x1,
                                float y1,
                                float x2,
                                float y2,
                                float x3,
                                float y3,
                                void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
#if HEADLESS_ENABLE_FRAMEBUFFER
    iui_path_curve_to(&ctx->path, x1, y1, x2, y2, x3, y3);
#else
    (void) ctx;
    (void) x1;
    (void) y1;
    (void) x2;
    (void) y2;
    (void) x3;
    (void) y3;
#endif
}

static void headless_path_stroke(float width, uint32_t color, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;
    ctx->stats.path_stroke_calls++;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx->framebuffer || ctx->path.count < 2) {
        iui_path_reset(&ctx->path);
        return;
    }

    /* Stroke the path with round caps and anti-aliased edges */
    iui_raster_path_stroke(&ctx->raster, &ctx->path, width, color);
    iui_path_reset(&ctx->path);
#else
    (void) width;
    (void) color;
#endif
}

static void headless_path_fill(uint32_t color, void *user)
{
    iui_port_ctx *ctx = (iui_port_ctx *) user;

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx->framebuffer)
        iui_raster_path_fill(&ctx->raster, &ctx->path, color);
    iui_path_reset(&ctx->path);
#else
    (void) ctx;
    (void) color;
#endif
}

/* Port Interface Implementation (iui_port_t) */

/* Create a port whose framebuffer has pixels of @a format and rows @a
 * stride_bytes apart (0: packed)
 */
static iui_port_ctx *headless_create(int width,
                                     int height,
                                     size_t stride_bytes,
                                     iui_pixel_format_t format)
{
    iui_port_ctx *ctx = (iui_port_ctx *) calloc(1, sizeof(iui_port_ctx));
    if (!ctx)
        return NULL;

    ctx->width = width > 0 ? width : 800;
    ctx->height = height > 0 ? height : 600;
    ctx->running = true;
    ctx->exit_requested = false;
    ctx->frame_count = 0;
    ctx->max_frames = 0;                 /* Unlimited by default */
    ctx->delta_time = IUI_PORT_FRAME_DT; /* Fixed ~60fps */

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (format != IUI_PIXEL_ARGB8888 && format != IUI_PIXEL_RGB565) {
        free(ctx);
        return NULL;
    }
    if (stride_bytes == 0)
        stride_bytes = (size_t) ctx->width * iui_pixel_bytes(format);
    if (!iui_raster_layout_valid_format(ctx->width, ctx->height, stride_bytes,
                                        format)) {
        free(ctx);
        return NULL;
    }
    ctx->framebuffer = (uint32_t *) calloc(
        1, iui_raster_buffer_bytes(ctx->height, stride_bytes));
    if (!ctx->framebuffer ||
        !iui_raster_setup_format(&ctx->raster, ctx->framebuffer, ctx->width,
                                 ctx->height, stride_bytes, format)) {
        free(ctx->framebuffer);
        free(ctx);
        return NULL;
    }

    /* Initialize path state */
    iui_path_init(&ctx->path);
#else
    (void) stride_bytes;
    (void) format;
#endif

    return ctx;
}

static iui_port_ctx *headless_init(int width, int height, const char *title)
{
    (void) title;
    return headless_create(width, height, 0, IUI_HEADLESS_DEFAULT_FORMAT);
}

static void headless_shutdown(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    iui_headless_disable_shm(ctx);

#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx->framebuffer) {
        free(ctx->framebuffer);
        ctx->framebuffer = NULL;
    }
#endif

    free(ctx);
}

static void headless_configure(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

    /* Initialize renderer callbacks with port context as user data */
    ctx->render_ops.draw_box = headless_draw_box;
    ctx->render_ops.draw_text = NULL;
    ctx->render_ops.text_width = NULL;
    ctx->render_ops.set_clip_rect = headless_set_clip_rect;
    ctx->render_ops.draw_line = headless_draw_line;
    ctx->render_ops.draw_circle = headless_draw_circle;
    ctx->render_ops.draw_arc = headless_draw_arc;
    ctx->render_ops.user = ctx;

    /* Initialize vector callbacks */
    ctx->vector_ops.path_move = headless_path_move;
    ctx->vector_ops.path_line = headless_path_line;
    ctx->vector_ops.path_curve = headless_path_curve;
    ctx->vector_ops.path_stroke = headless_path_stroke;
    ctx->vector_ops.path_fill = headless_path_fill;
    ctx->vector_ops.path_overflowed = headless_path_overflowed;
}

static bool headless_poll_events(iui_port_ctx *ctx)
{
    if (!ctx)
        return false;

    /* One SHM key or code point per frame, oldest first */
    iui_port_take_frame_input(&ctx->queued_input, &ctx->pending_input,
                              &ctx->keys);

    /* Update delta time.
     *
     * Note: clock() measures CPU time, not wall time. For headless testing, a
     * fixed frame time ensures consistent, deterministic behavior regardless of
     * actual elapsed time. This matches expected 60fps.
     */
    ctx->delta_time =
        IUI_PORT_FRAME_DT; /* Fixed ~60fps for deterministic testing */

    /* Increment frame counter */
    ctx->frame_count++;

    /* Auto-exit if max_frames is set */
    if (ctx->max_frames > 0 && ctx->frame_count >= ctx->max_frames)
        iui_port_request_exit(&ctx->running, &ctx->exit_requested);

    /* Process shared memory events and commands if SHM mode is enabled */
    if (ctx->shm.enabled) {
        iui_headless_process_shm_events(ctx);
        iui_headless_process_shm_commands(ctx);
    }

    return ctx->running;
}

static bool headless_should_exit(iui_port_ctx *ctx)
{
    return ctx ? ctx->exit_requested : true;
}

static void headless_request_exit(iui_port_ctx *ctx)
{
    if (ctx)
        iui_port_request_exit(&ctx->running, &ctx->exit_requested);
}

static void headless_get_input(iui_port_ctx *ctx, iui_port_input *input)
{
    if (!ctx || !input)
        return;
    *input = ctx->queued_input;
}

static void headless_begin_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

#if HEADLESS_ENABLE_FRAMEBUFFER
    /* Clear framebuffer with dark background */
    if (ctx->framebuffer) {
        uint32_t bg_color = iui_make_color(40, 44, 52, 255);
        iui_raster_clear(&ctx->raster, bg_color);
    }

    /* Reset clip to full framebuffer */
    iui_raster_reset_clip(&ctx->raster);
#endif
}

/* Get current timestamp in nanoseconds */
static uint64_t get_timestamp_ns(void)
{
#ifdef _WIN32
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);

    /* Whole seconds and the remainder apart: ticks * 1e9 alone wraps after
     * about 30 minutes at a 10 MHz counter
     */
    uint64_t ticks = (uint64_t) count.QuadPart;
    uint64_t hz = (uint64_t) freq.QuadPart;
    return ticks / hz * 1000000000ULL + ticks % hz * 1000000000ULL / hz;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t) ts.tv_sec * 1000000000ULL + (uint64_t) ts.tv_nsec;
#endif
}

/* Update shared memory statistics. */
static void update_shm_stats(iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->shm.enabled || !ctx->shm.base)
        return;

    iui_shm_header_t *hdr = (iui_shm_header_t *) ctx->shm.base;
    hdr->running = ctx->running ? 1 : 0;
    hdr->frame_count = (uint32_t) ctx->frame_count;
    hdr->timestamp_ns = get_timestamp_ns();
    hdr->draw_box_calls = ctx->stats.draw_box_calls;
    hdr->draw_line_calls = ctx->stats.draw_line_calls;
    hdr->draw_circle_calls = ctx->stats.draw_circle_calls;
    hdr->draw_arc_calls = ctx->stats.draw_arc_calls;
    hdr->set_clip_calls = ctx->stats.set_clip_calls;
    hdr->path_stroke_calls = ctx->stats.path_stroke_calls;
    hdr->total_pixels_drawn = ctx->stats.total_pixels_drawn;
#else
    (void) ctx;
#endif
}

/* Copy framebuffer to shared memory. */
static void sync_shm_framebuffer(iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->shm.enabled || !ctx->shm.base || !ctx->framebuffer)
        return;

    /* Packed rows: the padding of a strided framebuffer is not published */
    uint32_t *shm_fb = iui_shm_get_framebuffer(ctx->shm.base);
    size_t row_bytes = (size_t) ctx->width * sizeof(uint32_t);
    for (int y = 0; y < ctx->height; y++) {
        if (ctx->raster.pixel_format == IUI_PIXEL_RGB565) {
            /* Published as ARGB32 whatever the framebuffer holds */
            uint32_t *out = shm_fb + (size_t) y * (size_t) ctx->width;
            for (int x = 0; x < ctx->width; x++)
                out[x] = iui_raster_get(&ctx->raster, x, y);
            continue;
        }
        memcpy((uint8_t *) shm_fb + (size_t) y * row_bytes,
               iui_raster_row(&ctx->raster, y), row_bytes);
    }
#else
    (void) ctx;
#endif
}

static void headless_end_frame(iui_port_ctx *ctx)
{
    if (!ctx)
        return;

#if HEADLESS_ENABLE_FRAMEBUFFER
    /* Update pixel count from rasterizer */
    ctx->stats.total_pixels_drawn = ctx->raster.pixels_drawn;
#endif

    /* Sync shared memory if SHM mode is enabled */
    if (ctx->shm.enabled) {
        update_shm_stats(ctx);
        sync_shm_framebuffer(ctx);
    }
}

static iui_renderer_t headless_get_renderer_callbacks(iui_port_ctx *ctx)
{
    if (!ctx) {
        iui_renderer_t empty = {0};
        return empty;
    }
    return ctx->render_ops;
}

static const iui_vector_t *headless_get_vector_callbacks(iui_port_ctx *ctx)
{
    if (!ctx)
        return NULL;
    return &ctx->vector_ops;
}

static float headless_get_delta_time(iui_port_ctx *ctx)
{
    return ctx ? ctx->delta_time : IUI_PORT_FRAME_DT;
}

static void headless_get_window_size(iui_port_ctx *ctx, int *width, int *height)
{
    if (!ctx)
        return;
    if (width)
        *width = ctx->width;
    if (height)
        *height = ctx->height;
}

/* Global Backend Instance */
const iui_port_t g_iui_port = {
    .init = headless_init,
    .shutdown = headless_shutdown,
    .configure = headless_configure,
    .poll_events = headless_poll_events,
    .should_exit = headless_should_exit,
    .request_exit = headless_request_exit,
    .get_input = headless_get_input,
    .begin_frame = headless_begin_frame,
    .end_frame = headless_end_frame,
    .get_renderer_callbacks = headless_get_renderer_callbacks,
    .get_vector_callbacks = headless_get_vector_callbacks,
    .get_delta_time = headless_get_delta_time,
    .get_window_size = headless_get_window_size,
};

/* Test Harness API - Additional functions for automated testing. These are not
 * part of the standard port interface.
 */

/* Set max frames before auto-exit (0 = unlimited) */
void iui_headless_set_max_frames(iui_port_ctx *ctx, unsigned long max_frames)
{
    if (ctx)
        ctx->max_frames = max_frames;
}

unsigned long iui_headless_get_frame_count(iui_port_ctx *ctx)
{
    return ctx ? ctx->frame_count : 0;
}

/* Inject full input state for next frame */
void iui_headless_inject_input(iui_port_ctx *ctx, const iui_port_input *input)
{
    if (!ctx || !input)
        return;
    ctx->pending_input = *input;
}

/* Inject left-click at position */
void iui_headless_inject_click(iui_port_ctx *ctx, float x, float y)
{
    if (!ctx)
        return;
    ctx->pending_input.mouse_x = x;
    ctx->pending_input.mouse_y = y;
    iui_port_queue_button_after(&ctx->pending_input, &ctx->keys, IUI_MOUSE_LEFT,
                                true, x, y);
    iui_port_queue_button(&ctx->pending_input, IUI_MOUSE_LEFT, false, x, y);
}

void iui_headless_inject_key(iui_port_ctx *ctx, int key)
{
    if (!ctx)
        return;
    ctx->pending_input.key = key;
}

void iui_headless_inject_text(iui_port_ctx *ctx, uint32_t codepoint)
{
    if (!ctx)
        return;
    ctx->pending_input.text = codepoint;
}

/* Returns NULL if framebuffer not enabled */
const uint32_t *iui_headless_get_framebuffer(iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    return ctx ? ctx->framebuffer : NULL;
#else
    (void) ctx;
    return NULL;
#endif
}

iui_port_ctx *iui_headless_init_stride(int width,
                                       int height,
                                       size_t stride_bytes)
{
    return headless_create(width, height, stride_bytes, IUI_PIXEL_ARGB8888);
}

iui_port_ctx *iui_headless_init_format(int width,
                                       int height,
                                       size_t stride_bytes,
                                       iui_pixel_format_t format)
{
    return headless_create(width, height, stride_bytes, format);
}

iui_pixel_format_t iui_headless_get_pixel_format(const iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (ctx && ctx->framebuffer)
        return ctx->raster.pixel_format;
#else
    (void) ctx;
#endif
    return IUI_PIXEL_ARGB8888;
}

/* Bytes between the starts of two framebuffer rows; 0 without a framebuffer */
size_t iui_headless_get_framebuffer_stride(const iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    return ctx && ctx->framebuffer ? ctx->raster.stride_bytes : 0;
#else
    (void) ctx;
    return 0;
#endif
}

/* Get framebuffer dimensions. */
void iui_headless_get_framebuffer_size(const iui_port_ctx *ctx,
                                       int *width,
                                       int *height)
{
    if (!ctx)
        return;
    if (width)
        *width = ctx->width;
    if (height)
        *height = ctx->height;
}

void iui_headless_get_stats(iui_port_ctx *ctx, iui_headless_stats_t *stats)
{
    if (!ctx || !stats)
        return;

    stats->draw_box_calls = ctx->stats.draw_box_calls;
    stats->draw_line_calls = ctx->stats.draw_line_calls;
    stats->draw_circle_calls = ctx->stats.draw_circle_calls;
    stats->draw_arc_calls = ctx->stats.draw_arc_calls;
    stats->set_clip_calls = ctx->stats.set_clip_calls;
    stats->path_stroke_calls = ctx->stats.path_stroke_calls;
    stats->total_pixels_drawn = ctx->stats.total_pixels_drawn;
    stats->frame_count = ctx->frame_count;
}

void iui_headless_reset_stats(iui_port_ctx *ctx)
{
    if (!ctx)
        return;
    memset(&ctx->stats, 0, sizeof(ctx->stats));
}

/* Minimal PNG encoder - fixed-Huffman DEFLATE with a 32 KiB LZ77 window */

/* CRC-32 table for PNG */
static void make_crc_table(uint32_t crc_table[256])
{
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++) {
            if (c & 1)
                c = 0xEDB88320 ^ (c >> 1);
            else
                c = c >> 1;
        }
        crc_table[n] = c;
    }
}

static uint32_t png_crc(const uint32_t crc_table[256],
                        const uint8_t *buf,
                        size_t len)
{
    uint32_t c = UINT32_MAX;
    for (size_t n = 0; n < len; n++)
        c = crc_table[(c ^ buf[n]) & 0xFF] ^ (c >> 8);
    return c ^ UINT32_MAX;
}

/* Adler-32 checksum for zlib */
static uint32_t adler32(const uint8_t *data, size_t len)
{
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < len; i++) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

/* Write big-endian 32-bit value */
static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (v >> 24) & 0xFF;
    p[1] = (v >> 16) & 0xFF;
    p[2] = (v >> 8) & 0xFF;
    p[3] = v & 0xFF;
}

/* Deflate encoder. The output depends only on the input bytes: one fixed
 * Huffman block, greedy matching over hash chains that are walked in a fixed
 * order to a fixed depth, no time, address or table-iteration dependence.
 */
#define DEFLATE_WINDOW 32768
#define DEFLATE_HASH_BITS 15
#define DEFLATE_MIN_MATCH 3
#define DEFLATE_MAX_MATCH 258
#define DEFLATE_MAX_CHAIN 64

/* Bytes a zlib stream of @n input bytes can take: a literal costs 9 bits at
 * most and a match never costs more per byte
 */
#define DEFLATE_BOUND(n) ((n) + (n) / 8 + 16)

typedef struct {
    uint8_t *buf;
    size_t pos;
    uint32_t bits;
    unsigned nbits;
} deflate_out;

/* Append the low @n bits of @v, least significant first */
static void deflate_bits(deflate_out *o, uint32_t v, unsigned n)
{
    o->bits |= v << o->nbits;
    o->nbits += n;
    while (o->nbits >= 8) {
        o->buf[o->pos++] = (uint8_t) o->bits;
        o->bits >>= 8;
        o->nbits -= 8;
    }
}

/* Append a Huffman code of @n bits, which is packed most significant first */
static void deflate_code(deflate_out *o, uint32_t code, unsigned n)
{
    uint32_t r = 0;
    for (unsigned i = 0; i < n; i++)
        r |= ((code >> i) & 1u) << (n - 1 - i);
    deflate_bits(o, r, n);
}

/* Fixed Huffman code of literal/length symbol @sym */
static void deflate_symbol(deflate_out *o, unsigned sym)
{
    if (sym < 144)
        deflate_code(o, 0x30 + sym, 8);
    else if (sym < 256)
        deflate_code(o, 0x190 + (sym - 144), 9);
    else if (sym < 280)
        deflate_code(o, sym - 256, 7);
    else
        deflate_code(o, 0xC0 + (sym - 280), 8);
}

static const uint16_t deflate_len_base[29] = {
    3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23,  27,
    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
};
static const uint8_t deflate_len_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
    2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
};
static const uint16_t deflate_dist_base[30] = {
    1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
    33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
    1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577,
};
static const uint8_t deflate_dist_extra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
    6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
};

static void deflate_match(deflate_out *o, unsigned len, unsigned dist)
{
    unsigned lc = 28, dc = 29;
    while (deflate_len_base[lc] > len)
        lc--;
    while (deflate_dist_base[dc] > dist)
        dc--;
    deflate_symbol(o, 257 + lc);
    deflate_bits(o, len - deflate_len_base[lc], deflate_len_extra[lc]);
    deflate_code(o, dc, 5);
    deflate_bits(o, dist - deflate_dist_base[dc], deflate_dist_extra[dc]);
}

/* Hash of the three bytes at @p; the hash chains hold position + 1 */
static unsigned deflate_hash(const uint8_t *p)
{
    uint32_t v = (uint32_t) p[0] << 16 | (uint32_t) p[1] << 8 | p[2];
    return (v * 2654435761u) >> (32 - DEFLATE_HASH_BITS);
}

/* Longest earlier match of the bytes at @pos within the window, 0 if shorter
 * than the minimum; the nearest of equally long ones wins.
 */
static unsigned deflate_find(const uint8_t *raw,
                             size_t n,
                             size_t pos,
                             const uint32_t *head,
                             const uint32_t *prev,
                             unsigned *dist)
{
    size_t limit = n - pos < DEFLATE_MAX_MATCH ? n - pos : DEFLATE_MAX_MATCH;
    unsigned best = 0;
    uint32_t cand = head[deflate_hash(raw + pos)];
    for (int chain = 0; cand && chain < DEFLATE_MAX_CHAIN; chain++) {
        size_t c = cand - 1;
        if (pos - c > DEFLATE_WINDOW)
            break;
        size_t len = 0;
        while (len < limit && raw[c + len] == raw[pos + len])
            len++;
        if (len > best) {
            best = (unsigned) len;
            *dist = (unsigned) (pos - c);
            if (len == limit)
                break;
        }
        cand = prev[c % DEFLATE_WINDOW];
    }
    return best >= DEFLATE_MIN_MATCH ? best : 0;
}

/* Compress @raw into a zlib stream; returns a malloc'd buffer of *out_len
 * bytes, or NULL when memory runs out. @n must fit in an int32.
 */
static uint8_t *zlib_fixed(const uint8_t *raw, size_t n, size_t *out_len)
{
    size_t cap = DEFLATE_BOUND(n);
    uint8_t *buf = (uint8_t *) malloc(cap);
    uint32_t *head = (uint32_t *) calloc(1u << DEFLATE_HASH_BITS, 4);
    uint32_t *prev = (uint32_t *) calloc(DEFLATE_WINDOW, 4);
    if (!buf || !head || !prev) {
        free(buf);
        free(head);
        free(prev);
        return NULL;
    }

    deflate_out o = {buf, 0, 0, 0};
    /* zlib header: CMF=0x78 (deflate, 32K window), FLG=0x01 (no dict, check) */
    buf[o.pos++] = 0x78;
    buf[o.pos++] = 0x01;
    deflate_bits(&o, 1, 1); /* BFINAL */
    deflate_bits(&o, 1, 2); /* BTYPE=01, fixed Huffman */

    size_t pos = 0;
    while (pos < n) {
        unsigned len = 0, dist = 0;
        if (n - pos >= DEFLATE_MIN_MATCH)
            len = deflate_find(raw, n, pos, head, prev, &dist);
        size_t step = len ? len : 1;
        if (len)
            deflate_match(&o, len, dist);
        else
            deflate_symbol(&o, raw[pos]);
        for (size_t end = pos + step; pos < end; pos++) {
            if (n - pos < DEFLATE_MIN_MATCH)
                continue;
            unsigned h = deflate_hash(raw + pos);
            prev[pos % DEFLATE_WINDOW] = head[h];
            head[h] = (uint32_t) pos + 1;
        }
    }
    deflate_symbol(&o, 256);
    if (o.nbits)
        deflate_bits(&o, 0, 8 - o.nbits); /* pad to a byte */

    uint32_t adler = adler32(raw, n);
    write_be32(buf + o.pos, adler);
    *out_len = o.pos + 4;
    free(head);
    free(prev);
    return buf;
}

/* A screenshot being written. A confined path is one a peer named: it must not
 * lead outside the directory it is in, so the image goes to a new file made
 * under a unique name next to it, then is renamed onto the name. A rename
 * replaces a symlink, hard link or reparse point planted under that name
 * instead of writing through it.
 */
typedef struct {
    FILE *fp;
    char *tmp; /* Temporary file of a confined write, NULL otherwise */
} screenshot_file;

/* Open @path for writing a screenshot into @out.
 *
 * Returns false on failure.
 */
static bool open_screenshot(screenshot_file *out,
                            const char *path,
                            bool confined)
{
    out->fp = NULL;
    out->tmp = NULL;
    if (!confined) {
        out->fp = fopen(path, "wb");
        return out->fp != NULL;
    }

    size_t len = strlen(path);
    char *tmp = (char *) malloc(len + 32);
    if (!tmp)
        return false;
#ifndef _WIN32
    /* mkstemp() creates the file with O_EXCL and mode 0600, so a link already
     * under the name makes it pick another one.
     */
    snprintf(tmp, len + 32, "%s.XXXXXX", path);
    int fd = mkstemp(tmp);
    if (fd < 0) {
        free(tmp);
        return false;
    }
    out->fp = fdopen(fd, "wb");
    if (!out->fp) {
        close(fd);
        remove(tmp);
        free(tmp);
        return false;
    }
#else
    /* CREATE_NEW fails on any name that exists, a reparse point included */
    static unsigned long counter;
    HANDLE h = INVALID_HANDLE_VALUE;
    for (int tries = 0; tries < 100 && h == INVALID_HANDLE_VALUE; tries++) {
        snprintf(tmp, len + 32, "%s.%lx.%lx", path,
                 (unsigned long) GetCurrentProcessId(), ++counter);
        h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS)
            break;
    }
    if (h == INVALID_HANDLE_VALUE) {
        free(tmp);
        return false;
    }
    int fd = _open_osfhandle((intptr_t) h, _O_WRONLY | _O_BINARY);
    if (fd < 0) {
        CloseHandle(h);
        DeleteFileA(tmp);
        free(tmp);
        return false;
    }
    out->fp = _fdopen(fd, "wb");
    if (!out->fp) {
        _close(fd);
        DeleteFileA(tmp);
        free(tmp);
        return false;
    }
#endif
    out->tmp = tmp;
    return true;
}

/* Close a screenshot opened by open_screenshot(). A confined write that
 * succeeded (@ok) is renamed onto @path; one that failed is removed.
 *
 * Returns true if the screenshot is in place.
 */
static bool close_screenshot(screenshot_file *out, const char *path, bool ok)
{
    ok = !ferror(out->fp) && ok;
    if (fclose(out->fp) != 0)
        ok = false;
    if (out->tmp) {
#ifndef _WIN32
        if (ok && rename(out->tmp, path) != 0)
            ok = false;
        if (!ok)
            remove(out->tmp);
#else
        if (ok && !MoveFileExA(out->tmp, path, MOVEFILE_REPLACE_EXISTING))
            ok = false;
        if (!ok)
            DeleteFileA(out->tmp);
#endif
        free(out->tmp);
    }
    out->fp = NULL;
    out->tmp = NULL;
    return ok;
}

/* Save framebuffer as PNG to @path, opened as open_screenshot() does.
 *
 * Returns true on success.
 */
static bool save_png(iui_port_ctx *ctx, const char *path, bool confined)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->framebuffer || !path)
        return false;

    int width = ctx->width, height = ctx->height;
    if (width <= 0 || height <= 0)
        return false;

    /* Row filters and the deflate stream fit within a single IDAT chunk. */
    uint64_t size = (1 + (uint64_t) width * 4) * (uint64_t) height;
    if (size > INT32_MAX)
        return false;
    size_t raw_size = (size_t) size;
    if (DEFLATE_BOUND(raw_size) > INT32_MAX)
        return false;

    screenshot_file out;
    if (!open_screenshot(&out, path, confined))
        return false;
    FILE *fp = out.fp;

    uint32_t crc_table[256];
    make_crc_table(crc_table);

    /* PNG signature */
    static const uint8_t png_sig[8] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
    };
    fwrite(png_sig, 1, 8, fp);

    /* IHDR chunk */
    uint8_t ihdr[25];
    write_be32(ihdr, 13); /* Length */
    ihdr[4] = 'I';
    ihdr[5] = 'H';
    ihdr[6] = 'D';
    ihdr[7] = 'R';
    write_be32(ihdr + 8, (uint32_t) width);
    write_be32(ihdr + 12, (uint32_t) height);
    ihdr[16] = 8; /* Bit depth */
    ihdr[17] = 6; /* Color type: RGBA */
    ihdr[18] = 0; /* Compression */
    ihdr[19] = 0; /* Filter */
    ihdr[20] = 0; /* Interlace */
    write_be32(ihdr + 21, png_crc(crc_table, ihdr + 4, 17));
    fwrite(ihdr, 1, 25, fp);

    /* Prepare raw image data (filter byte + RGBA per row) */
    size_t row_bytes = 1 + (size_t) width * 4;
    uint8_t *raw_data = (uint8_t *) malloc(raw_size);
    if (!raw_data)
        return close_screenshot(&out, path, false);

    /* Convert ARGB to RGBA with filter byte */
    for (int y = 0; y < height; y++) {
        size_t row_offset = (size_t) y * row_bytes;
        raw_data[row_offset] = 0; /* Filter: None */
        for (int x = 0; x < width; x++) {
            uint32_t pixel = iui_raster_get(&ctx->raster, x, y);
            size_t idx = row_offset + 1 + (size_t) x * 4;
            raw_data[idx + 0] = iui_color_red(pixel);
            raw_data[idx + 1] = iui_color_green(pixel);
            raw_data[idx + 2] = iui_color_blue(pixel);
            raw_data[idx + 3] = iui_color_alpha(pixel);
        }
    }

    size_t zlib_size;
    uint8_t *zlib_data = zlib_fixed(raw_data, raw_size, &zlib_size);
    free(raw_data);
    if (!zlib_data)
        return close_screenshot(&out, path, false);

    /* IDAT chunk */
    size_t idat_chunk_size = 4 + zlib_size + 4; /* type + data + crc */
    uint8_t *idat = (uint8_t *) malloc(4 + idat_chunk_size);
    if (!idat) {
        free(zlib_data);
        return close_screenshot(&out, path, false);
    }

    write_be32(idat, (uint32_t) zlib_size);
    idat[4] = 'I';
    idat[5] = 'D';
    idat[6] = 'A';
    idat[7] = 'T';
    memcpy(idat + 8, zlib_data, zlib_size);
    write_be32(idat + 8 + zlib_size,
               png_crc(crc_table, idat + 4, 4 + zlib_size));
    fwrite(idat, 1, 4 + idat_chunk_size, fp);

    free(zlib_data);
    free(idat);

    /* IEND chunk */
    uint8_t iend[12];
    write_be32(iend, 0);
    iend[4] = 'I';
    iend[5] = 'E';
    iend[6] = 'N';
    iend[7] = 'D';
    write_be32(iend + 8, png_crc(crc_table, iend + 4, 4));
    fwrite(iend, 1, 12, fp);

    return close_screenshot(&out, path, true);
#else
    (void) ctx;
    (void) path;
    (void) confined;
    return false;
#endif
}

bool iui_headless_save_screenshot(iui_port_ctx *ctx, const char *path)
{
    return save_png(ctx, path, false);
}

/* Get pixel color at specified position.
 * Returns 0 if position is out of bounds or framebuffer not enabled.
 */
uint32_t iui_headless_get_pixel(iui_port_ctx *ctx, int x, int y)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->framebuffer)
        return 0;
    if (x < 0 || x >= ctx->width || y < 0 || y >= ctx->height)
        return 0;
    return iui_raster_get(&ctx->raster, x, y);
#else
    (void) ctx;
    (void) x;
    (void) y;
    return 0;
#endif
}

/* Shared Memory API Implementation (HEAD3)
 *
 * Enables external tools to interact with the headless backend via IPC.
 */

/* Enable shared memory mode. Creates a shared memory region that external tools
 * can access.
 */
bool iui_headless_enable_shm(iui_port_ctx *ctx, const char *shm_name)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !shm_name || ctx->shm.enabled)
        return false;

    /* A portable name: '/' then at least one more character, and no other '/'
     * (Windows uses what follows the '/')
     */
    size_t name_len = strlen(shm_name);
    if (name_len < 2 || name_len >= sizeof(ctx->shm.name) ||
        shm_name[0] != '/' || strchr(shm_name + 1, '/'))
        return false;
    memcpy(ctx->shm.name, shm_name, name_len + 1);

    ctx->shm.size = iui_shm_total_size(ctx->width, ctx->height);
    if (ctx->shm.size == 0)
        return false;

#ifdef _WIN32
    /* Windows: CreateFileMapping */
    uint64_t mapping_size = ctx->shm.size;
    HANDLE hMapFile = CreateFileMappingA(
        INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
        (DWORD) (mapping_size >> 32), (DWORD) mapping_size, shm_name + 1);
    if (!hMapFile)
        return false;

    /* A mapping someone else already created under this name may be open to
     * them: refuse it rather than publish the framebuffer in it.
     */
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMapFile);
        return false;
    }

    ctx->shm.base =
        MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, ctx->shm.size);
    if (!ctx->shm.base) {
        CloseHandle(hMapFile);
        return false;
    }
    ctx->shm.mapping = hMapFile;
#else
    /* A narrow off_t may be unable to represent the mapping size. */
    off_t mapping_size = (off_t) ctx->shm.size;
    if (mapping_size < 0 || (uintmax_t) mapping_size != ctx->shm.size)
        return false;

    /* Create a fresh object only this user can open. An object left by a crash
     * is replaced; one another user created (to read the framebuffer or send
     * commands) cannot be unlinked, so that fails rather than being adopted.
     */
    int fd = shm_open(shm_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0 && errno == EEXIST && shm_unlink(shm_name) == 0)
        fd = shm_open(shm_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0)
        return false;

    struct stat st;
    if (fstat(fd, &st) < 0 || st.st_uid != geteuid() ||
        (st.st_mode & 077) != 0 || st.st_size != 0 ||
        ftruncate(fd, mapping_size) < 0) {
        close(fd);
        shm_unlink(shm_name);
        return false;
    }

    ctx->shm.base =
        mmap(NULL, ctx->shm.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ctx->shm.base == MAP_FAILED) {
        close(fd);
        shm_unlink(shm_name);
        ctx->shm.base = NULL;
        return false;
    }
    ctx->shm.fd = fd;
#endif

    /* Initialize header */
    iui_shm_header_t *hdr = (iui_shm_header_t *) ctx->shm.base;
    memset(hdr, 0, sizeof(*hdr));
    hdr->magic = IUI_SHM_MAGIC;
    hdr->version = IUI_SHM_VERSION;
    hdr->width = ctx->width;
    hdr->height = ctx->height;
    hdr->running = 1;
    hdr->timestamp_ns = get_timestamp_ns();

    /* Initialize ring buffer indices */
    hdr->event_write_idx = 0;
    hdr->event_read_idx = 0;

    ctx->shm.enabled = true;
    ctx->shm.last_cmd_seq = 0;

    return true;
#else
    (void) ctx;
    (void) shm_name;
    return false;
#endif
}

#if HEADLESS_ENABLE_FRAMEBUFFER && !defined(_WIN32)
/* Whether the object under our SHM name is still the one we mapped. Inode
 * numbers do not tell shared memory objects apart everywhere (macOS reports the
 * same one for all of them), so write two values into our own header and look
 * for both through the name.
 */
static bool shm_name_is_ours(iui_port_ctx *ctx)
{
    if (!ctx->shm.base || ctx->shm.base == MAP_FAILED)
        return false;
    int fd = shm_open(ctx->shm.name, O_RDONLY, 0);
    if (fd < 0)
        return false;
    bool ours = false;
    struct stat st;
    if (fstat(fd, &st) == 0 &&
        (uint64_t) st.st_size >= sizeof(iui_shm_header_t)) {
        void *map =
            mmap(NULL, sizeof(iui_shm_header_t), PROT_READ, MAP_SHARED, fd, 0);
        if (map != MAP_FAILED) {
            const volatile iui_shm_header_t *named = map;
            volatile iui_shm_header_t *hdr = ctx->shm.base;
            uint64_t saved = hdr->timestamp_ns;
            hdr->timestamp_ns = ~saved;
            ours = named->timestamp_ns == ~saved;
            hdr->timestamp_ns = saved;
            ours = ours && named->timestamp_ns == saved;
            munmap(map, sizeof(iui_shm_header_t));
        }
    }
    close(fd);
    return ours;
}
#endif

/* Disable shared memory mode. */
void iui_headless_disable_shm(iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->shm.enabled)
        return;

    /* Mark as not running before cleanup */
    if (ctx->shm.base) {
        iui_shm_header_t *hdr = (iui_shm_header_t *) ctx->shm.base;
        hdr->running = 0;
    }

#ifdef _WIN32
    if (ctx->shm.base)
        UnmapViewOfFile(ctx->shm.base);
    CloseHandle(ctx->shm.mapping);
    ctx->shm.mapping = NULL;
#else
    /* Another host enabled later under the name may have replaced this object
     * as stale: leave its name alone, unlink only our own.
     */
    if (ctx->shm.fd >= 0 && shm_name_is_ours(ctx))
        shm_unlink(ctx->shm.name);
    if (ctx->shm.base && ctx->shm.base != MAP_FAILED)
        munmap(ctx->shm.base, ctx->shm.size);
    if (ctx->shm.fd >= 0)
        close(ctx->shm.fd);
    ctx->shm.fd = -1;
#endif

    ctx->shm.base = NULL;
    ctx->shm.enabled = false;
#else
    (void) ctx;
#endif
}

/* Set the directory for screenshots requested through SHM. */
bool iui_headless_set_shm_screenshot_dir(iui_port_ctx *ctx, const char *dir)
{
    if (!ctx)
        return false;
    size_t len = dir ? strlen(dir) : 0;
    if (len >= sizeof(ctx->shm.screenshot_dir))
        return false;
    if (len)
        memcpy(ctx->shm.screenshot_dir, dir, len);
    ctx->shm.screenshot_dir[len] = '\0';
    return true;
}

/* Check if shared memory mode is enabled. */
bool iui_headless_shm_enabled(iui_port_ctx *ctx)
{
    return ctx && ctx->shm.enabled;
}

/* Get the shared memory header. */
iui_shm_header_t *iui_headless_get_shm_header(iui_port_ctx *ctx)
{
    if (!ctx || !ctx->shm.enabled || !ctx->shm.base)
        return NULL;
    return (iui_shm_header_t *) ctx->shm.base;
}

/* Take a pointer coordinate or scroll delta @v from the peer into @out. A value
 * that is not finite is refused; one more than @extent past the range [0,
 * @extent] is clamped, so a window dragged by it stays within reach of the
 * framebuffer.
 */
static bool shm_coord(float v, int extent, float *out)
{
    if (!isfinite(v))
        return false;
    float e = (float) extent;
    *out = v < -e ? -e : v > 2.f * e ? 2.f * e : v;
    return true;
}

/* Process pending events from the shared memory ring buffer. */
void iui_headless_process_shm_events(iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->shm.enabled || !ctx->shm.base)
        return;

    iui_shm_header_t *hdr = (iui_shm_header_t *) ctx->shm.base;
    const iui_shm_event_t *events = iui_shm_get_events(ctx->shm.base);

    /* The peer owns the indices: read them once, and treat more pending events
     * than the ring holds as a broken writer whose events are dropped.
     */
    uint32_t read = hdr->event_read_idx, write = hdr->event_write_idx;
    uint32_t pending = write - read;
    if (pending > IUI_SHM_EVENT_RING_SIZE) {
        hdr->event_read_idx = write;
        return;
    }

    for (; pending > 0; pending--) {
        /* A copy, so the peer cannot change an event while it is handled */
        iui_shm_event_t copy = events[read % IUI_SHM_EVENT_RING_SIZE];
        const iui_shm_event_t *ev = &copy;

        /* A pointer or scroll event whose coordinates are not finite is dropped
         */
        bool coords = copy.type >= IUI_SHM_EVENT_MOUSE_MOVE &&
                      copy.type <= IUI_SHM_EVENT_MOUSE_UP;
        if ((coords || copy.type == IUI_SHM_EVENT_SCROLL) &&
            (!shm_coord(copy.x, ctx->width, &copy.x) ||
             !shm_coord(copy.y, ctx->height, &copy.y)))
            copy.type = IUI_SHM_EVENT_NONE;

        switch (ev->type) {
        case IUI_SHM_EVENT_MOUSE_MOVE:
            ctx->pending_input.mouse_x = ev->x;
            ctx->pending_input.mouse_y = ev->y;
            break;

        case IUI_SHM_EVENT_MOUSE_CLICK:
        case IUI_SHM_EVENT_MOUSE_DOWN:
        case IUI_SHM_EVENT_MOUSE_UP:
            ctx->pending_input.mouse_x = ev->x;
            ctx->pending_input.mouse_y = ev->y;
            if (ev->type != IUI_SHM_EVENT_MOUSE_UP)
                iui_port_queue_button_after(&ctx->pending_input, &ctx->keys,
                                            (uint8_t) ev->key, true, ev->x,
                                            ev->y);
            if (ev->type != IUI_SHM_EVENT_MOUSE_DOWN)
                iui_port_queue_button(&ctx->pending_input, (uint8_t) ev->key,
                                      false, ev->x, ev->y);
            break;

        /* Keys and text queue up and are handed out one per frame */
        case IUI_SHM_EVENT_KEY_PRESS:
            iui_port_key_queue_push(&ctx->keys, (iui_key_code_t) ev->key, 0, 0);
            break;

        case IUI_SHM_EVENT_TEXT_INPUT:
            iui_port_key_queue_push(&ctx->keys, IUI_KEY_NONE, 0, ev->text);
            break;

        case IUI_SHM_EVENT_SCROLL:
            ctx->pending_input.scroll_x += ev->x;
            ctx->pending_input.scroll_y += ev->y;
            break;

        default:
            break;
        }

        /* Advance read index */
        hdr->event_read_idx = ++read;
    }
#else
    (void) ctx;
#endif
}

/* Process pending commands from external tools. */
void iui_headless_process_shm_commands(iui_port_ctx *ctx)
{
#if HEADLESS_ENABLE_FRAMEBUFFER
    if (!ctx || !ctx->shm.enabled || !ctx->shm.base)
        return;

    iui_shm_header_t *hdr = (iui_shm_header_t *) ctx->shm.base;

    /* Check for new command */
    if (hdr->command_seq == ctx->shm.last_cmd_seq)
        return;

    ctx->shm.last_cmd_seq = hdr->command_seq;
    hdr->response_status = IUI_SHM_STATUS_PENDING;

    switch (hdr->command) {
    case IUI_SHM_CMD_SCREENSHOT: {
        /* The peer names a file, not a path: it lands in the screenshot
         * directory the host chose. Copy it first, so it cannot change between
         * the check and the use.
         */
        char name[sizeof(hdr->command_path)];
        memcpy(name, hdr->command_path, sizeof(name));
        char path[sizeof(ctx->shm.screenshot_dir) + sizeof(name) + 1];
        bool ok = ctx->shm.screenshot_dir[0] != '\0' &&
                  memchr(name, '\0', sizeof(name)) && name[0] != '\0' &&
                  !strchr(name, '/') && !strchr(name, '\\') &&
                  strcmp(name, ".") != 0 && strcmp(name, "..") != 0;
        if (ok) {
            snprintf(path, sizeof(path), "%s/%s", ctx->shm.screenshot_dir,
                     name);
            ok = save_png(ctx, path, true);
        }
        hdr->response_status = ok ? IUI_SHM_STATUS_OK : IUI_SHM_STATUS_ERROR;
        break;
    }

    case IUI_SHM_CMD_RESET_STATS:
        iui_headless_reset_stats(ctx);
        hdr->response_status = IUI_SHM_STATUS_OK;
        break;

    case IUI_SHM_CMD_EXIT:
        iui_port_request_exit(&ctx->running, &ctx->exit_requested);
        hdr->response_status = IUI_SHM_STATUS_OK;
        break;

    case IUI_SHM_CMD_GET_STATS:
        /* Stats are already in the header, just acknowledge */
        hdr->response_status = IUI_SHM_STATUS_OK;
        break;

    default:
        hdr->response_status = IUI_SHM_STATUS_ERROR;
        break;
    }

    /* Mark response as complete */
    hdr->response_seq = hdr->command_seq;
    hdr->command = IUI_SHM_CMD_NONE;
#else
    (void) ctx;
#endif
}
