/*
 * Software Rasterizer Benchmark
 *
 * Renders the scenes shared with bench-render (bench-scenes.c) through the
 * software rasterizer in ports/port-sw.h into a real 480x800 ARGB framebuffer,
 * as the headless and SDL2 ports do. Where bench-render models a backend, this
 * measures one.
 *
 * Each scene is timed per frame (one sample per frame, not an average) for
 * FRAMES frames after WARMUP frames. It runs twice:
 *
 *   real : the rasterizer draws every primitive
 *   no-op: the same callbacks are set, and count the same things, but draw
 *          nothing
 *
 * The library does its own text measurement here (vector font), so both runs
 * lay out the same frame. The no-op time is therefore the UI time (layout,
 * widget logic, callback dispatch); the rest of the real time is raster time.
 *
 * What is timed and counted:
 *   - the framebuffer clear is done before the timer starts, and is neither
 *     timed nor counted in the pixels written
 *   - each frame is timed by its own clock_gettime() pair; the printed timer
 *     overhead is inside every sample
 *   - changed pixels are found by comparing with the previous frame, outside
 *     the timed region
 *
 * After the timed runs, a simulated display (one or two pages of pixels and a
 * count of the bytes copied to it) compares flush policies: the whole frame,
 * the ink bounds alone, the ink bounds joined with those of earlier frames, and
 * the damage rectangles of the library (the 16x16 tiles that changed, marked
 * with iui_damage_add() as an application that knows what it changed would). It
 * reports bytes and stale pixels per scene, including a closing dialog and a
 * shrinking list; a damage-limited flush must equal a full redraw byte for
 * byte. Bytes are modeled; no transport is timed.
 *
 * Last, each scene is recorded into the command buffer of ports/port-cmd.h and
 * replayed: the RAM the commands take, the time to record and to replay against
 * drawing directly, and a replay in 20-row RGB565 bands with and without the
 * row extents that let a band skip commands.
 *
 * Usage: bench-raster [--csv] [--scene NAME] [--frames N] [--list] Build and
 * run with 'make bench'. tests/bench-README.md covers pinning a run and
 * comparing two CSV files.
 */

/* clock_gettime() and getrusage() are POSIX, hidden by -std=c99 */
#define _XOPEN_SOURCE 700
#ifdef __APPLE__
#define _DARWIN_C_SOURCE /* ru_maxrss under -std=c99 */
#else
#define _DEFAULT_SOURCE /* syscall() */
#endif

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#if defined(__linux__) && defined(__has_include)
#if __has_include(<linux/perf_event.h>)
#include <linux/perf_event.h>
#include <sys/syscall.h>
#define BENCH_PERF 1
#endif
#endif

#include "bench-scenes.h"
#include "iui.h"
#include "port-cmd.h"
#include "port-sw.h"

#define WARMUP 200
#define DEFAULT_FRAMES 1000
#define MIN_FRAMES 200
#define REPEATS 3 /* runs per case; the one with the median time is kept */
#define SETUP_BG 0xFFFEF7FFu

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t) ts.tv_sec * 1000000000ULL + (uint64_t) ts.tv_nsec;
}

/* Callback counters, kept identically by both renderers */
typedef struct {
    uint64_t box, line, circle, arc, stroke, path_pts, clip;
} op_counts_t;

/* Pixels written by each kind of callback (real renderer only) */
typedef struct {
    uint64_t box, line, circle, arc, stroke;
} op_pixels_t;

/* Rasterizer calls by kind (real renderer only) */
typedef struct {
    uint64_t pixel, span, fill;
} op_calls_t;

typedef struct {
    op_counts_t n;
    op_pixels_t px;
    iui_raster_ctx_t raster;
    iui_path_state_t path;
} sink_t;

/* Real renderer: count, then draw into the framebuffer */

#define REAL_BEGIN() uint64_t before = s->raster.pixels_drawn
#define REAL_END(kind) s->px.kind += s->raster.pixels_drawn - before

static void real_draw_box(iui_rect_t r, float radius, uint32_t c, void *user)
{
    sink_t *s = user;
    s->n.box++;
    REAL_BEGIN();
    iui_raster_rounded_rect(&s->raster, r.x, r.y, r.width, r.height, radius, c);
    REAL_END(box);
}

static void real_set_clip(uint16_t x0,
                          uint16_t y0,
                          uint16_t x1,
                          uint16_t y1,
                          void *user)
{
    sink_t *s = user;
    s->n.clip++;
    if (x0 == 0 && y0 == 0 && x1 == UINT16_MAX && y1 == UINT16_MAX)
        iui_raster_reset_clip(&s->raster);
    else
        iui_raster_set_clip(&s->raster, x0, y0, x1, y1);
}

static void real_draw_line(float x0,
                           float y0,
                           float x1,
                           float y1,
                           float w,
                           uint32_t c,
                           void *user)
{
    sink_t *s = user;
    s->n.line++;
    REAL_BEGIN();
    iui_raster_line(&s->raster, x0, y0, x1, y1, w, c);
    REAL_END(line);
}

static void real_draw_circle(float cx,
                             float cy,
                             float radius,
                             uint32_t fill,
                             uint32_t stroke,
                             float stroke_w,
                             void *user)
{
    sink_t *s = user;
    s->n.circle++;
    REAL_BEGIN();
    if (fill != 0)
        iui_raster_circle_fill(&s->raster, cx, cy, radius, fill);
    if (stroke != 0 && stroke_w > 0.f)
        iui_raster_circle_stroke(&s->raster, cx, cy, radius, stroke_w, stroke);
    REAL_END(circle);
}

static void real_draw_arc(float cx,
                          float cy,
                          float radius,
                          float a0,
                          float a1,
                          float w,
                          uint32_t c,
                          void *user)
{
    sink_t *s = user;
    s->n.arc++;
    REAL_BEGIN();
    iui_raster_arc(&s->raster, cx, cy, radius, a0, a1, w, c);
    REAL_END(arc);
}

static void real_path_move(float x, float y, void *user)
{
    sink_t *s = user;
    s->n.path_pts++;
    iui_path_move_to(&s->path, x, y);
}

static void real_path_line(float x, float y, void *user)
{
    sink_t *s = user;
    s->n.path_pts++;
    iui_path_line_to(&s->path, x, y);
}

static void real_path_curve(float x1,
                            float y1,
                            float x2,
                            float y2,
                            float x3,
                            float y3,
                            void *user)
{
    sink_t *s = user;
    s->n.path_pts++;
    iui_path_curve_to(&s->path, x1, y1, x2, y2, x3, y3);
}

static void real_path_stroke(float w, uint32_t c, void *user)
{
    sink_t *s = user;
    s->n.stroke++;
    REAL_BEGIN();
    iui_raster_path_stroke(&s->raster, &s->path, w, c);
    iui_path_reset(&s->path);
    REAL_END(stroke);
}

/* No-op renderer: the same callbacks, the same counting, no drawing */

static void nop_draw_box(iui_rect_t r, float radius, uint32_t c, void *user)
{
    (void) r, (void) radius, (void) c;
    ((sink_t *) user)->n.box++;
}

static void nop_set_clip(uint16_t x0,
                         uint16_t y0,
                         uint16_t x1,
                         uint16_t y1,
                         void *user)
{
    (void) x0, (void) y0, (void) x1, (void) y1;
    ((sink_t *) user)->n.clip++;
}

static void nop_draw_line(float x0,
                          float y0,
                          float x1,
                          float y1,
                          float w,
                          uint32_t c,
                          void *user)
{
    (void) x0, (void) y0, (void) x1, (void) y1, (void) w, (void) c;
    ((sink_t *) user)->n.line++;
}

static void nop_draw_circle(float cx,
                            float cy,
                            float radius,
                            uint32_t fill,
                            uint32_t stroke,
                            float stroke_w,
                            void *user)
{
    (void) cx, (void) cy, (void) radius, (void) fill, (void) stroke;
    (void) stroke_w;
    ((sink_t *) user)->n.circle++;
}

static void nop_draw_arc(float cx,
                         float cy,
                         float radius,
                         float a0,
                         float a1,
                         float w,
                         uint32_t c,
                         void *user)
{
    (void) cx, (void) cy, (void) radius, (void) a0, (void) a1, (void) w;
    (void) c;
    ((sink_t *) user)->n.arc++;
}

static void nop_path_move(float x, float y, void *user)
{
    (void) x, (void) y;
    ((sink_t *) user)->n.path_pts++;
}

static void nop_path_curve(float x1,
                           float y1,
                           float x2,
                           float y2,
                           float x3,
                           float y3,
                           void *user)
{
    (void) x1, (void) y1, (void) x2, (void) y2, (void) x3, (void) y3;
    ((sink_t *) user)->n.path_pts++;
}

static void nop_path_stroke(float w, uint32_t c, void *user)
{
    (void) w, (void) c;
    ((sink_t *) user)->n.stroke++;
}

/* Both renderers set exactly the same callbacks, text_width and draw_text NULL,
 * so the library measures and lays out text with the vector font.
 */
static const iui_vector_t g_real_vector = {
    real_path_move, real_path_line, real_path_curve, real_path_stroke, NULL};
static const iui_vector_t g_nop_vector = {
    nop_path_move, nop_path_move, nop_path_curve, nop_path_stroke, NULL};

