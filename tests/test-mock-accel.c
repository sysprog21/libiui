/*
 * Mock accelerator
 *
 * A stand-in for a GPU port that uses only the seams of the tree: it takes the
 * frame as a recorded command stream (ports/port-cmd.h), batches the boxes that
 * share state, and draws every batch through a span table installed on its own
 * rasterizer (iui_raster_ctx_t.span_ops). Nothing here is GPU code; the test
 * shows that a port can take over the drawing through those seams and that the
 * framebuffer it produces is the one a direct render produces, for every
 * benchmark scene, in both pixel formats.
 */

#include "common.h"

#include "bench-scenes.h"
#include "port-cmd.h"
#include "port-sw.h"

#define ACCEL_COMMANDS (1u << 17)
#define ACCEL_CLIPS 512u
#define ACCEL_TEXT (1u << 16)
#define ACCEL_FRAMES 3u

/* The span table of the mock: the scalar functions behind counters, as a port
 * that forwards to hardware would count what it submits
 */
static struct {
    uint64_t calls;
    iui_pixel_format_t format;
} spans;

/* Span calls of the direct render and of the accelerator over the frames of a
 * scene, clears excluded: the same drawing reaches the table the same way
 */
static uint64_t spans_direct, spans_accel;

static void count_fill_opaque(void *restrict dst, int n, uint32_t color)
{
    spans.calls++;
    iui_span_ops_scalar(spans.format)->fill_opaque(dst, n, color);
}

static void count_fill_alpha(void *restrict dst,
                             int n,
                             uint32_t color,
                             uint8_t alpha)
{
    spans.calls++;
    iui_span_ops_scalar(spans.format)->fill_alpha(dst, n, color, alpha);
}

static void count_blend_coverage(void *restrict dst,
                                 int n,
                                 uint32_t color,
                                 const uint8_t *restrict cov)
{
    spans.calls++;
    iui_span_ops_scalar(spans.format)->blend_coverage(dst, n, color, cov);
}

static const iui_span_ops_t mock_spans = {count_fill_opaque, count_fill_alpha,
                                          count_blend_coverage};

/* What the mock did with one frame */
typedef struct {
    uint32_t commands;     /* recorded commands consumed */
    uint32_t box_batches;  /* draw calls for boxes */
    uint32_t boxes;        /* boxes those calls held */
    uint32_t opaque_boxes; /* boxes that need no blending */
    uint32_t other_draws; /* draw calls for text, lines, circles, arcs, paths */
    uint32_t state_changes; /* clip changes between draws */
} accel_stats_t;

/* A box that covers its pixels without reading them: square, opaque */
static bool box_is_opaque(const iui_cmd_t *cmd)
{
    return (cmd->color >> 24) == 0xFFu && cmd->u.box.radius <= 0.f;
}

/* Draw commands [@first, @last) of @cb into @renderer, as one call of the
 * accelerator. The range is replayed through a view of the buffer, so the order
 * and the arguments are those of the recording.
 */
static bool accel_submit(const iui_cmdbuf_t *cb,
                         uint32_t first,
                         uint32_t last,
                         const iui_renderer_t *renderer,
                         const iui_vector_t *vector)
{
    iui_cmdbuf_t view = *cb;
    view.cmds = cb->cmds + first;
    view.cmd_count = last - first;
    return iui_cmdbuf_replay(&view, renderer, vector);
}

/* Consume one recorded frame in order. A run of boxes with the same clip and
 * the same blend state is one call; a clip that repeats the current one is not
 * a state change and stays inside the run. Everything else goes through one
 * call per primitive, in its place in the stream.
 *
 * Returns false if the target dropped path points.
 */
static bool accel_consume(const iui_cmdbuf_t *cb,
                          const iui_renderer_t *renderer,
                          const iui_vector_t *vector,
                          accel_stats_t *stats)
{
    bool ok = true;
    uint32_t clip = UINT32_MAX; /* index of the clip in force; none yet */
    uint32_t i = 0;
    memset(stats, 0, sizeof(*stats));
    while (i < cb->cmd_count) {
        const iui_cmd_t *cmd = &cb->cmds[i];
        if (cmd->kind == IUI_CMD_BOX) {
            bool blends = !box_is_opaque(cmd);
            uint32_t j = i;
            /* The run: boxes, and repeats of the clip in force */
            while (j < cb->cmd_count) {
                const iui_cmd_t *c = &cb->cmds[j];
                if (c->kind == IUI_CMD_BOX && box_is_opaque(c) != blends) {
                    stats->boxes++;
                    stats->opaque_boxes += box_is_opaque(c);
                } else if (!(c->kind == IUI_CMD_CLIP && c->aux == clip)) {
                    break;
                }
                j++;
            }
            ok &= accel_submit(cb, i, j, renderer, vector);
            stats->box_batches++;
            stats->commands += j - i;
            i = j;
            continue;
        }
        if (cmd->kind == IUI_CMD_CLIP) {
            if (cmd->aux != clip)
                stats->state_changes++;
            clip = cmd->aux;
        }
        uint32_t end = i + 1;
        if (cmd->kind >= IUI_CMD_PATH_MOVE &&
            cmd->kind <= IUI_CMD_PATH_STROKE) {
            /* A path goes to the target whole: its points and its stroke are
             * one call. The recorder keeps a path whole or not at all.
             */
            while (end < cb->cmd_count &&
                   cb->cmds[end - 1].kind != IUI_CMD_PATH_STROKE)
                end++;
        }
        if (cmd->kind != IUI_CMD_CLIP)
            stats->other_draws++;
        ok &= accel_submit(cb, i, end, renderer, vector);
        stats->commands += end - i;
        i = end;
    }
    return ok;
}

