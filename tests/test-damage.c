/*
 * Damage rectangles
 *
 * The table (iui_damage_add, iui_damage_get): clipping and rounding, the first
 * frame, a short output buffer, and a property test of the merge policy for
 * several table sizes. Then the claim the table exists for: a display that is
 * updated only with the damage rectangles of an application that marks them
 * correctly equals a full redraw, byte for byte, after every frame; one that
 * forgets an old extent does not. A repaint limited to the damage leaves every
 * pixel outside it as it was, and a frame with no damage writes nothing.
 */

#include "common.h"
#include "bench-scenes.h"
#include "port-cmd.h"
#include "port-sw.h"

#define SW 160
#define SH 120
#define BG 0xFFFEF7FFu

/* Table */

static uint32_t rng = 7;

static uint32_t rand32(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

/* A context on a small surface, for the table and for the scenes */
typedef struct {
    iui_sw_surface_t s; /* first: the renderer user pointer is the surface */
    int x0, y0, x1, y1; /* repaint limit [x0, x1) x [y0, y1) */
} target_t;

typedef struct {
    target_t t;
    iui_renderer_t r;
    iui_vector_t v;
    void *mem;
    iui_context *ctx;
} rig_t;

/* The library's clip, limited to the target's */
static void target_clip(uint16_t a,
                        uint16_t b,
                        uint16_t c,
                        uint16_t d,
                        void *user)
{
    const target_t *t = user;
    int x0 = a > t->x0 ? a : t->x0, y0 = b > t->y0 ? b : t->y0;
    int x1 = c < t->x1 ? c : t->x1, y1 = d < t->y1 ? d : t->y1;
    x1 = x1 < x0 ? x0 : x1;
    y1 = y1 < y0 ? y0 : y1;
    iui_sw_set_clip_rect((uint16_t) x0, (uint16_t) y0, (uint16_t) x1,
                         (uint16_t) y1, user);
}

static bool rig_open(rig_t *g, float screen_w, float screen_h)
{
    memset(g, 0, sizeof(*g));
    if (!iui_sw_surface_resize(&g->t.s, SW, SH, 1.f))
        return false;
    iui_sw_surface_bind(&g->t.s, &g->r, &g->v);
    g->r.set_clip_rect = target_clip;
    g->r.user = &g->t;
    g->t.x1 = SW;
    g->t.y1 = SH;
    g->mem = malloc(iui_min_memory_size());
    if (!g->mem) {
        iui_sw_surface_free(&g->t.s);
        return false;
    }
    iui_config_t cfg = {.buffer = g->mem,
                        .buffer_size = iui_min_memory_size(),
                        .renderer = g->r,
                        .font_height = 14.f,
                        .vector = &g->v,
                        .screen_w = screen_w,
                        .screen_h = screen_h};
    g->ctx = iui_init(&cfg);
    if (!g->ctx) {
        free(g->mem);
        iui_sw_surface_free(&g->t.s);
        return false;
    }
    return true;
}

static void rig_close(rig_t *g)
{
    free(g->mem);
    iui_sw_surface_free(&g->t.s);
}

static float rect_area(iui_rect_t r)
{
    return r.width * r.height;
}

static iui_rect_t rect(float x, float y, float w, float h)
{
    return (iui_rect_t) {x, y, w, h};
}

static bool rect_eq(iui_rect_t a, iui_rect_t b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width &&
           a.height == b.height;
}

static void test_damage_first_frame_is_full(void)
{
    TEST(damage_first_frame_is_full);
    rig_t g;
    ASSERT_TRUE(rig_open(&g, SW, SH));
    iui_rect_t out[4];
    size_t n = iui_damage_get(g.ctx, out, 4);
    bool ok = n == 1 && rect_eq(out[0], rect(0, 0, SW, SH));
    /* The list is empty once it was taken */
    bool empty = iui_damage_get(g.ctx, out, 4) == 0;
    rig_close(&g);
    ASSERT_TRUE(ok);
    ASSERT_TRUE(empty);
    PASS();
}

static void test_damage_clip_and_round(void)
{
    TEST(damage_clip_and_round);
    rig_t g;
    ASSERT_TRUE(rig_open(&g, SW, SH));
    iui_rect_t out[8];
    iui_damage_get(g.ctx, out, 8);

    /* Outward to whole pixels, and onto the screen */
    iui_damage_add(g.ctx, rect(10.5f, 20.25f, 3.f, 3.f));
    size_t n1 = iui_damage_get(g.ctx, out, 8);
    bool round_ok = n1 == 1 && rect_eq(out[0], rect(10, 20, 4, 4));

    iui_damage_add(g.ctx, rect(-10, -10, 30, 30));
    iui_damage_add(g.ctx, rect(150.f, 110.f, 50, 50));
    size_t n2 = iui_damage_get(g.ctx, out, 8);
    bool clip_ok = n2 == 2;
    for (size_t i = 0; i < n2 && i < 8; i++)
        clip_ok = clip_ok && out[i].x >= 0 && out[i].y >= 0 &&
                  out[i].x + out[i].width <= SW &&
                  out[i].y + out[i].height <= SH;

    /* Empty, off screen and non-finite rectangles are ignored */
    iui_damage_add(g.ctx, rect(5, 5, 0, 10));
    iui_damage_add(g.ctx, rect(5, 5, -4, 10));
    iui_damage_add(g.ctx, rect(SW, 0, 10, 10));
    iui_damage_add(g.ctx, rect(-20, 0, 10, 10));
    iui_damage_add(g.ctx, rect(NAN, 0, 10, 10));
    iui_damage_add(g.ctx, rect(0, 0, INFINITY, 10));
    iui_damage_add(g.ctx, rect(10.5f, 20.f, 0.f, 1.f));
    size_t n3 = iui_damage_get(g.ctx, out, 8);
    /* A sliver marks the pixel it lies in */
    iui_damage_add(g.ctx, rect(10.f, 20.f, 0x1p-30f, 1.f));
    bool sliver = iui_damage_get(g.ctx, out, 8) == 1 &&
                  rect_eq(out[0], rect(10, 20, 1, 1));
    iui_damage_add(NULL, rect(0, 0, 1, 1));
    size_t n4 = iui_damage_get(NULL, out, 8);
    rig_close(&g);
    ASSERT_TRUE(round_ok);
    ASSERT_TRUE(clip_ok);
    ASSERT_TRUE(sliver);
    ASSERT_EQ(n3, 0);
    ASSERT_EQ(n4, 0);
    PASS();
}

static void test_damage_needs_screen_size(void)
{
    TEST(damage_needs_screen_size);
    rig_t g;
    ASSERT_TRUE(rig_open(&g, 0.f, 0.f));
    iui_damage_add(g.ctx, rect(0, 0, 10, 10));
    size_t n = iui_damage_get(g.ctx, NULL, 0);
    rig_close(&g);
    ASSERT_EQ(n, 0);
    PASS();
}

static void test_damage_short_buffer(void)
{
    TEST(damage_short_buffer);
    if (IUI_MAX_DAMAGE_RECTS < 3) { /* three rectangles merge into fewer */
        PASS();
        return;
    }
    rig_t g;
    ASSERT_TRUE(rig_open(&g, SW, SH));
    iui_rect_t out[8];
    iui_damage_get(g.ctx, out, 8);

    /* Three rectangles far apart stay three */
    iui_damage_add(g.ctx, rect(0, 0, 4, 4));
    iui_damage_add(g.ctx, rect(100, 0, 4, 4));
    iui_damage_add(g.ctx, rect(0, 100, 4, 4));
    memset(out, 0, sizeof(out));
    size_t cnt = iui_damage_get(g.ctx, out, 0);
    size_t two = iui_damage_get(g.ctx, out, 2);
    bool wrote_max =
        out[0].width == 4.f && out[1].width == 4.f && out[2].width == 0.f;
    /* Kept, so a larger buffer gets all of them, and then the list is empty */
    size_t all = iui_damage_get(g.ctx, out, 8);
    size_t none = iui_damage_get(g.ctx, out, 8);
    rig_close(&g);
    ASSERT_EQ(cnt, 3);
    ASSERT_EQ(two, 3);
    ASSERT_TRUE(wrote_max);
    ASSERT_EQ(all, 3);
    ASSERT_EQ(none, 0);
    PASS();
}

static void test_damage_merge_policy(void)
{
    TEST(damage_merge_policy);
    iui_rect_t tab[4];
    size_t n = 0;

    /* A covered rectangle is dropped, a covering one replaces */
    iui_damage_insert(tab, &n, 4, rect(10, 10, 10, 10));
    iui_damage_insert(tab, &n, 4, rect(12, 12, 4, 4));
    ASSERT_EQ(n, 1);
    iui_damage_insert(tab, &n, 4, rect(8, 8, 20, 20));
    ASSERT_EQ(n, 1);
    ASSERT_TRUE(rect_eq(tab[0], rect(8, 8, 20, 20)));

    /* Neighbors whose union adds no more than the new one merge */
    n = 0;
    iui_damage_insert(tab, &n, 4, rect(0, 0, 10, 10));
    iui_damage_insert(tab, &n, 4, rect(10, 0, 10, 10));
    ASSERT_EQ(n, 1);
    ASSERT_TRUE(rect_eq(tab[0], rect(0, 0, 20, 10)));

    /* Far apart, they stay apart */
    iui_damage_insert(tab, &n, 4, rect(100, 100, 10, 10));
    ASSERT_EQ(n, 2);

    /* A full table merges the new one into the one it grows least */
    n = 0;
    iui_damage_insert(tab, &n, 2, rect(0, 0, 10, 10));
    iui_damage_insert(tab, &n, 2, rect(100, 100, 10, 10));
    iui_damage_insert(tab, &n, 2, rect(13, 0, 10, 10));
    ASSERT_EQ(n, 2);
    bool joined = false;
    for (size_t i = 0; i < n; i++)
        joined = joined || rect_eq(tab[i], rect(0, 0, 23, 10));
    ASSERT_TRUE(joined);
    PASS();
}

/* After any sequence of adds the table covers every pixel added, holds at most
 * @cap rectangles, none covering another
 */
static bool property_run(size_t cap, float *area_out)
{
    enum { PW = 64, PH = 48 };
    iui_rect_t tab[IUI_MAX_DAMAGE_RECTS > 16 ? IUI_MAX_DAMAGE_RECTS : 16];
    static uint8_t added[PW * PH];
    size_t n = 0;
    memset(added, 0, sizeof(added));
    for (int step = 0; step < 200; step++) {
        int x0 = (int) (rand32() % PW), y0 = (int) (rand32() % PH);
        int w = 1 + (int) (rand32() % 12), h = 1 + (int) (rand32() % 12);
        int x1 = x0 + w > PW ? PW : x0 + w, y1 = y0 + h > PH ? PH : y0 + h;
        iui_damage_insert(
            tab, &n, cap,
            rect((float) x0, (float) y0, (float) (x1 - x0), (float) (y1 - y0)));
        for (int y = y0; y < y1; y++)
            memset(&added[y * PW + x0], 1, (size_t) (x1 - x0));
        if (n > cap || n == 0)
            return false;
        /* The stored rectangles cover every pixel added so far */
        for (int y = 0; y < PH; y++)
            for (int x = 0; x < PW; x++) {
                if (!added[y * PW + x])
                    continue;
                bool hit = false;
                for (size_t i = 0; i < n; i++)
                    hit = hit ||
                          in_rect(&tab[i], (iui_vec2) {(float) x, (float) y});
                if (!hit)
                    return false;
            }
        for (size_t i = 0; i < n; i++)
            for (size_t j = 0; j < n; j++)
                if (i != j && tab[j].x <= tab[i].x && tab[j].y <= tab[i].y &&
                    tab[j].x + tab[j].width >= tab[i].x + tab[i].width &&
                    tab[j].y + tab[j].height >= tab[i].y + tab[i].height)
                    return false;
    }
    float a = 0.f;
    for (size_t i = 0; i < n; i++)
        a += rect_area(tab[i]);
    *area_out = a;
    return true;
}

static void test_damage_property(void)
{
    TEST(damage_property);
    static const size_t caps[] = {1, 2, 3, 8, 16};
    for (size_t k = 0; k < sizeof(caps) / sizeof(caps[0]); k++) {
        float area;
        rng = 12345u + (uint32_t) k;
        ASSERT_TRUE(property_run(caps[k], &area));
    }
    PASS();
}

/* A table of 1 keeps one bounding rectangle: it repaints at least as much */
static void test_damage_single_rect_table(void)
{
    TEST(damage_single_rect_table);
    iui_rect_t one[1], many[8];
    size_t n1 = 0, n8 = 0;
    static const iui_rect_t adds[] = {
        {0, 0, 8, 8}, {100, 0, 8, 8}, {0, 90, 8, 8}, {120, 100, 8, 8}};
    for (size_t i = 0; i < sizeof(adds) / sizeof(adds[0]); i++) {
        iui_damage_insert(one, &n1, 1, adds[i]);
        iui_damage_insert(many, &n8, 8, adds[i]);
    }
    float a1 = 0.f, a8 = 0.f;
    for (size_t i = 0; i < n1; i++)
        a1 += rect_area(one[i]);
    for (size_t i = 0; i < n8; i++)
        a8 += rect_area(many[i]);
    ASSERT_EQ(n1, 1);
    ASSERT_EQ(n8, 4);
    ASSERT_TRUE(rect_eq(one[0], rect(0, 0, 128, 108)));
    ASSERT_TRUE(a1 > 10.f * a8);
    PASS();
}

/* Scenes */

/* What the application shows: a page with a progress bar, a slider and a
 * button, and a dialog at one of three places (idx -1: none)
 */
typedef struct {
    float progress, slider;
    int dlg;
} scene_t;

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
static iui_rect_t dlg_rect(int idx)
{
    return rect((float) (4 + idx * 44), 60.f, 64.f, 40.f);
}

static void scene_draw(rig_t *g, const scene_t *st)
{
    static const char *const names[] = {"dlg0", "dlg1", "dlg2"};
    iui_context *ctx = g->ctx;
    iui_begin_frame(ctx, 0.016f);
    iui_begin_window(ctx, "page", 0, 0, SW, SH, 0);
    iui_progress_linear(ctx, st->progress, 100.f, false);
    float v = st->slider;
    iui_slider(ctx, &v, 0.f, 100.f, 0.f, NULL);
    iui_button(ctx, &(iui_button_options) {.label = "OK"});
    iui_end_window(ctx);
    if (st->dlg >= 0) {
        iui_rect_t d = dlg_rect(st->dlg);
        iui_begin_window(ctx, names[st->dlg], d.x, d.y, d.width, d.height, 0);
        iui_text(ctx, IUI_ALIGN_LEFT, "%s", "Dialog");
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
}

static void limit(rig_t *g, int x0, int y0, int x1, int y1)
{
    g->t.x0 = x0, g->t.y0 = y0, g->t.x1 = x1, g->t.y1 = y1;
    iui_raster_set_clip(&g->t.s.raster, x0, y0, x1, y1);
}

/* A full redraw: cleared, the whole screen */
static void render_full(rig_t *g, const scene_t *st)
{
    limit(g, 0, 0, SW, SH);
    iui_sw_surface_begin(&g->t.s, BG);
    scene_draw(g, st);
}

/* A repaint of [x0, x1) x [y0, y1) only: its pixels cleared, the rest kept */
static void render_limited(rig_t *g,
                           const scene_t *st,
                           int x0,
                           int y0,
                           int x1,
                           int y1)
{
    limit(g, x0, y0, x1, y1);
    iui_path_reset(&g->t.s.path);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            iui_raster_row(&g->t.s.raster, y)[x] = BG;
    scene_draw(g, st);
}
#endif

typedef struct {
    uint32_t px[SW * SH];
} image_t;

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
static void image_grab(image_t *im, const rig_t *g)
{
    for (int y = 0; y < SH; y++)
        memcpy(&im->px[y * SW], iui_raster_row(&g->t.s.raster, y),
               SW * sizeof(uint32_t));
}

static void image_put(rig_t *g, const image_t *im)
{
    for (int y = 0; y < SH; y++)
        memcpy(iui_raster_row(&g->t.s.raster, y), &im->px[y * SW],
               SW * sizeof(uint32_t));
}

static size_t image_diff(const image_t *a, const image_t *b)
{
    size_t n = 0;
    for (int i = 0; i < SW * SH; i++)
        n += a->px[i] != b->px[i];
    return n;
}

/* The display: pixels that only change by copying rectangles of the frame */
static size_t flush(image_t *display,
                    const rig_t *g,
                    const iui_rect_t *r,
                    size_t n)
{
    size_t bytes = 0;
    for (size_t i = 0; i < n; i++) {
        int x0 = (int) r[i].x, y0 = (int) r[i].y, w = (int) r[i].width;
        for (int y = y0; y < y0 + (int) r[i].height; y++)
            memcpy(&display->px[y * SW + x0],
                   iui_raster_row(&g->t.s.raster, y) + x0,
                   (size_t) w * sizeof(uint32_t));
        bytes += (size_t) w * (size_t) r[i].height * sizeof(uint32_t);
    }
    return bytes;
}

/* The bounding box of the pixels that differ, as a rectangle */
static bool image_bbox(const image_t *a, const image_t *b, iui_rect_t *out)
{
    int x0 = SW, y0 = SH, x1 = 0, y1 = 0;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            if (a->px[y * SW + x] != b->px[y * SW + x]) {
                x0 = x < x0 ? x : x0, y0 = y < y0 ? y : y0;
                x1 = x + 1 > x1 ? x + 1 : x1, y1 = y + 1 > y1 ? y + 1 : y1;
            }
    if (x0 >= x1)
        return false;
    *out = rect((float) x0, (float) y0, (float) (x1 - x0), (float) (y1 - y0));
    return true;
}

/* Where a widget draws, as an application would learn it once: the box of the
 * pixels that change with it. @b differs from @a only in that widget.
 */
static bool widget_extent(const scene_t *a, const scene_t *b, iui_rect_t *out)
{
    rig_t g;
    static image_t ia, ib;
    if (!rig_open(&g, SW, SH))
        return false;
    render_full(&g, a);
    image_grab(&ia, &g);
    render_full(&g, a); /* a second frame, for windows that settle */
    render_full(&g, b);
    image_grab(&ib, &g);
    rig_close(&g);
    return image_bbox(&ia, &ib, out);
}

/* What the application marks when @prev becomes @cur. @forget leaves out the
 * old extent of a dialog that moves or goes away, as a careless one would.
 */
static void mark_changes(iui_context *ctx,
                         const scene_t *prev,
                         const scene_t *cur,
                         iui_rect_t progress_box,
                         iui_rect_t slider_box,
                         bool forget)
{
    if (prev->progress != cur->progress)
        iui_damage_add(ctx, progress_box);
    if (prev->slider != cur->slider)
        iui_damage_add(ctx, slider_box);
    if (prev->dlg != cur->dlg) {
        /* A shadow reaches past the window: margin on every side */
        if (prev->dlg >= 0 && !forget) {
            iui_rect_t d = dlg_rect(prev->dlg);
            iui_damage_add(
                ctx, rect(d.x - 16, d.y - 16, d.width + 32, d.height + 32));
        }
        if (cur->dlg >= 0) {
            iui_rect_t d = dlg_rect(cur->dlg);
            iui_damage_add(
                ctx, rect(d.x - 16, d.y - 16, d.width + 32, d.height + 32));
        }
    }
}

static const scene_t g_script[] = {
    {0.f, 50.f, -1}, {25.f, 50.f, -1}, {25.f, 50.f, 0},  {25.f, 50.f, 1},
    {25.f, 50.f, 2}, {25.f, 50.f, -1}, {26.f, 50.f, -1}, {26.f, 50.f, -1},
    {26.f, 80.f, 1}, {26.f, 80.f, -1},
};
#endif
#define SCRIPT_LEN (sizeof(g_script) / sizeof(g_script[0]))

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
/* Runs the script; the display after every frame is compared with the frame.
 * Returns the frames on which they differ, and the bytes flushed.
 */
static int run_script(bool forget, size_t *bytes, size_t *full_bytes)
{
    static image_t display, frame;
    rig_t g;
    iui_rect_t pbox, sbox;
    if (!widget_extent(&(scene_t) {0.f, 50.f, -1}, &(scene_t) {50.f, 50.f, -1},
                       &pbox) ||
        !widget_extent(&(scene_t) {0.f, 50.f, -1}, &(scene_t) {0.f, 80.f, -1},
                       &sbox) ||
        !rig_open(&g, SW, SH))
        return -1;
    memset(&display, 0, sizeof(display));
    int bad = 0;
    *bytes = *full_bytes = 0;
    iui_rect_t out[IUI_MAX_DAMAGE_RECTS];
    for (size_t i = 0; i < SCRIPT_LEN; i++) {
        if (i)
            mark_changes(g.ctx, &g_script[i - 1], &g_script[i], pbox, sbox,
                         forget);
        render_full(&g, &g_script[i]);
        image_grab(&frame, &g);
        size_t n = iui_damage_get(g.ctx, out, IUI_MAX_DAMAGE_RECTS);
        if (n > IUI_MAX_DAMAGE_RECTS) {
            bad = -1;
            break;
        }
        *bytes += flush(&display, &g, out, n);
        *full_bytes += sizeof(frame.px);
        bad += image_diff(&display, &frame) != 0;
    }
    rig_close(&g);
    return bad;
}

static void test_damage_flush_equals_full_redraw(void)
{
    TEST(damage_flush_equals_full_redraw);
    size_t bytes, full;
    ASSERT_EQ(run_script(false, &bytes, &full), 0);
    /* Less is copied than a full frame each time */
    ASSERT_TRUE(bytes < full / 2);
    PASS();
}

static void test_damage_forgotten_extent_leaves_stale_pixels(void)
{
    TEST(damage_forgotten_extent_leaves_stale_pixels);
    size_t bytes, full;
    int bad = run_script(true, &bytes, &full);
    /* The dialog that was moved or closed stays on the display */
    ASSERT_TRUE(bad > 0);
    PASS();
}

/* Repaint only the damage of a change, over a retained image whose pixels in
 * and just around the damage were corrupted: the damage is repainted, the
 * pixels beyond it are untouched
 */
static void test_damage_repaint_touches_only_the_damage(void)
{
    TEST(damage_repaint_touches_only_the_damage);
    static image_t a, ref_b, corrupt, got;
    static const scene_t sa = {25.f, 50.f, 0}, sb = {25.f, 50.f, 1};
    enum { RING = 3 };
    rig_t g;
    ASSERT_TRUE(rig_open(&g, SW, SH));
    render_full(&g, &sa);
    image_grab(&a, &g);
    render_full(&g, &sb);
    image_grab(&ref_b, &g);

    /* The damage of the move, old and new extents, and its bounding box */
    iui_rect_t out[IUI_MAX_DAMAGE_RECTS];
    iui_damage_get(g.ctx, out, IUI_MAX_DAMAGE_RECTS);
    for (int idx = 0; idx < 2; idx++) {
        iui_rect_t d = dlg_rect(idx);
        iui_damage_add(g.ctx,
                       rect(d.x - 16, d.y - 16, d.width + 32, d.height + 32));
    }
    size_t n = iui_damage_get(g.ctx, out, IUI_MAX_DAMAGE_RECTS);
    ASSERT_TRUE(n > 0 && n <= IUI_MAX_DAMAGE_RECTS);
    float bx0 = SW, by0 = SH, bx1 = 0, by1 = 0;
    for (size_t i = 0; i < n; i++) {
        bx0 = out[i].x < bx0 ? out[i].x : bx0;
        by0 = out[i].y < by0 ? out[i].y : by0;
        bx1 = out[i].x + out[i].width > bx1 ? out[i].x + out[i].width : bx1;
        by1 = out[i].y + out[i].height > by1 ? out[i].y + out[i].height : by1;
    }
    int x0 = (int) bx0, y0 = (int) by0, x1 = (int) bx1, y1 = (int) by1;

    /* Corrupt the retained image inside the box and in a ring around it */
    corrupt = a;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            if (x >= x0 - RING && x < x1 + RING && y >= y0 - RING &&
                y < y1 + RING)
                corrupt.px[y * SW + x] = 0xFF00FF00u ^ (uint32_t) (x * 31 + y);
    image_put(&g, &corrupt);
    render_limited(&g, &sb, x0, y0, x1, y1);
    image_grab(&got, &g);
    rig_close(&g);

    size_t inside_bad = 0, ring_bad = 0, outside_bad = 0;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            int i = y * SW + x;
            bool in = x >= x0 && x < x1 && y >= y0 && y < y1;
            bool ring = !in && x >= x0 - RING && x < x1 + RING &&
                        y >= y0 - RING && y < y1 + RING;
            if (in)
                inside_bad += got.px[i] != ref_b.px[i];
            else if (ring)
                ring_bad += got.px[i] != corrupt.px[i];
            else
                outside_bad += got.px[i] != ref_b.px[i];
        }
    ASSERT_EQ(inside_bad, 0);
    ASSERT_EQ(ring_bad, 0);
    ASSERT_EQ(outside_bad, 0);
    PASS();
}
#endif

/* Pixels written for the change of one widget, with the repaint limited to its
 * extent (a full frame writes about 40800): recorded with a margin of about a
 * third (40 and 1467 when recorded), so that a change that writes far more is
 * noticed
 */
#define WRITES_PROGRESS_ONE_PERCENT_MAX 56
#define WRITES_SLIDER_ONE_PIXEL_MAX 2000

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
static bool repaint_writes(const scene_t *a,
                           const scene_t *b,
                           uint64_t *writes,
                           uint64_t *full_writes)
{
    static image_t frame_a, frame_b, got;
    iui_rect_t box;
    rig_t g;
    if (!widget_extent(a, b, &box) || !rig_open(&g, SW, SH))
        return false;
    render_full(&g, a);
    g.t.s.raster.pixels_drawn = 0;
    render_full(&g, a);
    *full_writes = g.t.s.raster.pixels_drawn;
    image_grab(&frame_a, &g);
    render_full(&g, b);
    image_grab(&frame_b, &g);
    image_put(&g, &frame_a);
    g.t.s.raster.pixels_drawn = 0;
    render_limited(&g, b, (int) box.x, (int) box.y, (int) (box.x + box.width),
                   (int) (box.y + box.height));
    *writes = g.t.s.raster.pixels_drawn;
    image_grab(&got, &g);
    rig_close(&g);
    /* And the result is the full redraw */
    return image_diff(&got, &frame_b) == 0;
}

static void test_damage_idle_and_small_changes_write_little(void)
{
    TEST(damage_idle_and_small_changes_write_little);

    /* No change: no damage, and a repaint of nothing writes nothing */
    static const scene_t idle = {25.f, 50.f, 1};
    rig_t g;
    ASSERT_TRUE(rig_open(&g, SW, SH));
    iui_rect_t out[IUI_MAX_DAMAGE_RECTS];
    iui_damage_get(g.ctx, out, IUI_MAX_DAMAGE_RECTS);
    render_full(&g, &idle);
    mark_changes(g.ctx, &idle, &idle, rect(0, 0, 1, 1), rect(0, 0, 1, 1),
                 false);
    size_t n = iui_damage_get(g.ctx, out, IUI_MAX_DAMAGE_RECTS);
    g.t.s.raster.pixels_drawn = 0;
    limit(&g, 0, 0, 0, 0);
    scene_draw(&g, &idle);
    uint64_t idle_writes = g.t.s.raster.pixels_drawn;
    rig_close(&g);
    ASSERT_EQ(n, 0);
    ASSERT_EQ(idle_writes, 0);

    /* One percent of a progress bar, one pixel of a slider */
    uint64_t writes, full;
    ASSERT_TRUE(repaint_writes(&(scene_t) {0.f, 50.f, -1},
                               &(scene_t) {1.f, 50.f, -1}, &writes, &full));
    ASSERT_TRUE(writes > 0);
    ASSERT_TRUE(writes <= WRITES_PROGRESS_ONE_PERCENT_MAX);
    ASSERT_TRUE(writes < full);
    ASSERT_TRUE(repaint_writes(&(scene_t) {0.f, 50.f, -1},
                               &(scene_t) {0.f, 51.f, -1}, &writes, &full));
    ASSERT_TRUE(writes > 0);
    ASSERT_TRUE(writes <= WRITES_SLIDER_ONE_PIXEL_MAX);
    ASSERT_TRUE(writes < full);
    PASS();
}
#endif

/* Damage from the difference of two recorded frames (iui_cmdbuf_diff()) */

#define DIFF_STORAGE_CMDS 64u

typedef struct {
    iui_cmdbuf_t buf;
    iui_cmd_t cmds[DIFF_STORAGE_CMDS];
    iui_cmd_clip_t clips[8];
    char text[64];
} diff_frame_t;

static void diff_frame_open(diff_frame_t *f)
{
    iui_cmdbuf_init(&f->buf, f->cmds, DIFF_STORAGE_CMDS, f->clips, 8, f->text,
                    sizeof(f->text));
}

/* Whether @r holds the pixel rectangle [x0, x1) x [y0, y1) */
static bool diff_covers(const iui_rect_t *r,
                        size_t n,
                        float x0,
                        float y0,
                        float x1,
                        float y1)
{
    for (size_t i = 0; i < n; i++)
        if (r[i].x <= x0 && r[i].y <= y0 && r[i].x + r[i].width >= x1 &&
            r[i].y + r[i].height >= y1)
            return true;
    return false;
}

static void test_cmdbuf_diff_basics(void)
{
    TEST(cmdbuf_diff_basics);
    static diff_frame_t a, b;
    iui_rect_t out[4];
    iui_renderer_t none = {0};
    iui_vector_t vec = {0};
    diff_frame_open(&a);
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&a.buf, &none, &vec);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);

    /* Two empty frames, and the same frame twice, are equal: no damage */
    ASSERT_TRUE(iui_cmdbuf_equal(&a.buf, &b.buf));
    ASSERT_EQ(iui_cmdbuf_diff(&a.buf, &b.buf, out, 4), 0u);
    diff_frame_t *fr[2] = {&a, &b};
    for (int k = 0; k < 2; k++) {
        iui_cmdbuf_rec_clip(0, 0, 100, 100, &fr[k]->buf);
        iui_cmdbuf_rec_box((iui_rect_t) {10, 10, 20, 20}, 0.f, 0xFF112233u,
                           &fr[k]->buf);
        iui_cmdbuf_rec_text(5.f, 5.f, "same", 0xFF000000u, &fr[k]->buf);
        iui_cmdbuf_rec_box((iui_rect_t) {60, 60, 10, 10}, 0.f, 0xFF445566u,
                           &fr[k]->buf);
    }
    /* The clip tables hold equal rectangles under different indexes */
    b.buf.clips[0] = a.buf.clips[0];
    ASSERT_TRUE(iui_cmdbuf_equal(&a.buf, &b.buf));
    ASSERT_EQ(iui_cmdbuf_diff(&a.buf, &b.buf, out, 4), 0u);

    /* One box changes color: its area, and nothing else */
    b.buf.cmds[1].color = 0xFF998877u;
    ASSERT_FALSE(iui_cmdbuf_equal(&a.buf, &b.buf));
    size_t n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(n >= 1);
    ASSERT_TRUE(diff_covers(out, n, 10, 10, 30, 30));
    ASSERT_FALSE(diff_covers(out, n, 60, 60, 70, 70));
    b.buf.cmds[1].color = a.buf.cmds[1].color;

    /* A text is compared by what it says, and the whole clip is its area */
    b.buf.text[0] = 'X';
    ASSERT_FALSE(iui_cmdbuf_equal(&a.buf, &b.buf));
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 0, 0, 100, 100));
    b.buf.text[0] = 's';

    /* A box that moved: the old and the new place. A table of 1 holds both in
     * one rectangle
     */
    b.buf.cmds[3].u.box.rect.x = 80.f;
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 1);
    ASSERT_EQ(n, 1u);
    ASSERT_TRUE(diff_covers(out, n, 60, 60, 90, 70));
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 60, 60, 70, 70));
    ASSERT_TRUE(diff_covers(out, n, 80, 60, 90, 70));
    ASSERT_FALSE(diff_covers(out, n, 10, 10, 30, 30));
    ASSERT_EQ(iui_cmdbuf_diff(&a.buf, &b.buf, out, 0), 0u);
    ASSERT_EQ(iui_cmdbuf_diff(&a.buf, &b.buf, NULL, 4), 0u);
    b.buf.cmds[3].u.box.rect.x = 60.f;

    /* A frame that is longer or shorter: the extra commands are damage */
    b.buf.cmd_count--;
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 60, 60, 70, 70));
    n = iui_cmdbuf_diff(&b.buf, &a.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 60, 60, 70, 70));
    b.buf.cmd_count++;

    /* A new clip changes every command after it, though the calls are equal */
    b.buf.clips[0].max_x = 40;
    ASSERT_FALSE(iui_cmdbuf_equal(&a.buf, &b.buf));
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 10, 10, 30, 30)); /* a box under both */
    ASSERT_TRUE(diff_covers(out, n, 60, 60, 70, 70)); /* clipped away in b */
    b.buf.clips[0].max_x = 100;
    ASSERT_TRUE(iui_cmdbuf_equal(&a.buf, &b.buf));

    /* A path is damage as a whole, whichever of its points moved */
    iui_cmdbuf_reset(&a.buf);
    iui_cmdbuf_reset(&b.buf);
    for (int k = 0; k < 2; k++) {
        iui_cmdbuf_rec_move(10.f, 10.f, &fr[k]->buf);
        iui_cmdbuf_rec_path_line(50.f, 10.f, &fr[k]->buf);
        iui_cmdbuf_rec_path_line(k ? 50.f : 40.f, 30.f, &fr[k]->buf);
        iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &fr[k]->buf);
    }
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 10, 10, 50, 30));

    /* A box between the points of a path does not cut the path in two: the move
     * that stays reaches the changed line
     */
    iui_cmdbuf_reset(&a.buf);
    iui_cmdbuf_reset(&b.buf);
    for (int k = 0; k < 2; k++) {
        iui_cmdbuf_rec_move(10.f, 20.f, &fr[k]->buf);
        iui_cmdbuf_rec_box((iui_rect_t) {80, 80, 5, 5}, 0.f, 0xFF102030u,
                           &fr[k]->buf);
        iui_cmdbuf_rec_path_line(50.f, k ? 40.f : 20.f, &fr[k]->buf);
        iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &fr[k]->buf);
    }
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 10, 20, 50, 40));
    ASSERT_FALSE(diff_covers(out, n, 80, 80, 85, 85));

    /* A path is drawn under the clip at its stroke, not at its first point */
    iui_cmdbuf_reset(&a.buf);
    iui_cmdbuf_reset(&b.buf);
    for (int k = 0; k < 2; k++) {
        iui_cmdbuf_rec_clip(0, 0, 5, 5, &fr[k]->buf);
        iui_cmdbuf_rec_move(k ? 30.f : 20.f, 20.f, &fr[k]->buf);
        iui_cmdbuf_rec_path_line(60.f, 20.f, &fr[k]->buf);
        iui_cmdbuf_rec_clip(0, 0, 100, 100, &fr[k]->buf);
        iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &fr[k]->buf);
    }
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 20, 19, 60, 21));

    /* A clip that resets the clip (UINT16_MAX) is not a 65535-pixel limit: at a
     * small scale the box far out is reached
     */
    static uint16_t rows_a[8][2], rows_b[8][2];
    iui_cmdbuf_reset(&a.buf);
    iui_cmdbuf_reset(&b.buf);
    iui_cmdbuf_set_extents(&a.buf, rows_a, 1.f / 128.f);
    iui_cmdbuf_set_extents(&b.buf, rows_b, 1.f / 128.f);
    for (int k = 0; k < 2; k++) {
        iui_cmdbuf_rec_clip(0, 0, UINT16_MAX, UINT16_MAX, &fr[k]->buf);
        iui_cmdbuf_rec_box((iui_rect_t) {70000.f, 8000.f, 2000.f, 1000.f}, 0.f,
                           k ? 0xFF102030u : 0xFF405060u, &fr[k]->buf);
    }
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 550, 62, 563, 70));

    /* The same calls at another scale are another frame */
    iui_cmdbuf_set_extents(&b.buf, rows_b, 1.f / 64.f);
    ASSERT_FALSE(iui_cmdbuf_equal(&a.buf, &b.buf));
    ASSERT_EQ(iui_cmdbuf_diff(&a.buf, &b.buf, out, 4), 1u);
    ASSERT_TRUE(diff_covers(out, 1, 0, 0, 4000, 4000));
    PASS();
}