static iui_renderer_t make_renderer(bool real, sink_t *sink)
{
    if (real)
        return (iui_renderer_t) {.draw_box = real_draw_box,
                                 .set_clip_rect = real_set_clip,
                                 .draw_line = real_draw_line,
                                 .draw_circle = real_draw_circle,
                                 .draw_arc = real_draw_arc,
                                 .user = sink};
    return (iui_renderer_t) {.draw_box = nop_draw_box,
                             .set_clip_rect = nop_set_clip,
                             .draw_line = nop_draw_line,
                             .draw_circle = nop_draw_circle,
                             .draw_arc = nop_draw_arc,
                             .user = sink};
}

/* Measurement */

#define PIXELS (BENCH_SCREEN_W * BENCH_SCREEN_H)

static int g_frames = DEFAULT_FRAMES;
static uint32_t *g_fb, *g_prev;
static void *g_mem;
static size_t g_mem_size;
static uint64_t *g_samples;

/* User-mode instructions retired, when the kernel lets this process count them.
 * The count does not depend on the clock or on what else the host runs, so it
 * shows a change in the raster work that the noisy times cannot. Without it (no
 * perf_event_open, or a restricted host) nothing is reported.
 */
static int g_perf_fd = -1;
static bool g_count_instr; /* the samples of this run are instructions */
static bool g_perf_bad;    /* a read failed or the counter was descheduled */

static void perf_open(void)
{
#if defined(BENCH_PERF) && defined(SYS_perf_event_open)
    struct perf_event_attr a;
    memset(&a, 0, sizeof(a));
    a.type = PERF_TYPE_HARDWARE;
    a.size = sizeof(a);
    a.config = PERF_COUNT_HW_INSTRUCTIONS;
    a.exclude_kernel = 1;
    a.exclude_hv = 1;
    a.pinned = 1; /* never multiplexed out; the read checks the times */
    a.read_format =
        PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
    g_perf_fd = (int) syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
#endif
}

/* Clock reading, or the instruction count in an instruction run */
static uint64_t sample_now(void)
{
    uint64_t v[3]; /* count, time enabled, time running */
    if (!g_count_instr)
        return now_ns();
    if (read(g_perf_fd, v, sizeof(v)) != (ssize_t) sizeof(v) || v[1] != v[2]) {
        g_perf_bad = true;
        return 0;
    }
    return v[0];
}

typedef struct {
    double median_ns, p95_ns;
    double instr;           /* median per frame; < 0 when not counted */
    double setup_us;        /* iui_init + first frame, cold */
    op_counts_t n;          /* totals over the measured frames */
    op_pixels_t px;         /* same; real runs only */
    op_calls_t calls;       /* same; rasterizer calls by kind */
    double pixels;          /* written per frame, real runs only */
    double changed_px;      /* differ from the previous frame */
    double damage_bbox_px;  /* bounding box of the changed pixels */
    uint32_t checksum;      /* of all measured frames, real runs only */
    bool checksum_unstable; /* differed between repeats */
} run_t;

typedef struct {
    const char *scene, *mode;
    run_t real, nop;
    bool counts_match;
} row_t;

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *) a, y = *(const uint64_t *) b;
    return x < y ? -1 : x > y;
}

static uint32_t fnv1a(uint32_t h, const uint32_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        for (int b = 0; b < 32; b += 8)
            h = (h ^ ((p[i] >> b) & 0xFFu)) * 16777619u;
    return h;
}

static void diff_frames(uint64_t *changed, uint64_t *bbox)
{
    int x0 = BENCH_SCREEN_W, y0 = BENCH_SCREEN_H, x1 = -1, y1 = -1;
    uint64_t n = 0;
    for (int y = 0; y < BENCH_SCREEN_H; y++) {
        const uint32_t *a = g_fb + (size_t) y * BENCH_SCREEN_W;
        const uint32_t *b = g_prev + (size_t) y * BENCH_SCREEN_W;
        for (int x = 0; x < BENCH_SCREEN_W; x++) {
            if (a[x] == b[x])
                continue;
            n++;
            x0 = x < x0 ? x : x0;
            x1 = x > x1 ? x : x1;
            y0 = y < y0 ? y : y0;
            y1 = y > y1 ? y : y1;
        }
    }
    *changed += n;
    *bbox += n ? (uint64_t) (x1 - x0 + 1) * (uint64_t) (y1 - y0 + 1) : 0;
}

/* One run of a scene from a fresh context */
static bool run_once(const bench_scene_t *sc, bool real, run_t *out)
{
    sink_t sink;
    memset(&sink, 0, sizeof(sink));
    iui_raster_init(&sink.raster, g_fb, BENCH_SCREEN_W, BENCH_SCREEN_H);
    iui_path_reset(&sink.path);
    memset(g_mem, 0, g_mem_size);
    memset(g_fb, 0, (size_t) PIXELS * sizeof(*g_fb));
    memset(g_prev, 0, (size_t) PIXELS * sizeof(*g_prev));

    iui_config_t cfg = {
        .buffer = g_mem,
        .buffer_size = g_mem_size,
        .renderer = make_renderer(real, &sink),
        .font_height = 14.f,
        .vector = real ? &g_real_vector : &g_nop_vector,
    };

    run_t r;
    memset(&r, 0, sizeof(r));
    r.instr = -1;
    uint64_t changed = 0, bbox = 0;
    uint32_t checksum = 2166136261u; /* FNV-1a over every measured frame */
    iui_context *ctx = NULL;
    op_counts_t n0 = {0};
    op_pixels_t px0 = {0};
    uint64_t pixels = 0; /* pixels_drawn restarts every frame */
    op_calls_t calls = {0};

    for (int i = 0; i < WARMUP + g_frames; i++) {
        if (real) {
            iui_raster_clear(&sink.raster, SETUP_BG);
            iui_raster_reset_clip(&sink.raster);
            sink.raster.pixels_drawn = 0;
            sink.raster.pixel_calls = sink.raster.span_calls =
                sink.raster.fill_calls = 0;
        }
        bool measured = i >= WARMUP;
        if (i == WARMUP) {
            n0 = sink.n;
            px0 = sink.px;
        }

        uint64_t t0 = sample_now();
        if (i == 0) {
            ctx = iui_init(&cfg);
            if (!ctx) {
                fprintf(stderr, "iui_init failed\n");
                return false;
            }
        }
        sc->fn(ctx, (unsigned) i);
        uint64_t dt = sample_now() - t0;

        if (i == 0)
            r.setup_us = (double) dt / 1e3;
        if (measured) {
            g_samples[i - WARMUP] = dt;
            pixels += sink.raster.pixels_drawn;
            calls.pixel += sink.raster.pixel_calls;
            calls.span += sink.raster.span_calls;
            calls.fill += sink.raster.fill_calls;
        }
        if (real && measured) {
            diff_frames(&changed, &bbox);
            checksum = fnv1a(checksum, g_fb, PIXELS);
        }
        if (real && i >= WARMUP - 1)
            memcpy(g_prev, g_fb, (size_t) PIXELS * sizeof(*g_fb));
    }

    qsort(g_samples, (size_t) g_frames, sizeof(*g_samples), cmp_u64);
    r.median_ns = (double) g_samples[g_frames / 2];
    r.p95_ns = (double) g_samples[(size_t) g_frames * 95 / 100];

    double f = (double) g_frames;
    r.n.box = sink.n.box - n0.box;
    r.n.line = sink.n.line - n0.line;
    r.n.circle = sink.n.circle - n0.circle;
    r.n.arc = sink.n.arc - n0.arc;
    r.n.stroke = sink.n.stroke - n0.stroke;
    r.n.path_pts = sink.n.path_pts - n0.path_pts;
    r.n.clip = sink.n.clip - n0.clip;
    if (real) {
        r.px.box = sink.px.box - px0.box;
        r.px.line = sink.px.line - px0.line;
        r.px.circle = sink.px.circle - px0.circle;
        r.px.arc = sink.px.arc - px0.arc;
        r.px.stroke = sink.px.stroke - px0.stroke;
        r.calls = calls;
        r.pixels = (double) pixels / f;
        r.changed_px = (double) changed / f;
        r.damage_bbox_px = (double) bbox / f;
        r.checksum = checksum;
    }
    *out = r;
    return true;
}

/* The run with the median time of REPEATS, so its p95 belongs to its median */
static bool measure(const bench_scene_t *sc, bool real, run_t *out)
{
    run_t runs[REPEATS];
    for (int i = 0; i < REPEATS; i++)
        if (!run_once(sc, real, &runs[i]))
            return false;
    for (int i = 0; i < REPEATS - 1; i++)
        for (int j = i + 1; j < REPEATS; j++)
            if (runs[j].median_ns < runs[i].median_ns) {
                run_t t = runs[i];
                runs[i] = runs[j];
                runs[j] = t;
            }
    *out = runs[REPEATS / 2];
    /* The first run of each is the cold one; the others follow warm runs */
    for (int i = 0; i < REPEATS; i++)
        if (runs[i].setup_us < out->setup_us)
            out->setup_us = runs[i].setup_us;
    for (int i = 0; i < REPEATS; i++)
        if (runs[i].checksum != out->checksum)
            out->checksum_unstable = true;
    return true;
}

/* Instructions per frame of one run. The timed runs do not read the counter,
 * whose system call would be inside their samples.
 */
static bool measure_instr(const bench_scene_t *sc, bool real, run_t *out)
{
    if (g_perf_fd < 0)
        return true;
    run_t r;
    g_count_instr = true;
    g_perf_bad = false;
    bool ok = run_once(sc, real, &r);
    g_count_instr = false;
    if (ok && !g_perf_bad && r.median_ns > 0)
        out->instr = r.median_ns;
    return ok;
}