static bool rows_equal(const iui_sw_surface_t *a, const iui_sw_surface_t *b)
{
    if (a->width != b->width || a->height != b->height ||
        a->format != b->format)
        return false;
    size_t row = (size_t) a->width * iui_pixel_bytes(a->format);
    for (int y = 0; y < a->height; y++) {
        const uint8_t *pa = (const uint8_t *) a->pixels +
                            (size_t) y * (size_t) iui_sw_surface_pitch(a);
        const uint8_t *pb = (const uint8_t *) b->pixels +
                            (size_t) y * (size_t) iui_sw_surface_pitch(b);
        if (memcmp(pa, pb, row) != 0)
            return false;
    }
    return true;
}

static iui_context *accel_make_ctx(void **buffer, const iui_config_t *base)
{
    *buffer = malloc(iui_min_memory_size());
    if (!*buffer)
        return NULL;
    iui_config_t cfg = *base;
    cfg.buffer = *buffer;
    cfg.buffer_size = iui_min_memory_size();
    cfg.font_height = 16.f;
    iui_context *ui = iui_init(&cfg);
    if (!ui) {
        free(*buffer);
        *buffer = NULL;
    }
    return ui;
}

/* One scene in one format.
 *
 * Returns false, with @why set, on the first difference.
 */
static bool accel_run_scene(const bench_scene_t *sc,
                            iui_pixel_format_t format,
                            accel_stats_t *total,
                            const char **why)
{
    enum { BG = 0xFFFEF7FF };
    iui_sw_surface_t direct = {0}, accel = {0};
    iui_renderer_t dr, ar;
    iui_vector_t dv, av;
    iui_cmdbuf_t buf;
    iui_cmd_t *cmds = calloc(ACCEL_COMMANDS, sizeof(*cmds));
    iui_cmd_clip_t *clips = calloc(ACCEL_CLIPS, sizeof(*clips));
    char *text = calloc(ACCEL_TEXT, 1);
    void *b1 = NULL, *b2 = NULL;
    iui_context *u1 = NULL, *u2 = NULL;
    bool ok = false;

    *why = "setup failed";
    if (!cmds || !clips || !text ||
        !iui_sw_surface_resize_format(&direct, BENCH_SCREEN_W, BENCH_SCREEN_H,
                                      1.f, format) ||
        !iui_sw_surface_resize_format(&accel, BENCH_SCREEN_W, BENCH_SCREEN_H,
                                      1.f, format))
        goto out;

    /* The accelerator draws through its own span table; the reference does not
     */
    spans.format = format;
    direct.raster.span_ops = accel.raster.span_ops = &mock_spans;
    iui_sw_surface_bind(&direct, &dr, &dv);
    iui_sw_surface_bind(&accel, &ar, &av);

    iui_cmdbuf_init(&buf, cmds, ACCEL_COMMANDS, clips, ACCEL_CLIPS, text,
                    ACCEL_TEXT);
    iui_cmdbuf_wrap(&buf, &ar, &av);
    u1 = accel_make_ctx(&b1, &(iui_config_t) {.renderer = dr, .vector = &dv});
    u2 = accel_make_ctx(&b2, &(iui_config_t) {.renderer = buf.renderer,
                                              .vector = buf.vector_ops});
    if (!u1 || !u2)
        goto out;
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    if (!iui_set_renderer_ext(u2, &ext))
        goto out;

    for (unsigned frame = 0; frame < ACCEL_FRAMES; frame++) {
        accel_stats_t st;
        iui_sw_surface_begin(&direct, BG);
        iui_sw_surface_begin(&accel, BG);
        uint64_t mark = spans.calls;
        sc->fn(u1, frame);
        spans_direct += spans.calls - mark;
        iui_cmdbuf_reset(&buf);
        sc->fn(u2, frame);
        if (buf.dropped_total != 0 || buf.cmd_count == 0) {
            *why = "frame not recorded whole";
            goto out;
        }
        uint64_t before = spans.calls;
        bool drew = accel_consume(&buf, &ar, &av, &st);
        spans_accel += spans.calls - before;
        if (!drew) {
            *why = "path overflow";
            goto out;
        }
        if (st.commands != buf.cmd_count) {
            *why = "a command was not consumed";
            goto out;
        }
        if (!rows_equal(&direct, &accel)) {
            *why = "framebuffer differs from the direct render";
            goto out;
        }
        total->commands += st.commands;
        total->box_batches += st.box_batches;
        total->boxes += st.boxes;
        total->opaque_boxes += st.opaque_boxes;
        total->other_draws += st.other_draws;
        total->state_changes += st.state_changes;
    }
    ok = true;
out:
    free(b1);
    free(b2);
    free(cmds);
    free(clips);
    free(text);
    iui_sw_surface_free(&direct);
    iui_sw_surface_free(&accel);
    return ok;
}

