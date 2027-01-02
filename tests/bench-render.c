/*
 * Rendering Benchmark
 *
 * Profiles the rendering pipeline under realistic application workloads. Uses a
 * simulated backend with per-call costs that model real hardware:
 *
 *   draw_box   : pixel fill proportional to area
 *   draw_text  : glyph rasterization (area per character)
 *   text_width : character map and kerning pair binary searches per glyph
 *   set_clip   : GPU scissor state change
 *
 * The scenes are shared with bench-raster and defined in bench-scenes.c. The
 * vector scene is skipped here: the simulated backend has no vector primitives.
 *
 * Build and run with 'make bench'.
 */

/* clock_gettime() and struct timespec are POSIX, hidden by -std=c99 */
#define _POSIX_C_SOURCE 199309L

#include "bench-scenes.h"
#include "common.h"

#include <time.h>

/* high-resolution timer */
static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t) ts.tv_sec * 1000000000ULL + (uint64_t) ts.tv_nsec;
}

/* benchmark parameters */
#define SCREEN_W BENCH_SCREEN_W
#define SCREEN_H BENCH_SCREEN_H
#define FRAMES 5000
#define WARMUP 300
#define RUNS 3

/* simulated backend */
static volatile uint64_t g_pixels;
static volatile int g_draws;
static volatile int g_clips;
static volatile int g_tmeas;

static void sim_draw_box(iui_rect_t r, float radius, uint32_t color, void *user)
{
    (void) radius;
    (void) color;
    (void) user;
    uint64_t area = (uint64_t) (r.width > 0 ? r.width : 0) *
                    (uint64_t) (r.height > 0 ? r.height : 0);
    g_pixels += area;
    g_draws++;
}

static void sim_set_clip(uint16_t x0,
                         uint16_t y0,
                         uint16_t x1,
                         uint16_t y1,
                         void *user)
{
    (void) x0;
    (void) y0;
    (void) x1;
    (void) y1;
    (void) user;
    g_clips++;
}

static void sim_draw_text(float x,
                          float y,
                          const char *text,
                          uint32_t color,
                          void *user)
{
    (void) x;
    (void) y;
    (void) color;
    (void) user;
    g_pixels += (uint64_t) strlen(text) * 80;
    g_draws++;
}

/* Font shaping simulation.
 *
 * Models the per-glyph work of a raster font backend that measures without a
 * glyph cache of its own, as an SDL_ttf or FreeType measure does: a binary
 * search of the character map for the glyph index, then a binary search of the
 * kerning pair table. That puts a call at a few hundred nanoseconds for a short
 * label, above the cost of a text cache lookup, as it is for a real backend; a
 * single table read per glyph would be cheaper than the cache and hide its
 * effect. The volatile tables keep the compiler from folding the work away.
 */
#define SIM_CMAP_SIZE 512
#define SIM_KERN_PAIRS 1024

static volatile uint32_t g_cmap_codes[SIM_CMAP_SIZE];
static volatile float g_glyph_advances[SIM_CMAP_SIZE];
static volatile uint32_t g_kern_keys[SIM_KERN_PAIRS];
static volatile float g_kern_values[SIM_KERN_PAIRS];

static void init_font_tables(void)
{
    /* Sorted codepoints: ASCII first, then a sparse run of other scripts */
    for (int i = 0; i < SIM_CMAP_SIZE; i++) {
        g_cmap_codes[i] = i < 128 ? (uint32_t) i : 128u + (uint32_t) i * 37u;
        g_glyph_advances[i] = 6.f + (float) (i % 5);
    }
    /* Sorted (left glyph << 16 | right glyph) keys */
    for (int i = 0; i < SIM_KERN_PAIRS; i++) {
        g_kern_keys[i] =
            (uint32_t) (i / 32 + 32) << 16 | (uint32_t) (i % 32 + 64);
        g_kern_values[i] = -0.5f + (float) (i % 7) * 0.1f;
    }
}