static bool measure_row(const bench_scene_t *sc, const char *mode, row_t *row)
{
    row->scene = sc->name;
    row->mode = mode;
    if (!measure(sc, false, &row->nop) || !measure(sc, true, &row->real) ||
        !measure_instr(sc, false, &row->nop) ||
        !measure_instr(sc, true, &row->real))
        return false;
    row->counts_match = !memcmp(&row->nop.n, &row->real.n, sizeof(op_counts_t));
    return true;
}

/* Output */

/* Per-frame average of a total over the measured frames */
#define PF(total) ((double) (total) / (double) g_frames)

/* Every callback, path points included */
static uint64_t cb_total(const op_counts_t *n)
{
    return n->box + n->line + n->circle + n->arc + n->stroke + n->path_pts +
           n->clip;
}

static double ui_share(const row_t *r)
{
    return r->real.median_ns > 0 ? r->nop.median_ns / r->real.median_ns : 0.;
}

static double raster_ns(const row_t *r)
{
    double d = r->real.median_ns - r->nop.median_ns;
    return d > 0 ? d : 0;
}

/* Instructions the rasterizer adds to a frame, or < 0 when not counted */
static double raster_instr(const row_t *r)
{
    if (r->real.instr < 0 || r->nop.instr < 0)
        return -1;
    double d = r->real.instr - r->nop.instr;
    return d > 0 ? d : 0;
}

static void print_config(FILE *out, const char *prefix, size_t min_mem)
{
    fprintf(out, "%scompiler: %s\n", prefix, __VERSION__);
#ifdef BENCH_BUILD_CFLAGS
    fprintf(out, "%scflags: %s\n", prefix, BENCH_BUILD_CFLAGS);
#endif
#ifdef __OPTIMIZE__
    fprintf(out, "%soptimized: yes\n", prefix);
#else
    fprintf(out, "%soptimized: NO (timings are not meaningful)\n", prefix);
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
    fprintf(out, "%ssanitizer: ON (timings are not meaningful)\n", prefix);
#endif
    fprintf(out, "%ssimd:", prefix);
    int any = 0;
#ifdef __AVX2__
    fprintf(out, " avx2"), any = 1;
#endif
#ifdef __SSE4_1__
    fprintf(out, " sse4.1"), any = 1;
#endif
#ifdef __SSE2__
    fprintf(out, " sse2"), any = 1;
#endif
#ifdef __ARM_NEON
    fprintf(out, " neon"), any = 1;
#endif
    fprintf(out, "%s (target ISA only; the rasterizer has no SIMD code)\n",
            any ? "" : " none");
    fprintf(out, "%sscreen: %dx%d ARGB8888, framebuffer %zu bytes\n", prefix,
            BENCH_SCREEN_W, BENCH_SCREEN_H, sizeof(uint32_t) * (size_t) PIXELS);
    fprintf(out, "%sframebuffer sizes: ARGB8888 %zu KiB, RGB565 %zu KiB\n",
            prefix,
            iui_pixel_bytes(IUI_PIXEL_ARGB8888) * (size_t) PIXELS / 1024,
            iui_pixel_bytes(IUI_PIXEL_RGB565) * (size_t) PIXELS / 1024);
    fprintf(out, "%scontext: iui_min_memory_size() = %zu bytes\n", prefix,
            min_mem);
    fprintf(out, "%sframes: %d after %d warmup, median of %d runs\n", prefix,
            g_frames, WARMUP, REPEATS);
}

static long peak_rss_kib(void)
{
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru))
        return -1;
#ifdef __APPLE__
    return ru.ru_maxrss / 1024; /* bytes on macOS */
#else
    return ru.ru_maxrss; /* KiB on Linux */
#endif
}

static double timer_overhead_ns(void)
{
    uint64_t best = UINT64_MAX;
    for (int i = 0; i < 1000; i++) {
        uint64_t a = now_ns(), b = now_ns();
        if (b - a < best)
            best = b - a;
    }
    return (double) best;
}

static void print_tables(const row_t *rows, size_t n, size_t n_scenes)
{
    printf(
        "\n  Per frame: real = raster draws; ui = no-op renderer; raster = "
        "real - ui\n");
    printf("  %-10s %9s %9s %9s %9s %6s %8s\n", "scene", "med us", "p95 us",
           "ui us", "raster us", "ui %", "chg px%");
    for (size_t i = 0; i < n_scenes; i++) {
        const row_t *r = &rows[i];
        printf("  %-10s %9.1f %9.1f %9.1f %9.1f %5.1f%% %7.2f%%\n", r->scene,
               r->real.median_ns / 1e3, r->real.p95_ns / 1e3,
               r->nop.median_ns / 1e3, raster_ns(r) / 1e3, ui_share(r) * 100,
               r->real.changed_px * 100. / (double) PIXELS);
    }

    if (g_perf_fd >= 0) {
        printf("\n  Instructions per frame (user mode; no clock involved)\n");
        printf("  %-10s %12s %12s %12s\n", "scene", "ui", "raster", "total");
        for (size_t i = 0; i < n_scenes; i++) {
            const row_t *r = &rows[i];
            double ri = raster_instr(r);
            if (ri < 0)
                continue;
            printf("  %-10s %12.0f %12.0f %12.0f\n", r->scene, r->nop.instr, ri,
                   r->real.instr);
        }
    }

    printf("\n  Callbacks per frame (stroke = one vector-font path stroke)\n");
    printf("  %-10s %6s %6s %6s %6s %7s %8s %6s %s\n", "scene", "box", "line",
           "circle", "arc", "stroke", "path pts", "clip", "counts");
    for (size_t i = 0; i < n_scenes; i++) {
        const row_t *r = &rows[i];
        printf("  %-10s %6.1f %6.1f %6.1f %6.1f %7.1f %8.1f %6.1f %s\n",
               r->scene, PF(r->real.n.box), PF(r->real.n.line),
               PF(r->real.n.circle), PF(r->real.n.arc), PF(r->real.n.stroke),
               PF(r->real.n.path_pts), PF(r->real.n.clip),
               r->counts_match ? "= no-op" : "DIFFER from no-op");
    }

    printf(
        "\n  Pixels written per frame (clear not counted; overdraw = "
        "pixels / %d)\n",
        PIXELS);
    printf("  %-10s %9s %7s %9s %9s %9s %9s %9s\n", "scene", "total", "overdr",
           "box", "line", "circle", "arc", "stroke");
    for (size_t i = 0; i < n_scenes; i++) {
        const row_t *r = &rows[i];
        printf("  %-10s %9.0f %6.2fx %9.0f %9.0f %9.0f %9.0f %9.0f\n", r->scene,
               r->real.pixels, r->real.pixels / (double) PIXELS,
               PF(r->real.px.box), PF(r->real.px.line), PF(r->real.px.circle),
               PF(r->real.px.arc), PF(r->real.px.stroke));
    }

    printf(
        "\n  Rasterizer calls per frame (pixel = one clipped pixel call, span "
        "= one\n  horizontal line, including each drawn row of a fill; fill = "
        "one "
        "rectangle fill;\n  line strokes write their pixels directly and count "
        "in none)\n");
    printf("  %-10s %9s %9s %9s\n", "scene", "pixel", "span", "fill");
    for (size_t i = 0; i < n_scenes; i++) {
        const row_t *r = &rows[i];
        printf("  %-10s %9.1f %9.1f %9.1f\n", r->scene, PF(r->real.calls.pixel),
               PF(r->real.calls.span), PF(r->real.calls.fill));
    }

    printf(
        "\n  Checksum of every measured framebuffer (FNV-1a; depends on "
        "--frames)\n");
    for (size_t i = 0; i < n_scenes; i++)
        printf("  %-10s %08x%s\n", rows[i].scene, rows[i].real.checksum,
               rows[i].real.checksum_unstable
                   ? "  UNSTABLE: differed between repeats"
                   : "");

    if (n > n_scenes) {
        printf(
            "\n  Live scene by mode (setup_cpu_us is iui_init + first "
            "frame, apart from steady state)\n");
        printf("  %-7s %13s %9s %9s %10s %10s %9s %10s\n", "mode",
               "cpu_ns_iter", "ui ns", "raster ns", "damage_px", "bbox_px",
               "callbacks", "setup_us");
        for (size_t i = n_scenes; i < n; i++) {
            const row_t *r = &rows[i];
            printf("  %-7s %13.0f %9.0f %9.0f %10.0f %10.0f %9.1f %10.1f\n",
                   r->mode, r->real.median_ns, r->nop.median_ns, raster_ns(r),
                   r->real.changed_px, r->real.damage_bbox_px,
                   PF(cb_total(&r->real.n)), r->real.setup_us);
        }
        printf(
            "  damage_px: pixels that differ from the previous frame; "
            "bbox_px: their bounding box\n");
    }
}

static void csv_row(const row_t *r, const char *metric, double v)
{
    printf("%s,%s,%s,%.6g\n", r->scene, r->mode, metric, v);
}