/* Record a box of color @color at (@x, 10), 10 by 10, into @f */
static void diff_box(diff_frame_t *f, float x, uint32_t color)
{
    iui_cmdbuf_rec_box((iui_rect_t) {x, 10.f, 10.f, 10.f}, 0.f, color, &f->buf);
}

/* A command inserted or deleted in the middle of a frame is damage by itself,
 * the calls after it are compared with their old selves; a clip change, a moved
 * box and an insertion too far ahead stay the comparison by position
 */
static void test_cmdbuf_diff_insert(void)
{
    TEST(cmdbuf_diff_insert);
    static diff_frame_t a, b;
    iui_rect_t out[4];
    iui_renderer_t none = {0};
    iui_vector_t vec = {0};
    const uint32_t red = 0xFFFF0000u, blue = 0xFF0000FFu;
    diff_frame_open(&a);
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&a.buf, &none, &vec);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);

    /* One box inserted: exactly one rectangle, the box with the pixel the edge
     * of a box may touch around it
     */
    iui_cmdbuf_rec_clip(0, 0, 200, 200, &a.buf);
    iui_cmdbuf_rec_clip(0, 0, 200, 200, &b.buf);
    diff_box(&a, 10.f, red);
    diff_box(&b, 10.f, red);
    diff_box(&b, 100.f, blue); /* the inserted one */
    diff_box(&a, 40.f, red);
    diff_box(&b, 40.f, red);
    diff_box(&a, 70.f, red);
    diff_box(&b, 70.f, red);
    size_t n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_EQ(n, 1u);
    ASSERT_NEAR(out[0].x, 99.f, 0.001f);
    ASSERT_NEAR(out[0].y, 9.f, 0.001f);
    ASSERT_NEAR(out[0].width, 12.f, 0.001f);
    ASSERT_NEAR(out[0].height, 12.f, 0.001f);

    /* The same box deleted: the same rectangle */
    n = iui_cmdbuf_diff(&b.buf, &a.buf, out, 4);
    ASSERT_EQ(n, 1u);
    ASSERT_NEAR(out[0].x, 99.f, 0.001f);
    ASSERT_NEAR(out[0].width, 12.f, 0.001f);

    /* One inserted at the front, and two at once */
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);
    iui_cmdbuf_rec_clip(0, 0, 200, 200, &b.buf);
    diff_box(&b, 130.f, blue);
    diff_box(&b, 150.f, blue);
    diff_box(&b, 10.f, red);
    diff_box(&b, 40.f, red);
    diff_box(&b, 70.f, red);
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(n >= 1);
    ASSERT_TRUE(diff_covers(out, n, 130, 10, 140, 20));
    ASSERT_TRUE(diff_covers(out, n, 150, 10, 160, 20));
    ASSERT_FALSE(diff_covers(out, n, 10, 10, 20, 20));
    ASSERT_FALSE(diff_covers(out, n, 70, 10, 80, 20));

    /* Boxes of one color that moved are not taken for an insertion: the old and
     * the new place are damage, the boxes around them are not
     */
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);
    iui_cmdbuf_rec_clip(0, 0, 200, 200, &b.buf);
    diff_box(&b, 10.f, red);
    diff_box(&b, 41.f, red);
    diff_box(&b, 70.f, red);
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(n >= 1);
    ASSERT_TRUE(diff_covers(out, n, 40, 10, 51, 20));
    ASSERT_FALSE(diff_covers(out, n, 10, 10, 20, 20));
    ASSERT_FALSE(diff_covers(out, n, 70, 10, 80, 20));

    /* A clip call in one frame only changes the clip of every call after it:
     * the comparison by position stays, and damages the boxes that are the same
     */
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);
    iui_cmdbuf_rec_clip(0, 0, 200, 200, &b.buf);
    iui_cmdbuf_rec_clip(0, 0, 60, 200, &b.buf);
    diff_box(&b, 10.f, red);
    diff_box(&b, 40.f, red);
    diff_box(&b, 70.f, red);
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 40, 10, 50, 20));
    ASSERT_TRUE(diff_covers(out, n, 70, 10, 80, 20));

    /* An insertion of more than the lookahead is not followed either: what
     * comes after it is compared by position, and damaged
     */
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);
    iui_cmdbuf_rec_clip(0, 0, 200, 200, &b.buf);
    for (int k = 0; k < (int) IUI_CMD_BUF_DIFF_LOOKAHEAD + 1; k++)
        diff_box(&b, 100.f + (float) k * 10.f, blue);
    diff_box(&b, 10.f, red);
    diff_box(&b, 40.f, red);
    diff_box(&b, 70.f, red);
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 70, 10, 80, 20));

    /* A path stays whole: a box inserted inside one is not skipped over */
    diff_frame_open(&a);
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&a.buf, &none, &vec);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);
    iui_cmdbuf_rec_move(10.f, 50.f, &a.buf);
    iui_cmdbuf_rec_path_line(50.f, 50.f, &a.buf);
    iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &a.buf);
    iui_cmdbuf_rec_move(10.f, 50.f, &b.buf);
    diff_box(&b, 100.f, blue);
    iui_cmdbuf_rec_path_line(50.f, 50.f, &b.buf);
    iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &b.buf);
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 100, 10, 110, 20));

    /* Inside a path nothing is skipped: the line moved by the insertion is not
     * paired with another stroke
     */
    diff_frame_open(&a);
    diff_frame_open(&b);
    iui_cmdbuf_wrap(&a.buf, &none, &vec);
    iui_cmdbuf_wrap(&b.buf, &none, &vec);
    iui_cmdbuf_rec_move(10.f, 50.f, &a.buf);
    iui_cmdbuf_rec_path_line(30.f, 50.f, &a.buf);
    diff_box(&a, 100.f, red);
    iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &a.buf);
    iui_cmdbuf_rec_path_line(60.f, 60.f, &a.buf);
    iui_cmdbuf_rec_path_line(90.f, 60.f, &a.buf);
    iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &a.buf);
    iui_cmdbuf_rec_move(10.f, 50.f, &b.buf);
    iui_cmdbuf_rec_path_line(30.f, 50.f, &b.buf);
    diff_box(&b, 140.f, blue);
    diff_box(&b, 100.f, red);
    diff_box(&b, 160.f, blue);
    iui_cmdbuf_rec_path_line(60.f, 60.f, &b.buf);
    iui_cmdbuf_rec_path_line(90.f, 60.f, &b.buf);
    iui_cmdbuf_rec_stroke(2.f, 0xFF000000u, &b.buf);
    n = iui_cmdbuf_diff(&a.buf, &b.buf, out, 4);
    ASSERT_TRUE(diff_covers(out, n, 10, 50, 90, 60));
    PASS();
}