static int sim_glyph_index(uint32_t cp)
{
    int lo = 0, hi = SIM_CMAP_SIZE - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t code = g_cmap_codes[mid];
        if (code == cp)
            return mid;
        if (code < cp)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0; /* .notdef */
}

static float sim_kerning(int left, int right)
{
    uint32_t key = (uint32_t) left << 16 | (uint32_t) right;
    int lo = 0, hi = SIM_KERN_PAIRS - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t k = g_kern_keys[mid];
        if (k == key)
            return g_kern_values[mid];
        if (k < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0.f;
}

static float sim_text_width(const char *text, void *user)
{
    (void) user;
    g_tmeas++;
    float w = 0.f;
    int prev = -1;
    for (const unsigned char *p = (const unsigned char *) text; *p; p++) {
        int glyph = sim_glyph_index(*p);
        w += g_glyph_advances[glyph];
        if (prev >= 0)
            w += sim_kerning(prev, glyph);
        prev = glyph;
    }
    return w;
}

/* bench harness */
typedef struct {
    double us_per_frame;
    int draws_per_frame;
    int clips_per_frame;
    int tmeas_per_frame;
} bench_result_t;

/* Run benchmark, return median of RUNS iterations */
static bench_result_t bench_run(iui_context *ctx, bench_scene_fn fn)
{
    double results[RUNS];

    for (int run = 0; run < RUNS; run++) {
        for (int i = 0; i < WARMUP; i++)
            fn(ctx, (unsigned) i);

        g_pixels = 0;
        g_draws = 0;
        g_clips = 0;
        g_tmeas = 0;

        uint64_t start = now_ns();
        for (int i = 0; i < FRAMES; i++)
            fn(ctx, (unsigned) (WARMUP + i));
        uint64_t elapsed = now_ns() - start;
        results[run] = (double) elapsed / (double) FRAMES / 1e3;
    }

    /* Simple sort for median */
    for (int i = 0; i < RUNS - 1; i++)
        for (int j = i + 1; j < RUNS; j++)
            if (results[j] < results[i]) {
                double tmp = results[i];
                results[i] = results[j];
                results[j] = tmp;
            }

    bench_result_t r;
    r.us_per_frame = results[RUNS / 2]; /* median */
    r.draws_per_frame = g_draws / FRAMES;
    r.clips_per_frame = g_clips / FRAMES;
    r.tmeas_per_frame = g_tmeas / FRAMES;
    return r;
}

static void print_header(const char *scene)
{
    printf("\n  %s\n  ", scene);
    for (int i = 0; scene[i]; i++)
        putchar('-');
    putchar('\n');
}

static void print_row(const char *label, bench_result_t r)
{
    printf("  %-36s %6.1f us/frame  %3d draws  %3d clips  %3d tmeas\n", label,
           r.us_per_frame, r.draws_per_frame, r.clips_per_frame,
           r.tmeas_per_frame);
}

static void print_pct(const char *label, double base_us, double test_us)
{
    double pct = (test_us - base_us) / base_us * 100.0;
    printf("    %-32s %+6.1f%%\n", label, pct);
}

/* per-scene benchmark */
static void bench_scene(const char *title, bench_scene_fn fn, iui_context *ctx)
{
    print_header(title);

    iui_ink_bounds_enable(ctx, false);
    iui_text_cache_enable(ctx, false);
    bench_result_t base = bench_run(ctx, fn);
    print_row("baseline (all opts OFF)", base);

    iui_ink_bounds_enable(ctx, true);
    iui_text_cache_enable(ctx, false);
    bench_result_t ink = bench_run(ctx, fn);
    print_row("ink-bounds ON", ink);

    iui_ink_bounds_enable(ctx, false);
    iui_text_cache_enable(ctx, true);
    bench_result_t tc = bench_run(ctx, fn);
    print_row("text-cache ON", tc);

    iui_ink_bounds_enable(ctx, true);
    iui_text_cache_enable(ctx, true);
    bench_result_t both = bench_run(ctx, fn);
    print_row("all opts ON", both);

    printf("\n");
    print_pct("ink-bounds overhead:", base.us_per_frame, ink.us_per_frame);
    print_pct("text-cache effect:", base.us_per_frame, tc.us_per_frame);
    print_pct("combined:", base.us_per_frame, both.us_per_frame);
}

/* ink-bounds & text cache analysis */
static void analyze_ink_bounds(iui_context *ctx,
                               bench_scene_fn fn,
                               const char *name)
{
    iui_ink_bounds_enable(ctx, true);
    fn(ctx, 0);
    iui_rect_t b;
    float total = (float) SCREEN_W * (float) SCREEN_H;
    if (iui_ink_bounds_get(ctx, &b)) {
        float dirty = b.width * b.height;
        float pct = dirty / total * 100.f;
        printf("    %-18s (%.0f,%.0f) %.0fx%.0f = %5.1f%%", name, b.x, b.y,
               b.width, b.height, pct);
        if (pct < 99.f)
            printf(" -> %.1f%% blit saved", 100.f - pct);
        printf("\n");
    }
    iui_ink_bounds_enable(ctx, false);
}

static void analyze_text_cache(iui_context *ctx,
                               bench_scene_fn fn,
                               const char *name)
{
    /* Measure WITHOUT cache: count raw text_width calls */
    iui_text_cache_enable(ctx, false);
    g_tmeas = 0;
    for (int i = 0; i < 100; i++)
        fn(ctx, (unsigned) i);
    int raw_calls = g_tmeas;

    /* Measure WITH cache: count backend calls that survive */
    iui_text_cache_enable(ctx, true);
    iui_text_cache_clear(ctx);
    g_tmeas = 0;
    for (int i = 0; i < 100; i++)
        fn(ctx, (unsigned) i);
    int cached_calls = g_tmeas;

    int hits, misses;
    iui_text_cache_stats(ctx, &hits, &misses);
    int total = hits + misses;
    float rate = total > 0 ? (float) hits / (float) total * 100.f : 0.f;

    int saved = raw_calls - cached_calls;
    float save_pct =
        raw_calls > 0 ? (float) saved / (float) raw_calls * 100.f : 0.f;

    printf(
        "    %-18s %4d calls/frame -> %d with cache (%.1f%% eliminated, "
        "%.1f%% hit rate)\n",
        name, raw_calls / 100, cached_calls / 100, save_pct, rate);
    iui_text_cache_enable(ctx, false);
}

int main(void)
{
    init_font_tables();
    bench_scenes_init();
    if (!bench_scenes_check())
        return 1;

    static union {
        uint8_t buf[65536];
        void *align;
    } mem;

    iui_renderer_t renderer = {
        .draw_box = sim_draw_box,
        .set_clip_rect = sim_set_clip,
        .text_width = sim_text_width,
        .draw_text = sim_draw_text,
    };
    iui_config_t cfg = {
        .buffer = mem.buf,
        .buffer_size = sizeof(mem.buf),
        .renderer = renderer,
        .font_height = 14.f,
    };
    iui_context *ctx = iui_init(&cfg);
    if (!ctx) {
        fprintf(stderr, "iui_init failed\n");
        return 1;
    }

    printf(
        "==================================================================\n");
    printf(" libiui Rendering Benchmark\n");
    printf(" Screen: %dx%d  Frames: %d  Runs: %d (median)\n", SCREEN_W,
           SCREEN_H, FRAMES, RUNS);
    printf(
        "==================================================================\n");

    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        if (!sc->needs_vector)
            bench_scene(sc->title, sc->fn, ctx);
    }

    /* Ink-bounds coverage */
    print_header("Ink-Bounds Coverage");
    analyze_ink_bounds(ctx, bench_scene_find("settings")->fn, "Settings");
    analyze_ink_bounds(ctx, bench_scene_find("dashboard")->fn, "Dashboard");
    analyze_ink_bounds(ctx, bench_scene_find("form")->fn, "Form");
    analyze_ink_bounds(ctx, bench_scene_find("dialog")->fn, "Dialog");

    /* Text cache effectiveness */
    print_header("Text Cache Effectiveness (100 frames)");
    analyze_text_cache(ctx, bench_scene_find("settings")->fn, "Settings");
    analyze_text_cache(ctx, bench_scene_find("dashboard")->fn, "Dashboard");
    analyze_text_cache(ctx, bench_scene_find("form")->fn, "Form");
    analyze_text_cache(ctx, bench_scene_find("dialog")->fn, "Dialog");
    analyze_text_cache(ctx, bench_scene_find("mixed")->fn, "Mixed");
    analyze_text_cache(ctx, bench_scene_find("table")->fn, "Table");

    /* Backend cost model: estimates real-world savings from ink-bounds partial
     * blit + text cache. Based on measured pixel counts and text_width call
     * counts from the scenes above.
     */
    print_header("Estimated Backend Savings");
    {
        const double blit_us_per_pixel = 1.0 / 2.5; /* 0.4 us per pixel */
        const double tw_us_per_call = 5.0;          /* 5 us per text_width */
        double full_blit_us =
            (double) SCREEN_W * (double) SCREEN_H * blit_us_per_pixel;

        bench_scene_fn scenes[] = {
            bench_scene_find("settings")->fn,
            bench_scene_find("dashboard")->fn,
            bench_scene_find("form")->fn,
            bench_scene_find("dialog")->fn,
        };
        const char *names[] = {"Settings", "Dashboard", "Form", "Dialog"};

        for (int s = 0; s < 4; s++) {
            /* Measure ink-bounds region */
            iui_ink_bounds_enable(ctx, true);
            iui_text_cache_enable(ctx, false);
            g_tmeas = 0;
            scenes[s](ctx, 0);
            int raw_tw = g_tmeas;

            iui_rect_t bounds;
            double partial_blit_us = full_blit_us;
            float coverage = 100.f;
            if (iui_ink_bounds_get(ctx, &bounds)) {
                double dirty = (double) bounds.width * (double) bounds.height;
                partial_blit_us = dirty * blit_us_per_pixel;
                coverage =
                    (float) (dirty / ((double) SCREEN_W * (double) SCREEN_H) *
                             100.0);
            }

            /* Measure cached text_width calls */
            iui_text_cache_enable(ctx, true);
            iui_text_cache_clear(ctx);
            g_tmeas = 0;
            scenes[s](ctx, 0); /* prime cache */
            g_tmeas = 0;
            scenes[s](ctx, 0); /* steady state */
            int cached_tw = g_tmeas;
            iui_ink_bounds_enable(ctx, false);
            iui_text_cache_enable(ctx, false);

            double blit_save_us = full_blit_us - partial_blit_us;
            double tw_save_us = (double) (raw_tw - cached_tw) * tw_us_per_call;
            double total_save_us = blit_save_us + tw_save_us;
            double baseline_us =
                full_blit_us + (double) raw_tw * tw_us_per_call;
            double save_pct =
                baseline_us > 0 ? total_save_us / baseline_us * 100.0 : 0.0;

            printf("    %-18s blit: %.0f -> %.0f us (%.0f%% coverage)\n",
                   names[s], full_blit_us, partial_blit_us, (double) coverage);
            printf("    %-18s text_width: %d -> %d calls (%.0f us saved)\n", "",
                   raw_tw, cached_tw, tw_save_us);
            printf("    %-18s total: %.0f us saved/frame (%.1f%% of backend)\n",
                   "", total_save_us, save_pct);
            if (s < 3)
                printf("\n");
        }
    }

    printf(
        "\n=================================================================="
        "\n");
    if (bench_windows_dropped()) {
        fprintf(stderr, "%u window(s) dropped: IUI_MAX_WINDOWS is too small\n",
                bench_windows_dropped());
        return 1;
    }
    return 0;
}