static void print_csv(const row_t *rows, size_t n)
{
    printf("scene,mode,metric,value\n");
    for (size_t i = 0; i < n; i++) {
        const row_t *r = &rows[i];
        const run_t *x = &r->real;
        csv_row(r, "real_median_ns", x->median_ns);
        csv_row(r, "real_p95_ns", x->p95_ns);
        csv_row(r, "ui_median_ns", r->nop.median_ns);
        csv_row(r, "ui_p95_ns", r->nop.p95_ns);
        csv_row(r, "raster_median_ns", raster_ns(r));
        double ri = raster_instr(r);
        if (ri >= 0) {
            csv_row(r, "ui_instr", r->nop.instr);
            csv_row(r, "raster_instr", ri);
            csv_row(r, "real_instr", x->instr);
        }
        csv_row(r, "ui_share", ui_share(r));
        csv_row(r, "cb_box", PF(x->n.box));
        csv_row(r, "cb_line", PF(x->n.line));
        csv_row(r, "cb_circle", PF(x->n.circle));
        csv_row(r, "cb_arc", PF(x->n.arc));
        csv_row(r, "cb_stroke", PF(x->n.stroke));
        csv_row(r, "cb_path_pts", PF(x->n.path_pts));
        csv_row(r, "cb_clip", PF(x->n.clip));
        csv_row(r, "cb_total", PF(cb_total(&x->n)));
        csv_row(r, "px_total", x->pixels);
        csv_row(r, "px_box", PF(x->px.box));
        csv_row(r, "px_line", PF(x->px.line));
        csv_row(r, "px_circle", PF(x->px.circle));
        csv_row(r, "px_arc", PF(x->px.arc));
        csv_row(r, "px_stroke", PF(x->px.stroke));
        csv_row(r, "calls_pixel", PF(x->calls.pixel));
        csv_row(r, "calls_span", PF(x->calls.span));
        csv_row(r, "calls_fill", PF(x->calls.fill));
        csv_row(r, "damage_px", x->changed_px);
        csv_row(r, "damage_frac", x->changed_px / (double) PIXELS);
        csv_row(r, "damage_bbox_px", x->damage_bbox_px);
        csv_row(r, "setup_cpu_us", x->setup_us);
        printf("%s,%s,checksum,%08x\n", r->scene, r->mode, x->checksum);
    }
}

/* Flush simulation
 *
 * A display that is updated by copying rectangles is modeled by one or two
 * pages of pixels. Each frame is drawn into the framebuffer after the port's
 * clear, as in the timed runs, and every policy copies the region it chooses to
 * the page it is given. The page then shown is compared with the framebuffer:
 * the pixels that differ are stale. Only bytes are modeled; no transport is
 * timed.
 *
 * A page starts out all zero and is filled by a full copy for each of the first
 * frames, so a policy is judged on its steady behavior.
 */

#define FLUSH_WARMUP 2 /* frames that fill every page with a full copy */
#define FLUSH_FRAMES 48
#define FLUSH_HISTORY_MAX 2
#define TILE 16 /* side of the tiles the damage policies mark */
#define TILES_X (BENCH_SCREEN_W / TILE)
#define TILES_Y (BENCH_SCREEN_H / TILE)
#define TILES (TILES_X * TILES_Y)
typedef char tiles_cover_the_screen
    [(BENCH_SCREEN_W % TILE == 0 && BENCH_SCREEN_H % TILE == 0) ? 1 : -1];

typedef struct {
    int x0, y0, x1, y1; /* [x0, x1) x [y0, y1); empty when x0 >= x1 */
} irect_t;

typedef struct {
    const char *name;
    int pages;     /* 1 or 2 */
    bool full;     /* copy the whole frame */
    int history;   /* previous frames whose ink bounds join this frame's */
    bool gated;    /* must never leave a stale pixel: fails the run */
    bool damage;   /* regions from the library's damage list (history: frames
                  * before this one whose changed tiles are marked again)
                  */
    bool cmd_diff; /* regions from the difference of the recorded frames
                    * (history 1: the previous frame's too)
                    */
} flush_policy_t;

static const flush_policy_t g_policies[] = {
    {"full", 1, true, 0, true, false, false},
    {"ink", 1, false, 0, false, false, false},
    {"ink+prev", 1, false, 1, false, false, false},
    {"2pg ink+prev", 2, false, 1, false, false, false},
    {"2pg ink+2prev", 2, false, 2, true, false, false},
    {"damage", 1, false, 0, true, true, false},
    {"2pg damage", 2, false, 1, true, true, false},
    {"cmd diff", 1, false, 0, true, false, true},
    {"2pg cmd diff", 2, false, 1, true, false, true},
};
#define N_POLICIES (sizeof(g_policies) / sizeof(g_policies[0]))

typedef struct {
    uint32_t *page[2]; /* the display */
    irect_t hist[FLUSH_HISTORY_MAX];
} flush_state_t;

typedef struct {
    const char *scene;
    double bytes[N_POLICIES], stale_px[N_POLICIES];
    int stale_frames[N_POLICIES];
} flush_row_t;

static irect_t irect_union(irect_t a, irect_t b)
{
    if (a.x0 >= a.x1 || a.y0 >= a.y1)
        return b;
    if (b.x0 >= b.x1 || b.y0 >= b.y1)
        return a;
    irect_t u = {a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0,
                 a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1};
    return u;
}

/* The ink bounds rounded outward to pixels and kept on the screen */
static irect_t ink_pixels(const iui_context *ctx)
{
    irect_t none = {0, 0, 0, 0};
    iui_rect_t r;
    if (!iui_ink_bounds_get(ctx, &r))
        return none;
    float x0 = floorf(r.x), y0 = floorf(r.y);
    float x1 = ceilf(r.x + r.width), y1 = ceilf(r.y + r.height);
    x0 = x0 < 0.f ? 0.f : x0;
    y0 = y0 < 0.f ? 0.f : y0;
    x1 = x1 > (float) BENCH_SCREEN_W ? (float) BENCH_SCREEN_W : x1;
    y1 = y1 > (float) BENCH_SCREEN_H ? (float) BENCH_SCREEN_H : y1;
    if (!(x0 < x1) || !(y0 < y1))
        return none;
    irect_t out = {(int) x0, (int) y0, (int) x1, (int) y1};
    return out;
}

static uint64_t flush_copy(uint32_t *page, irect_t r)
{
    if (r.x0 >= r.x1 || r.y0 >= r.y1)
        return 0;
    size_t w = (size_t) (r.x1 - r.x0);
    for (int y = r.y0; y < r.y1; y++)
        memcpy(page + (size_t) y * BENCH_SCREEN_W + r.x0,
               g_fb + (size_t) y * BENCH_SCREEN_W + r.x0, w * sizeof(*g_fb));
    return (uint64_t) w * (uint64_t) (r.y1 - r.y0) * sizeof(*g_fb);
}

static uint64_t count_stale(const uint32_t *page)
{
    uint64_t n = 0;
    for (size_t i = 0; i < (size_t) PIXELS; i++)
        n += page[i] != g_fb[i];
    return n;
}

/* Tiles that differ between the frame and @prev, one flag per tile */
static void changed_tiles(const uint32_t *prev, uint8_t *changed)
{
    for (int ty = 0; ty < TILES_Y; ty++)
        for (int tx = 0; tx < TILES_X; tx++) {
            uint8_t *flag = &changed[ty * TILES_X + tx];
            *flag = 0;
            for (int y = ty * TILE; y < (ty + 1) * TILE && !*flag; y++) {
                size_t at = (size_t) y * BENCH_SCREEN_W + (size_t) tx * TILE;
                *flag = memcmp(g_fb + at, prev + at, TILE * sizeof(*g_fb)) != 0;
            }
        }
}

/* The regions of the library's damage list when the application marks the tiles
 * of the last @history + 1 frames; @changed[0] is this frame's
 */
static size_t damage_regions(iui_context *ctx,
                             uint8_t changed[][TILES],
                             int history,
                             irect_t *out)
{
    iui_rect_t r[IUI_MAX_DAMAGE_RECTS];
    iui_damage_get(ctx, r, IUI_MAX_DAMAGE_RECTS); /* start empty */
    for (int h = 0; h <= history; h++)
        for (int t = 0; t < TILES; t++)
            if (changed[h][t])
                iui_damage_add(ctx, (iui_rect_t) {(float) (t % TILES_X * TILE),
                                                  (float) (t / TILES_X * TILE),
                                                  (float) TILE, (float) TILE});
    size_t n = iui_damage_get(ctx, r, IUI_MAX_DAMAGE_RECTS);
    for (size_t i = 0; i < n; i++) {
        out[i].x0 = (int) r[i].x;
        out[i].y0 = (int) r[i].y;
        out[i].x1 = (int) (r[i].x + r[i].width);
        out[i].y1 = (int) (r[i].y + r[i].height);
    }
    return n;
}

/* The recorded frames of the flush simulation: the damage the command diff
 * gives for this frame and for the one before it. A frame equal to the last has
 * none.
 */
typedef struct {
    iui_rect_t now[IUI_MAX_DAMAGE_RECTS], last[IUI_MAX_DAMAGE_RECTS];
    size_t n_now, n_last;
} cmd_diff_t;

/* The regions of the diff of this frame and, with @history, of the one before
 * it, merged by the damage table's policy, as whole pixels on the screen
 */