static void test_mock_accel_matches_direct(void)
{
    TEST(mock_accel_matches_direct);
    bench_scenes_init();
    for (int f = 0; f < 2; f++) {
        iui_pixel_format_t format = f ? IUI_PIXEL_RGB565 : IUI_PIXEL_ARGB8888;
        for (size_t i = 0; i < bench_scene_count(); i++) {
            const bench_scene_t *sc = bench_scene_at(i);

            /* A scene that opens more windows than the library holds loses the
             * extra ones, so the two contexts would not agree on a frame
             */
            if (sc->windows > IUI_MAX_WINDOWS)
                continue;
            accel_stats_t total = {0};
            const char *why = "";
            spans_direct = spans_accel = 0;
            if (!accel_run_scene(sc, format, &total, &why)) {
                printf("  [scene %s, format %d] %s\n", sc->name, (int) format,
                       why);
                FAIL("mock accelerator differs from direct render");
                return;
            }

            /* Batching happened: fewer calls than boxes, and every box was
             * drawn
             */
            if (total.boxes == 0 || total.box_batches == 0 ||
                total.box_batches >= total.boxes) {
                printf("  [scene %s] %u boxes in %u calls\n", sc->name,
                       total.boxes, total.box_batches);
                FAIL("boxes not batched");
                return;
            }
            /* The drawing went through the span table of the accelerator */
            if (spans_accel == 0 || spans_accel != spans_direct) {
                printf(
                    "  [scene %s] span calls: direct %llu, accelerator %llu\n",
                    sc->name, (unsigned long long) spans_direct,
                    (unsigned long long) spans_accel);
                FAIL("span table not reached");
                return;
            }
            if (g_verbose && f == 0)
                printf(
                    "\n    %-9s %6u cmds %5u box calls for %5u boxes (%u "
                    "opaque) %5u other %4u clips",
                    sc->name, total.commands, total.box_batches, total.boxes,
                    total.opaque_boxes, total.other_draws, total.state_changes);
        }
    }
    PASS();
}

/* Batching is visible: a scene of many boxes in one clip takes few calls, and a
 * clip change or a blend change ends the run
 */
static void test_mock_accel_batches(void)
{
    TEST(mock_accel_batches);
    static iui_cmd_t cmds[16];
    static iui_cmd_clip_t clips[4];
    static char text[8];
    iui_cmdbuf_t buf;
    iui_cmdbuf_init(&buf, cmds, 16, clips, 4, text, sizeof(text));
    /* A renderer with no callbacks: the consumer only counts */
    iui_renderer_t none = {0};
    /* Record by hand through the recorder's own callbacks */
    iui_cmdbuf_wrap(&buf, &none, NULL);
    iui_rect_t r = {0, 0, 4, 4};
    iui_cmdbuf_rec_clip(0, 0, 10, 10, &buf);
    iui_cmdbuf_rec_box(r, 0.f, 0xFF112233u, &buf);
    iui_cmdbuf_rec_clip(0, 0, 10, 10, &buf); /* repeat: no state change */
    iui_cmdbuf_rec_box(r, 0.f, 0xFF445566u, &buf);
    iui_cmdbuf_rec_box(r, 0.f, 0x80445566u, &buf); /* blending starts */
    iui_cmdbuf_rec_clip(1, 1, 5, 5, &buf);         /* clip changes */
    iui_cmdbuf_rec_box(r, 0.f, 0x80445566u, &buf);
    iui_cmdbuf_rec_box(r, 2.f, 0xFF445566u, &buf); /* opaque, rounded: blends */
    iui_cmdbuf_rec_box(r, 2.f, 0xFF778899u, &buf);

    accel_stats_t st;
    ASSERT_TRUE(accel_consume(&buf, &none, NULL, &st));
    ASSERT_EQ(st.commands, buf.cmd_count);
    ASSERT_EQ(st.boxes, 6);
    ASSERT_EQ(st.opaque_boxes, 2);
    ASSERT_EQ(st.box_batches, 3);
    ASSERT_EQ(st.state_changes, 2);
    PASS();
}

void run_mock_accel_tests(void)
{
    SECTION_BEGIN("Mock Accelerator");
    test_mock_accel_matches_direct();
    test_mock_accel_batches();
    SECTION_END();
}