#ifdef CONFIG_FEATURE_RENDER_BUFFERED
#ifdef BENCH_SCENES_AVAILABLE
/* The pixels of the rectangles copied from @src to @dst (ARGB8888 or RGB565,
 * the same layout), cut to the surface; the bytes copied
 */
static size_t diff_flush(uint8_t *dst,
                         const iui_sw_surface_t *src,
                         size_t bpp,
                         const iui_rect_t *r,
                         size_t n)
{
    size_t bytes = 0, pitch = iui_sw_surface_pitch(src);
    for (size_t i = 0; i < n; i++) {
        int x0 = (int) fmaxf(r[i].x, 0.f), y0 = (int) fmaxf(r[i].y, 0.f);
        int x1 = (int) fminf(r[i].x + r[i].width, (float) src->width);
        int y1 = (int) fminf(r[i].y + r[i].height, (float) src->height);
        for (int y = y0; y < y1 && x0 < x1; y++) {
            size_t at = (size_t) y * pitch + (size_t) x0 * bpp;
            memcpy(dst + at, (const uint8_t *) src->pixels + at,
                   (size_t) (x1 - x0) * bpp);
            bytes += (size_t) (x1 - x0) * bpp;
        }
    }
    return bytes;
}
#endif

#define DIFF_FRAMES 16u
#define DIFF_CMDS (1u << 13)
#define DIFF_TEXT (1u << 15) /* bytes of strings a frame records */
#define DIFF_RECTS IUI_MAX_DAMAGE_RECTS