static size_t diff_regions(const cmd_diff_t *diff, int history, irect_t *out)
{
    iui_rect_t tab[IUI_MAX_DAMAGE_RECTS];
    size_t n = 0;
    for (int h = 0; h <= history; h++) {
        const iui_rect_t *r = h ? diff->last : diff->now;
        size_t count = h ? diff->n_last : diff->n_now;
        for (size_t i = 0; i < count; i++) {
            float x0 = fmaxf(r[i].x, 0.f), y0 = fmaxf(r[i].y, 0.f);
            float x1 = fminf(r[i].x + r[i].width, BENCH_SCREEN_W);
            float y1 = fminf(r[i].y + r[i].height, BENCH_SCREEN_H);
            if (x0 < x1 && y0 < y1)
                iui_damage_insert(tab, &n, IUI_MAX_DAMAGE_RECTS,
                                  (iui_rect_t) {x0, y0, x1 - x0, y1 - y0});
        }
    }
    for (size_t i = 0; i < n; i++)
        out[i] = (irect_t) {(int) tab[i].x, (int) tab[i].y,
                            (int) (tab[i].x + tab[i].width),
                            (int) (tab[i].y + tab[i].height)};
    return n;
}

/* One frame for every policy; @ink is this frame's ink bounds, @changed the
 * tiles that changed in this frame and the ones before it
 */
static void flush_frame(flush_state_t *st,
                        iui_context *ctx,
                        unsigned frame,
                        irect_t ink,
                        uint8_t changed[][TILES],
                        const cmd_diff_t *diff,
                        bool measured,
                        flush_row_t *row)
{
    irect_t full = {0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H};
    for (size_t k = 0; k < N_POLICIES; k++) {
        const flush_policy_t *pol = &g_policies[k];
        flush_state_t *s = &st[k];
        irect_t region = ink;
        irect_t regions[2 * IUI_MAX_DAMAGE_RECTS];
        size_t n = 1;
        if (pol->damage) {
            n = damage_regions(ctx, changed, pol->history, regions);
        } else if (pol->cmd_diff) {
            n = diff_regions(diff, pol->history, regions);
        } else {
            for (int h = 0; h < pol->history; h++)
                region = irect_union(region, s->hist[h]);
            regions[0] = region;
        }
        if (pol->full || frame < FLUSH_WARMUP) {
            regions[0] = full;
            n = 1;
        }
        uint32_t *page = s->page[frame % (unsigned) pol->pages];
        uint64_t bytes = 0;
        for (size_t i = 0; i < n; i++)
            bytes += flush_copy(page, regions[i]);
        for (int h = FLUSH_HISTORY_MAX - 1; h > 0; h--)
            s->hist[h] = s->hist[h - 1];
        s->hist[0] = ink;
        if (!measured)
            continue;
        uint64_t stale = count_stale(page);
        row->bytes[k] += (double) bytes;
        row->stale_px[k] += (double) stale;
        row->stale_frames[k] += stale != 0;
    }
}

static void flush_free(flush_state_t *st)
{
    for (size_t k = 0; k < N_POLICIES; k++) {
        free(st[k].page[0]);
        free(st[k].page[1]);
    }
}

static bool flush_scene(const bench_scene_t *sc, flush_row_t *row)
{
    sink_t sink;
    memset(&sink, 0, sizeof(sink));
    iui_raster_init(&sink.raster, g_fb, BENCH_SCREEN_W, BENCH_SCREEN_H);
    iui_path_reset(&sink.path);
    memset(g_mem, 0, g_mem_size);
    memset(row, 0, sizeof(*row));
    row->scene = sc->name;

    flush_state_t st[N_POLICIES];
    memset(st, 0, sizeof(st));
    for (size_t k = 0; k < N_POLICIES; k++)
        for (int p = 0; p < g_policies[k].pages; p++) {
            st[k].page[p] = calloc((size_t) PIXELS, sizeof(**st[k].page));
            if (!st[k].page[p]) {
                flush_free(st);
                return false;
            }
        }

    iui_config_t cfg = {
        .buffer = g_mem,
        .buffer_size = g_mem_size,
        .renderer = make_renderer(true, &sink),
        .font_height = 14.f,
        .vector = &g_real_vector,
        .screen_w = BENCH_SCREEN_W,
        .screen_h = BENCH_SCREEN_H,
    };
    iui_context *ctx = iui_init(&cfg);
    uint32_t *prev = calloc((size_t) PIXELS, sizeof(*prev));

    /* The same scene recorded, for the command diff: the recorder and the frame
     * before it (2 x 8192 commands)
     */
    enum { DIFF_CMDS = 8192, DIFF_CLIPS = 64, DIFF_TEXT = 1 << 16 };
    iui_cmd_t *cmds = calloc(2 * DIFF_CMDS, sizeof(*cmds));
    iui_cmd_clip_t *clips = calloc(2 * DIFF_CLIPS, sizeof(*clips));
    char *text = calloc(2, DIFF_TEXT);
    void *mem_rec = malloc(g_mem_size);
    iui_cmdbuf_t rec, shown;
    iui_context *ur = NULL;
    if (cmds && clips && text && mem_rec) {
        iui_cmdbuf_init(&rec, cmds, DIFF_CMDS, clips, DIFF_CLIPS, text,
                        DIFF_TEXT);
        iui_cmdbuf_init(&shown, cmds + DIFF_CMDS, DIFF_CMDS, clips + DIFF_CLIPS,
                        DIFF_CLIPS, text + DIFF_TEXT, DIFF_TEXT);
        iui_cmdbuf_wrap(&rec, &cfg.renderer, &g_real_vector);
        iui_config_t cr = cfg;
        cr.buffer = mem_rec;
        cr.renderer = rec.renderer;
        cr.vector = rec.vector_ops;
        ur = iui_init(&cr);
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        if (ur && !iui_set_renderer_ext(ur, &ext))
            ur = NULL;
    }
    if (!ctx || !prev || !ur) {
        fprintf(stderr, "iui_init failed\n");
        free(prev);
        free(cmds);
        free(clips);
        free(text);
        free(mem_rec);
        flush_free(st);
        return false;
    }
    iui_ink_bounds_enable(ctx, true);
    cmd_diff_t diff;
    memset(&diff, 0, sizeof(diff));

    /* Tiles changed in this frame [0] and the ones before [1], [2] */
    uint8_t changed[FLUSH_HISTORY_MAX + 1][TILES];
    memset(changed, 0, sizeof(changed));
    for (unsigned i = 0; i < FLUSH_WARMUP + FLUSH_FRAMES; i++) {
        iui_raster_clear(&sink.raster, SETUP_BG);
        iui_raster_reset_clip(&sink.raster);
        sc->fn(ctx, i);
        iui_cmdbuf_reset(&rec);
        sc->fn(ur, i);
        memcpy(diff.last, diff.now, sizeof(diff.now));
        diff.n_last = diff.n_now;
        diff.n_now = i == 0 ? 0
                            : iui_cmdbuf_diff(&shown, &rec, diff.now,
                                              IUI_MAX_DAMAGE_RECTS);
        iui_cmdbuf_swap_frames(&rec, &shown);
        changed_tiles(prev, changed[0]);
        flush_frame(st, ctx, i, ink_pixels(ctx), changed, &diff,
                    i >= FLUSH_WARMUP, row);
        memcpy(prev, g_fb, (size_t) PIXELS * sizeof(*prev));
        memmove(changed[1], changed[0], sizeof(changed) - sizeof(changed[0]));
    }
    free(prev);
    free(cmds);
    free(clips);
    free(text);
    free(mem_rec);
    for (size_t k = 0; k < N_POLICIES; k++) {
        row->bytes[k] /= FLUSH_FRAMES;
        row->stale_px[k] /= FLUSH_FRAMES;
    }
    flush_free(st);
    return true;
}

/* Scenes for the flush simulation only: what the ink bounds of a frame do not
 * say is that an earlier frame drew somewhere else
 */

/* A dialog that appears and closes over a fixed page, four frames each */
static void scene_closing(iui_context *ctx, unsigned frame)
{
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "page", 0, 0, BENCH_SCREEN_W, 300, 0);
    iui_text(ctx, IUI_ALIGN_LEFT, "%s", "A page behind the dialog");
    iui_newline(ctx);
    iui_button(ctx, &(iui_button_options) {.label = "Page action",
                                           .alignment = IUI_ALIGN_LEFT});
    iui_end_window(ctx);
    if (frame % 12 >= 4 && frame % 12 < 8) {
        iui_begin_window(ctx, "dialog", 100, 400, 280, 200, 0);
        iui_text(ctx, IUI_ALIGN_LEFT, "%s", "Confirm Action");
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Confirm",
                                               .alignment = IUI_ALIGN_CENTER});
        iui_button(ctx, &(iui_button_options) {.label = "Cancel",
                                               .alignment = IUI_ALIGN_CENTER});
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
}

/* A list in a window that is one row shorter each frame, then starts over. A
 * window keeps the size it was created with, so each length has its own.
 */
