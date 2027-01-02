/*
 * Software Rasterizer Benchmark
 *
 * Renders the scenes shared with bench-render (bench-scenes.c) through the
 * software rasterizer in ports/port-sw.h into a real 480x800 ARGB framebuffer,
 * as the headless and SDL2 ports do. Where bench-render models a backend,
 * this measures one.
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
 * Usage: bench-raster [--csv] [--scene NAME] [--frames N] [--list]
 * Build and run with 'make bench'. tests/bench-README.md covers pinning a run
 * and comparing two CSV files.
 */

/* clock_gettime() and getrusage() are POSIX, hidden by -std=c99 */
#define _XOPEN_SOURCE 700

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#include "bench-scenes.h"
#include "iui.h"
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

/* Both renderers set exactly the same callbacks, text_width and draw_text
 * NULL, so the library measures and lays out text with the vector font.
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

typedef struct {
    double median_ns, p95_ns;
    double setup_us;        /* iui_init + first frame, cold */
    op_counts_t n;          /* totals over the measured frames */
    op_pixels_t px;         /* same; real runs only */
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
    uint64_t changed = 0, bbox = 0;
    uint32_t checksum = 2166136261u; /* FNV-1a over every measured frame */
    iui_context *ctx = NULL;
    op_counts_t n0 = {0};
    op_pixels_t px0 = {0};
    uint64_t pixels = 0; /* pixels_drawn restarts every frame */

    for (int i = 0; i < WARMUP + g_frames; i++) {
        if (real) {
            iui_raster_clear(&sink.raster, SETUP_BG);
            iui_raster_reset_clip(&sink.raster);
            sink.raster.pixels_drawn = 0;
        }
        bool measured = i >= WARMUP;
        if (i == WARMUP) {
            n0 = sink.n;
            px0 = sink.px;
        }

        uint64_t t0 = now_ns();
        if (i == 0) {
            ctx = iui_init(&cfg);
            if (!ctx) {
                fprintf(stderr, "iui_init failed\n");
                return false;
            }
        }
        sc->fn(ctx, (unsigned) i);
        uint64_t dt = now_ns() - t0;

        if (i == 0)
            r.setup_us = (double) dt / 1e3;
        if (measured) {
            g_samples[i - WARMUP] = dt;
            pixels += sink.raster.pixels_drawn;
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

static bool measure_row(const bench_scene_t *sc, const char *mode, row_t *row)
{
    row->scene = sc->name;
    row->mode = mode;
    if (!measure(sc, false, &row->nop) || !measure(sc, true, &row->real))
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
        csv_row(r, "damage_px", x->changed_px);
        csv_row(r, "damage_frac", x->changed_px / (double) PIXELS);
        csv_row(r, "damage_bbox_px", x->damage_bbox_px);
        csv_row(r, "setup_cpu_us", x->setup_us);
        printf("%s,%s,checksum,%08x\n", r->scene, r->mode, x->checksum);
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
            if (!bench_scene_find(only)) {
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
            return 0;
        } else {
            usage(argv[0]);
            return 2;
        }
    }

    bench_scenes_init();

    g_mem_size = iui_min_memory_size();
    g_mem = malloc(g_mem_size);
    g_fb = malloc((size_t) PIXELS * sizeof(*g_fb));
    g_prev = malloc((size_t) PIXELS * sizeof(*g_prev));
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

    double timer_ns = timer_overhead_ns();
    long rss = peak_rss_kib();

    if (csv) {
        print_config(stdout, "# ", g_mem_size);
        printf("# timer_overhead_ns: %.0f\n", timer_ns);
        if (rss >= 0)
            printf("# peak_rss_kib: %ld\n", rss);
        print_csv(rows, n);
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
        print_tables(rows, n, n_scenes);
        printf("\n  Peak RSS of this process (ru_maxrss): %ld KiB%s\n", rss,
               only ? "" : " (all scenes; use --scene NAME for one)");
    }

    int bad = 0;
    for (size_t i = 0; i < n; i++)
        bad += !rows[i].counts_match || rows[i].real.checksum_unstable;
    return bad ? 1 : 0;
}