#ifdef BENCH_SCENES_AVAILABLE
/* Every benchmark scene, every frame, in both formats: a display updated only
 * with the rectangles of the command diff, one page and two, equals a full
 * redraw; a frame equal to the last one flushes nothing, and it is not
 * rasterized. The recorder and the frame on the display swap after each frame.
 */
static void test_cmdbuf_diff_scenes(void)
{
    TEST(cmdbuf_diff_scenes);
    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    const uint32_t bg = 0xFFFEF7FFu;
    bench_scenes_init();
    bench_live_set_mode(BENCH_LIVE_IDLE);
    unsigned idle_live = 0;
    for (size_t f = 0; f < 2; f++) {
        size_t bpp = f == 0 ? 4 : 2;
        for (size_t i = 0; i < bench_scene_count(); i++) {
            const bench_scene_t *sc = bench_scene_at(i);
            iui_sw_surface_t ref = {0};
            ASSERT_TRUE(iui_sw_surface_resize_format(
                &ref, BENCH_SCREEN_W, BENCH_SCREEN_H, 1.f, formats[f]));
            iui_renderer_t rr;
            iui_vector_t rv;
            iui_sw_surface_bind(&ref, &rr, &rv);
            size_t size = iui_sw_surface_pitch(&ref) * (size_t) ref.height;
            uint8_t *disp = calloc(3, size); /* one page, then two pages */
            iui_cmd_t *cmds = calloc(2 * DIFF_CMDS, sizeof(*cmds));
            iui_cmd_clip_t *clips = calloc(2 * 64u, sizeof(*clips));
            char *text = calloc(2, DIFF_TEXT);
            ASSERT_TRUE(disp && cmds && clips && text);
            iui_cmdbuf_t rec, shown; /* recording, and the last frame */
            iui_cmdbuf_init(&rec, cmds, DIFF_CMDS, clips, 64, text, DIFF_TEXT);
            iui_cmdbuf_init(&shown, cmds + DIFF_CMDS, DIFF_CMDS, clips + 64u,
                            64, text + DIFF_TEXT, DIFF_TEXT);
            iui_cmdbuf_wrap(&rec, &rr, &rv);
            void *mem;
            iui_context *ui =
                test_make_ctx(&mem, &(iui_config_t) {.renderer = rec.renderer,
                                                     .vector = rec.vector_ops});
            ASSERT_NOT_NULL(ui);
            iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
            ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));

            iui_rect_t last[DIFF_RECTS], now[DIFF_RECTS], both[2 * DIFF_RECTS];
            size_t n_last = 0, idle = 0;
            bool ok = true;
            for (unsigned k = 0; k < DIFF_FRAMES && ok; k++) {
                iui_cmdbuf_reset(&rec);
                sc->fn(ui, k);
                ok = rec.dropped_total == 0;
                iui_sw_surface_begin(&ref, bg);
                ok = ok && iui_cmdbuf_replay(&rec, &rr, &rv);
                uint8_t *page = disp + size;
                uint8_t *one = disp;
                uint8_t *two = page + (size_t) (k % 2) * size;
                size_t n = 0, bytes = 0;
                bool equal = k > 0 && iui_cmdbuf_equal(&shown, &rec);
                if (k < 2) {
                    /* a page starts blank: a full copy */
                    iui_rect_t all = {0, 0, BENCH_SCREEN_W, BENCH_SCREEN_H};
                    diff_flush(two, &ref, bpp, &all, 1);
                    if (k == 0)
                        diff_flush(one, &ref, bpp, &all, 1);
                }
                if (k > 0) {
                    n = iui_cmdbuf_diff(&shown, &rec, now, DIFF_RECTS);
                    ok = ok && n <= DIFF_RECTS && (!equal || n == 0);
                    bytes = diff_flush(one, &ref, bpp, now, n);
                    if (k >= 2) {
                        memcpy(both, now, n * sizeof(*now));
                        memcpy(both + n, last, n_last * sizeof(*last));
                        diff_flush(two, &ref, bpp, both, n + n_last);
                    }
                }
                if (equal) {
                    ok = ok && bytes == 0;
                    idle++;
                }
                ok = ok && memcmp(one, ref.pixels, size) == 0 &&
                     memcmp(two, ref.pixels, size) == 0;
                if (!ok)
                    printf(
                        "  [scene %s format %zu frame %u: %zu rects, %zu "
                        "bytes]\n",
                        sc->name, f, k, n, bytes);
                memcpy(last, now, n * sizeof(*now));
                n_last = n;
                iui_cmdbuf_swap_frames(&rec, &shown);
            }
            if (g_verbose && f == 0)
                printf("\n    %-9s %2zu of %u frames equal to the last",
                       sc->name, idle, DIFF_FRAMES);
            if (!strcmp(sc->name, "live"))
                idle_live += (unsigned) idle;
            free(mem);
            free(disp);
            free(cmds);
            free(clips);
            free(text);
            iui_sw_surface_free(&ref);
            if (!ok)
                FAIL(
                    "a display updated from the command diff differs from a "
                    "full redraw");
            if (!ok)
                return;
        }
    }
    bench_live_set_mode(BENCH_LIVE_SUBSET);
    /* The idle live scene records the same frame every time */
    ASSERT_EQ(idle_live, 2u * (DIFF_FRAMES - 1));
    PASS();
}
#endif
#endif /* CONFIG_FEATURE_RENDER_BUFFERED */

void run_damage_tests(void)
{
    SECTION_BEGIN("Damage Rectangles");

    test_damage_first_frame_is_full();
    test_damage_clip_and_round();
    test_damage_needs_screen_size();
    test_damage_short_buffer();
    test_damage_merge_policy();
    test_damage_property();
    test_damage_single_rect_table();
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER)
    test_damage_flush_equals_full_redraw();
    test_damage_forgotten_extent_leaves_stale_pixels();
    test_damage_repaint_touches_only_the_damage();
    test_damage_idle_and_small_changes_write_little();
#endif
    test_cmdbuf_diff_basics();
    test_cmdbuf_diff_insert();
#ifdef CONFIG_FEATURE_RENDER_BUFFERED
#ifdef BENCH_SCENES_AVAILABLE
    test_cmdbuf_diff_scenes();
#endif
#endif

    SECTION_END();
}