static void scene_shrinking(iui_context *ctx, unsigned frame)
{
    enum { ROWS = 16, ROW_H = 44 };
    int shown = ROWS - (int) (frame % ROWS);
    iui_begin_frame(ctx, 0.016f);
    static const char *const names[ROWS] = {
        "list1",  "list2",  "list3",  "list4",  "list5",  "list6",
        "list7",  "list8",  "list9",  "list10", "list11", "list12",
        "list13", "list14", "list15", "list16"};
    iui_begin_window(ctx, names[shown - 1], 20, 20, BENCH_SCREEN_W - 40,
                     (float) (shown * ROW_H + 16), 0);
    for (int i = 0; i < shown; i++) {
        iui_button(ctx, &(iui_button_options) {.label = "List row",
                                               .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
}

static const bench_scene_t g_flush_only[] = {
    {"closing", "Closing dialog over a page (flush simulation only)",
     scene_closing, false, 2},
    {"shrinking", "Shrinking list (flush simulation only)", scene_shrinking,
     false, 16},
};
#define N_FLUSH_ONLY (sizeof(g_flush_only) / sizeof(g_flush_only[0]))

static const bench_scene_t *find_scene(const char *name)
{
    const bench_scene_t *sc = bench_scene_find(name);
    for (size_t i = 0; !sc && i < N_FLUSH_ONLY; i++)
        if (!strcmp(name, g_flush_only[i].name))
            sc = &g_flush_only[i];
    return sc;
}

static void print_flush(const flush_row_t *rows, size_t n)
{
    printf(
        "\n  Flush simulation: %d frames per scene after %d full-copy "
        "frames, a display of\n  1 or 2 pages, the framebuffer cleared every "
        "frame. Bytes are modeled; no\n  transport was timed. Stale = pixels "
        "of the shown page that differ from the frame.\n",
        FLUSH_FRAMES, FLUSH_WARMUP);
    printf("\n  Bytes copied per frame (KiB)\n  %-10s", "scene");
    for (size_t k = 0; k < N_POLICIES; k++)
        printf(" %14s", g_policies[k].name);
    printf("\n");
    for (size_t i = 0; i < n; i++) {
        printf("  %-10s", rows[i].scene);
        for (size_t k = 0; k < N_POLICIES; k++)
            printf(" %14.1f", rows[i].bytes[k] / 1024.);
        printf("\n");
    }
    printf("\n  Stale pixels per frame (frames with any, of %d)\n  %-10s",
           FLUSH_FRAMES, "scene");
    for (size_t k = 0; k < N_POLICIES; k++)
        printf(" %14s", g_policies[k].name);
    printf("\n");
    for (size_t i = 0; i < n; i++) {
        printf("  %-10s", rows[i].scene);
        for (size_t k = 0; k < N_POLICIES; k++) {
            char cell[32];
            snprintf(cell, sizeof(cell), "%.0f (%d)", rows[i].stale_px[k],
                     rows[i].stale_frames[k]);
            printf(" %14s", cell);
        }
        printf("\n");
    }
}

static void print_flush_csv(const flush_row_t *rows, size_t n)
{
    for (size_t i = 0; i < n; i++)
        for (size_t k = 0; k < N_POLICIES; k++) {
            printf("%s,flush,bytes %s,%.6g\n", rows[i].scene,
                   g_policies[k].name, rows[i].bytes[k]);
            printf("%s,flush,stale_px %s,%.6g\n", rows[i].scene,
                   g_policies[k].name, rows[i].stale_px[k]);
            printf("%s,flush,stale_frames %s,%d\n", rows[i].scene,
                   g_policies[k].name, rows[i].stale_frames[k]);
        }
}

/* Buffered rendering (ports/port-cmd.h)
 *
 * What recording a frame costs in RAM and time, against drawing it directly,
 * and what replaying it in 20-row RGB565 bands costs, with and without the row
 * extents that let a band skip commands that cannot reach it. Every replay is
 * checked against the direct frame; bands are timed with their clear.
 */

#define BUF_WARMUP 4
#define BUF_FRAMES 40
#define BUF_BAND_ROWS 20
#define BUF_COMMANDS (1u << 17)
#define BUF_CLIPS 512u
#define BUF_TEXT (1u << 16)

typedef struct {
    const char *scene;
    uint32_t commands, clips, text_bytes; /* peak of a frame */
    uint32_t merged;                      /* commands the box merge removes */
    size_t cmd_bytes;                     /* storage those use */
    size_t extent_bytes;   /* the row extents of those commands, more */
    size_t band_bytes;     /* one RGB565 band */
    double direct_ns;      /* the UI drawing into the framebuffer */
    double record_ns;      /* the UI recording */
    double replay_ns;      /* one replay into the framebuffer */
    double band_ns;        /* a replay in bands, every command walked */
    double band_ext_ns;    /* the same with the extents */
    double walk, walk_ext; /* commands called per frame, over all the bands */
    bool ok;
} buffered_row_t;

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *) a, y = *(const double *) b;
    return (x > y) - (x < y);
}

static double median_of(double *v, size_t n)
{
    qsort(v, n, sizeof(*v), cmp_double);
    return v[n / 2];
}

/* The band surface, and the frame its bands are copied into when replays are
 * compared (NULL when they are timed)
 */
typedef struct {
    iui_sw_surface_t *band;
    uint8_t *frame;
} buffered_sink_t;

static bool buffered_band_begin(int y0, int rows, void *user)
{
    iui_sw_surface_t *band = ((buffered_sink_t *) user)->band;
    if (!iui_sw_surface_set_band(band, y0, rows))
        return false;
    iui_sw_surface_begin(band, SETUP_BG);
    return true;
}

static bool buffered_band_copy(int y0, int rows, void *user)
{
    buffered_sink_t *k = (buffered_sink_t *) user;
    memcpy(k->frame + (size_t) y0 * (size_t) k->band->raster.stride_bytes,
           k->band->pixels,
           (size_t) rows * (size_t) k->band->raster.stride_bytes);
    return true;
}

static bool buffered_scene(const bench_scene_t *sc, buffered_row_t *row)
{
    memset(row, 0, sizeof(*row));
    row->scene = sc->name;
    iui_sw_surface_t full = {0}, band = {0};
    iui_cmd_t *cmds = calloc(BUF_COMMANDS, sizeof(*cmds));
    iui_cmd_clip_t *clips = calloc(BUF_CLIPS, sizeof(*clips));
    char *text = calloc(BUF_TEXT, 1);
    uint16_t (*extents)[2] = calloc(BUF_COMMANDS, sizeof(*extents));
    void *mem_d = malloc(g_mem_size), *mem_r = malloc(g_mem_size);
    uint8_t *ref = NULL, *frame_a = NULL, *frame_b = NULL;
    double samples[5][BUF_FRAMES];
    double walk = 0, walk_ext = 0;
    bool ok = false;
    if (!cmds || !clips || !text || !extents || !mem_d || !mem_r ||
        !iui_sw_surface_resize_format(&full, BENCH_SCREEN_W, BENCH_SCREEN_H,
                                      1.f, IUI_PIXEL_ARGB8888) ||
        !iui_sw_surface_resize_band_format(&band, BENCH_SCREEN_W,
                                           BENCH_SCREEN_H, BUF_BAND_ROWS, 1.f,
                                           IUI_PIXEL_RGB565))
        goto out;
    size_t bytes =
        iui_raster_buffer_bytes(BENCH_SCREEN_H, full.raster.stride_bytes);
    size_t band_frame =
        iui_raster_buffer_bytes(BENCH_SCREEN_H, band.raster.stride_bytes);
    ref = malloc(bytes);
    frame_a = malloc(band_frame);
    frame_b = malloc(band_frame);
    if (!ref || !frame_a || !frame_b)
        goto out;

    iui_renderer_t fr, br;
    iui_vector_t fv, bv;
    iui_sw_surface_bind(&full, &fr, &fv);
    iui_sw_surface_bind(&band, &br, &bv);
    iui_cmdbuf_t buf;
    iui_cmdbuf_init(&buf, cmds, BUF_COMMANDS, clips, BUF_CLIPS, text, BUF_TEXT);
    iui_cmdbuf_wrap(&buf, &fr, &fv);
    iui_cmdbuf_set_extents(&buf, extents, 1.f);
    iui_config_t cfg = {.font_height = 14.f,
                        .screen_w = BENCH_SCREEN_W,
                        .screen_h = BENCH_SCREEN_H,
                        .buffer_size = g_mem_size};
    iui_config_t cd = cfg, cr = cfg;
    cd.buffer = mem_d;
    cd.renderer = fr;
    cd.vector = &fv;
    cr.buffer = mem_r;
    cr.renderer = buf.renderer;
    cr.vector = buf.vector_ops;
    iui_context *ud = iui_init(&cd), *ur = iui_init(&cr);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    if (!ud || !ur || !iui_set_renderer_ext(ur, &ext))
        goto out;

    buffered_sink_t timed_sink = {&band, NULL};
    iui_cmdbuf_t plain; /* the same commands, read without the extents */
    for (unsigned i = 0; i < BUF_WARMUP + BUF_FRAMES; i++) {
        unsigned k = i - BUF_WARMUP;
        bool timed = i >= BUF_WARMUP;
        uint64_t t0, t1;

        iui_sw_surface_begin(&full, SETUP_BG);
        t0 = now_ns();
        sc->fn(ud, i);
        t1 = now_ns();
        if (timed)
            samples[0][k] = (double) (t1 - t0);
        memcpy(ref, full.pixels, bytes);

        iui_cmdbuf_reset(&buf);
        t0 = now_ns();
        sc->fn(ur, i);
        t1 = now_ns();
        if (timed)
            samples[1][k] = (double) (t1 - t0);
        if (buf.dropped_total != 0 || iui_get_status(ur) != IUI_OK)
            goto out;

        iui_sw_surface_begin(&full, SETUP_BG);
        t0 = now_ns();
        bool drew = iui_cmdbuf_replay(&buf, &fr, &fv);
        t1 = now_ns();
        if (timed)
            samples[2][k] = (double) (t1 - t0);
        if (!drew || memcmp(ref, full.pixels, bytes) != 0)
            goto out;

        plain = buf;
        plain.rows = NULL;
        t0 = now_ns();
        bool a = iui_cmdbuf_replay_bands(&plain, &br, &bv, BENCH_SCREEN_H,
                                         BUF_BAND_ROWS, buffered_band_begin,
                                         NULL, &timed_sink);
        t1 = now_ns();
        if (timed)
            samples[3][k] = (double) (t1 - t0);
        t0 = now_ns();
        bool b = iui_cmdbuf_replay_bands(&buf, &br, &bv, BENCH_SCREEN_H,
                                         BUF_BAND_ROWS, buffered_band_begin,
                                         NULL, &timed_sink);
        t1 = now_ns();
        if (timed)
            samples[4][k] = (double) (t1 - t0);
        if (!a || !b)
            goto out;

        /* The bands, with and without the extents, make the same frame */
        if (i == BUF_WARMUP) {
            buffered_sink_t ka = {&band, frame_a}, kb = {&band, frame_b};
            if (!iui_cmdbuf_replay_bands(&plain, &br, &bv, BENCH_SCREEN_H,
                                         BUF_BAND_ROWS, buffered_band_begin,
                                         buffered_band_copy, &ka) ||
                !iui_cmdbuf_replay_bands(&buf, &br, &bv, BENCH_SCREEN_H,
                                         BUF_BAND_ROWS, buffered_band_begin,
                                         buffered_band_copy, &kb) ||
                memcmp(frame_a, frame_b, band_frame) != 0)
                goto out;
        }

        if (timed) {
            uint64_t reached = 0;
            for (int y0 = 0; y0 < BENCH_SCREEN_H; y0 += BUF_BAND_ROWS)
                for (uint32_t c = 0; c < buf.cmd_count; c++)
                    reached += iui_cmdbuf_reaches(&buf, c, y0, BUF_BAND_ROWS);
            int bands = (BENCH_SCREEN_H + BUF_BAND_ROWS - 1) / BUF_BAND_ROWS;
            walk += (double) buf.cmd_count * bands;
            walk_ext += (double) reached;
        }
    }
    row->commands = buf.cmd_peak;
    row->clips = buf.clip_peak;
    row->text_bytes = buf.text_peak;
    row->cmd_bytes =
        iui_cmdbuf_bytes(buf.cmd_peak, buf.clip_peak, buf.text_peak);
    row->extent_bytes = iui_cmdbuf_extent_bytes(buf.cmd_peak);
    row->band_bytes =
        iui_raster_buffer_bytes(BUF_BAND_ROWS, band.raster.stride_bytes);
    row->direct_ns = median_of(samples[0], BUF_FRAMES);
    row->record_ns = median_of(samples[1], BUF_FRAMES);
    row->replay_ns = median_of(samples[2], BUF_FRAMES);
    row->band_ns = median_of(samples[3], BUF_FRAMES);
    row->band_ext_ns = median_of(samples[4], BUF_FRAMES);
    row->walk = walk / BUF_FRAMES;
    row->walk_ext = walk_ext / BUF_FRAMES;
    /* The merge pass on the last frame: same pixels, fewer commands */
    row->merged = iui_cmdbuf_merge_boxes(&buf, 1.f);
    iui_sw_surface_begin(&full, SETUP_BG);
    if (!iui_cmdbuf_replay(&buf, &fr, &fv) ||
        memcmp(ref, full.pixels, bytes) != 0)
        goto out;
    ok = true;
out:
    row->ok = ok;
    free(cmds);
    free(clips);
    free(text);
    free(extents);
    free(mem_d);
    free(mem_r);
    free(ref);
    free(frame_a);
    free(frame_b);
    iui_sw_surface_free(&full);
    iui_sw_surface_free(&band);
    return ok;
}

static void print_buffered(const buffered_row_t *rows, size_t n)
{
    double band_kib = n ? (double) rows[0].band_bytes / 1024. : 0.;
    printf(
        "\n  Buffered rendering: command RAM and time per frame, drawn "
        "directly or\n  recorded and replayed (%d frames, median). merged is "
        "what the box merge "
        "pass\n  removes from the frame's commands, pixels unchanged. Bands "
        "are "
        "%d-row RGB565 (%.2f KiB) and\n  timed with their clear; 'ext' skips "
        "commands by row extents (+%zu bytes a\n  command). Replays are "
        "checked against the direct frame, the bands with and\n  without "
        "extents against each other; record is the UI alone.\n",
        BUF_FRAMES, BUF_BAND_ROWS, band_kib, iui_cmdbuf_extent_bytes(1));
    printf("\n  %-10s %7s %7s %6s %6s %9s %9s | %9s %9s %9s\n", "scene", "cmds",
           "merged", "clips", "text B", "cmd KiB", "+ext KiB", "direct us",
           "record us", "replay us");
    for (size_t i = 0; i < n; i++)
        printf("  %-10s %7u %7u %6u %6u %9.1f %9.1f | %9.0f %9.0f %9.0f\n",
               rows[i].scene, rows[i].commands, rows[i].merged, rows[i].clips,
               rows[i].text_bytes, (double) rows[i].cmd_bytes / 1024.,
               (double) rows[i].extent_bytes / 1024., rows[i].direct_ns / 1e3,
               rows[i].record_ns / 1e3, rows[i].replay_ns / 1e3);
    printf("\n  %-10s %10s %10s %9s | %9s %9s %7s\n", "scene", "walked",
           "walked ext", "skipped", "band us", "ext us", "speedup");
    for (size_t i = 0; i < n; i++)
        printf("  %-10s %10.0f %10.0f %8.1f%% | %9.0f %9.0f %6.2fx\n",
               rows[i].scene, rows[i].walk, rows[i].walk_ext,
               rows[i].walk > 0 ? 100. * (1. - rows[i].walk_ext / rows[i].walk)
                                : 0.,
               rows[i].band_ns / 1e3, rows[i].band_ext_ns / 1e3,
               rows[i].band_ext_ns > 0 ? rows[i].band_ns / rows[i].band_ext_ns
                                       : 0.);
}

static void print_buffered_csv(const buffered_row_t *rows, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        const buffered_row_t *r = &rows[i];
        printf("%s,buffered,commands,%u\n", r->scene, r->commands);
        printf("%s,buffered,merged,%u\n", r->scene, r->merged);
        printf("%s,buffered,clips,%u\n", r->scene, r->clips);
        printf("%s,buffered,text_bytes,%u\n", r->scene, r->text_bytes);
        printf("%s,buffered,cmd_bytes,%zu\n", r->scene, r->cmd_bytes);
        printf("%s,buffered,extent_bytes,%zu\n", r->scene, r->extent_bytes);
        printf("%s,buffered,band_bytes,%zu\n", r->scene, r->band_bytes);
        printf("%s,buffered,direct_ns,%.0f\n", r->scene, r->direct_ns);
        printf("%s,buffered,record_ns,%.0f\n", r->scene, r->record_ns);
        printf("%s,buffered,replay_ns,%.0f\n", r->scene, r->replay_ns);
        printf("%s,buffered,band_ns,%.0f\n", r->scene, r->band_ns);
        printf("%s,buffered,band_ext_ns,%.0f\n", r->scene, r->band_ext_ns);
        printf("%s,buffered,walked,%.0f\n", r->scene, r->walk);
        printf("%s,buffered,walked_ext,%.0f\n", r->scene, r->walk_ext);
    }
}

/* Per-pixel format dispatch: the same blend of a translucent color into a row,
 * once through iui_raster_blend(), which tests the context's pixel format for
 * every pixel in the source, and once through the blend function of that
 * format, which the compiler can inline and vectorize. (A compiler may hoist
 * the test out of the loop; the table shows what it made of it.) Paired rows
 * for ARGB8888 and RGB565; the results must agree.
 */
#define FMT_ROW_PX 480
#define FMT_ROWS 2000
#define FMT_COLOR 0x80336699u

typedef struct {
    const char *name;             /* format */
    double runtime_ns, direct_ns; /* per pixel, median of REPEATS */
    bool same;                    /* both paths wrote the same pixels */
} format_row_t;

/* Fill @row with a pattern the blend changes and the compiler cannot predict */
static void format_prepare(iui_pixel_format_t fmt, void *row)
{
    for (int x = 0; x < FMT_ROW_PX; x++) {
        uint32_t v = 0xFF000000u | (uint32_t) (x * 2654435761u);
        if (fmt == IUI_PIXEL_RGB565)
            ((uint16_t *) row)[x] = iui_rgb565_encode(v);
        else
            ((uint32_t *) row)[x] = v;
    }
}

static void format_blend_direct(iui_pixel_format_t fmt,
                                void *row,
                                uint32_t color)
{
    if (fmt == IUI_PIXEL_RGB565) {
        uint16_t *px = row;
        for (int x = 0; x < FMT_ROW_PX; x++)
            px[x] = iui_blend_pixel_rgb565(px[x], color);
    } else {
        uint32_t *px = row;
        for (int x = 0; x < FMT_ROW_PX; x++)
            px[x] = iui_blend_pixel(px[x], color);
    }
}

static void format_blend_runtime(const iui_raster_ctx_t *r,
                                 void *row,
                                 uint32_t color)
{
    for (int x = 0; x < FMT_ROW_PX; x++)
        iui_raster_blend(r, row, x, color);
}

/* The color of row @i: two alternate, so the row does not settle on one value
 */
static uint32_t format_color(int i)
{
    return i & 1 ? FMT_COLOR : 0x80996633u;
}

static bool format_measure(iui_pixel_format_t fmt, format_row_t *out)
{
    /* Rows of either format, each read back as the type it was written as */
    static union {
        uint32_t argb[FMT_ROW_PX];
        uint16_t rgb[FMT_ROW_PX];
    } fb, ref;
    iui_raster_ctx_t r;
    if (!iui_raster_setup_format(&r, &fb, FMT_ROW_PX, 1, 0, fmt))
        return false;
    double runtime[REPEATS], direct[REPEATS];
    bool same = true;
    for (int rep = 0; rep < REPEATS; rep++) {
        format_prepare(fmt, &fb);
        format_prepare(fmt, &ref);
        uint64_t t0 = now_ns();
        for (int i = 0; i < FMT_ROWS; i++)
            format_blend_runtime(&r, &fb, format_color(i));
        runtime[rep] = (double) (now_ns() - t0) / (FMT_ROWS * FMT_ROW_PX);
        t0 = now_ns();
        for (int i = 0; i < FMT_ROWS; i++)
            format_blend_direct(fmt, &ref, format_color(i));
        direct[rep] = (double) (now_ns() - t0) / (FMT_ROWS * FMT_ROW_PX);
        /* Reading the result also keeps the direct loop from being dropped */
        same = same &&
               !memcmp(&fb, &ref, (size_t) FMT_ROW_PX * iui_pixel_bytes(fmt));
    }
    out->name = fmt == IUI_PIXEL_RGB565 ? "rgb565" : "argb8888";
    out->same = same;
    out->runtime_ns = median_of(runtime, REPEATS);
    out->direct_ns = median_of(direct, REPEATS);
    return true;
}

static void print_format(const format_row_t *rows, size_t n)
{
    if (!n)
        return;
    printf(
        "\n  Pixel format dispatch: a translucent blend of %d pixels, %d "
        "rows,\n  through iui_raster_blend() (format tested per pixel) and "
        "through the blend\n  function of the format; ns per pixel, median "
        "of %d.\n",
        FMT_ROW_PX, FMT_ROWS, REPEATS);
    printf("\n  %-10s %12s %12s %8s\n", "format", "runtime ns", "direct ns",
           "ratio");
    for (size_t i = 0; i < n; i++)
        printf("  %-10s %12.2f %12.2f %7.2fx\n", rows[i].name,
               rows[i].runtime_ns, rows[i].direct_ns,
               rows[i].direct_ns > 0 ? rows[i].runtime_ns / rows[i].direct_ns
                                     : 0.);
}

static void print_format_csv(const format_row_t *rows, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        printf("format,%s,runtime_ns_px,%.3f\n", rows[i].name,
               rows[i].runtime_ns);
        printf("format,%s,direct_ns_px,%.3f\n", rows[i].name,
               rows[i].direct_ns);
    }
}

static void usage(const char *argv0)
{
    fprintf(stderr,
            "usage: %s [--csv] [--scene NAME] [--frames N] [--list]\n"
            "  --csv        print CSV (scene,mode,metric,value) instead of "
            "tables\n"
            "  --scene NAME run one scene (and, for 'live', its modes) and "
            "report the\n"
            "               process peak RSS; use a fresh process per scene\n"
            "  --frames N   measured frames per run, at least %d (default "
            "%d)\n"
            "  --list       list the scene names\n",
            argv0, MIN_FRAMES, DEFAULT_FRAMES);
}

int main(int argc, char **argv)
{
    bool csv = false;
    const char *only = NULL;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--csv")) {
            csv = true;
        } else if (!strcmp(argv[i], "--scene") && i + 1 < argc) {
            only = argv[++i];
            if (!find_scene(only)) {
                fprintf(stderr, "unknown scene '%s'\n", only);
                return 2;
            }
        } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            char *end;
            errno = 0;
            long v = strtol(argv[++i], &end, 10);
            if (errno || *end || v < MIN_FRAMES || v > 1000000) {
                fprintf(stderr, "--frames needs %d..1000000\n", MIN_FRAMES);
                return 2;
            }
            g_frames = (int) v;
        } else if (!strcmp(argv[i], "--list")) {
            for (size_t k = 0; k < bench_scene_count(); k++)
                puts(bench_scene_at(k)->name);
            for (size_t k = 0; k < N_FLUSH_ONLY; k++)
                puts(g_flush_only[k].name);
            return 0;
        } else {
            usage(argv[0]);
            return 2;
        }
    }

    bench_scenes_init();
    if (!bench_scenes_check())
        return 1;
    for (size_t i = 0; i < N_FLUSH_ONLY; i++)
        if (!bench_scene_preflight(&g_flush_only[i]))
            return 1;

    g_mem_size = iui_min_memory_size();
    g_mem = malloc(g_mem_size);
    g_fb = malloc((size_t) PIXELS * sizeof(*g_fb));
    g_prev = malloc((size_t) PIXELS * sizeof(*g_prev));
    perf_open();
    g_samples = malloc((size_t) g_frames * sizeof(*g_samples));
    size_t cap = bench_scene_count() + 4;
    row_t *rows = calloc(cap, sizeof(*rows));
    if (!g_mem || !g_fb || !g_prev || !g_samples || !rows) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }

    size_t n = 0;
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        if (only && strcmp(only, sc->name))
            continue;
        if (!measure_row(sc, "steady", &rows[n++]))
            return 1;
    }
    size_t n_scenes = n;

    if (!only || !strcmp(only, "live")) {
        static const struct {
            const char *name;
            bench_live_mode_t mode;
        } modes[] = {{"idle", BENCH_LIVE_IDLE},
                     {"one", BENCH_LIVE_ONE},
                     {"subset", BENCH_LIVE_SUBSET},
                     {"full", BENCH_LIVE_FULL}};
        for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
            bench_live_set_mode(modes[i].mode);
            if (!measure_row(bench_scene_find("live"), modes[i].name,
                             &rows[n++]))
                return 1;
        }
        bench_live_set_mode(BENCH_LIVE_SUBSET);
    }

    /* Flush simulation: every scene, then those made for it */
    size_t n_flush = 0;
    flush_row_t *flush =
        calloc(bench_scene_count() + N_FLUSH_ONLY, sizeof(*flush));
    if (!flush) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    for (size_t i = 0; i < bench_scene_count() + N_FLUSH_ONLY; i++) {
        const bench_scene_t *sc = i < bench_scene_count()
                                      ? bench_scene_at(i)
                                      : &g_flush_only[i - bench_scene_count()];
        if (only && strcmp(only, sc->name))
            continue;
        if (!flush_scene(sc, &flush[n_flush++]))
            return 1;
    }

    /* Buffered rendering: the scenes of the timed tables */
    size_t n_buf = 0;
    buffered_row_t *buffered = calloc(bench_scene_count(), sizeof(*buffered));
    if (!buffered) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        if (only && strcmp(only, sc->name))
            continue;
        if (!buffered_scene(sc, &buffered[n_buf++])) {
            fprintf(stderr, "buffered rendering failed on scene %s\n",
                    sc->name);
            return 1;
        }
    }

    format_row_t formats[2];
    const size_t n_formats = only ? 0 : 2; /* a single scene skips them */
    const iui_pixel_format_t format_ids[2] = {IUI_PIXEL_ARGB8888,
                                              IUI_PIXEL_RGB565};
    for (size_t i = 0; i < n_formats; i++)
        if (!format_measure(format_ids[i], &formats[i])) {
            fprintf(stderr, "format dispatch benchmark: bad setup\n");
            return 1;
        }

    double timer_ns = timer_overhead_ns();
    long rss = peak_rss_kib();

    if (csv) {
        print_config(stdout, "# ", g_mem_size);
        printf("# timer_overhead_ns: %.0f\n", timer_ns);
        if (rss >= 0)
            printf("# peak_rss_kib: %ld\n", rss);
        print_csv(rows, n);
        print_flush_csv(flush, n_flush);
        print_buffered_csv(buffered, n_buf);
        print_format_csv(formats, n_formats);
    } else {
        printf(
            "==============================================================="
            "===\n libiui Software Rasterizer Benchmark\n");
        print_config(stdout, " ", g_mem_size);
        printf(" timer overhead: %.0f ns per frame sample\n", timer_ns);
        printf(
            "==============================================================="
            "===\n");
        for (size_t i = 0; i < n_scenes; i++)
            printf("  %-10s %s\n", rows[i].scene,
                   bench_scene_find(rows[i].scene)->title);
        if (n)
            print_tables(rows, n, n_scenes);
        print_flush(flush, n_flush);
        print_buffered(buffered, n_buf);
        print_format(formats, n_formats);
        printf("\n  Peak RSS of this process (ru_maxrss): %ld KiB%s\n", rss,
               only ? "" : " (all scenes; use --scene NAME for one)");
    }

    int bad = 0;
    for (size_t i = 0; i < n_formats; i++)
        if (!formats[i].same) {
            fprintf(stderr, "format dispatch: %s paths differ\n",
                    formats[i].name);
            bad++;
        }
    for (size_t i = 0; i < n; i++)
        bad += !rows[i].counts_match || rows[i].real.checksum_unstable;

    /* A full copy, and the documented two-page flush (this frame's ink bounds
     * and those of the two frames before), must equal a full redraw after every
     * frame, or the model or the documentation is wrong. The other policies are
     * measured, not gated.
     */
    for (size_t i = 0; i < n_flush; i++)
        for (size_t k = 0; k < N_POLICIES; k++)
            bad += g_policies[k].gated && flush[i].stale_frames[k] != 0;
    free(buffered);
    return bad ? 1 : 0;
}
