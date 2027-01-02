/*
 * Loading indicator: a shape that turns and changes form while work is pending.
 *
 * With a renderer that fills paths (CONFIG_FEATURE_LOADING_CONTOURS and
 * iui_vector_t.path_fill) the shape morphs through the seven contours of
 * docs/shape-contract.md, one cubic at a time. Otherwise every form is a disc
 * with lobes around it, which needs only filled circles, and the renderer's
 * boxes draw those as well.
 */

#include "internal.h"

#ifdef CONFIG_FEATURE_LOADING_CONTOURS
#include "loading-contours.inc"
#endif

/* Lobe counts of the forms the indicator passes through */
static const uint8_t loading_lobes[] = {8, 6, 5, 4};
#define LOADING_FORMS ((int) (sizeof(loading_lobes) / sizeof(loading_lobes[0])))

/* Draw a form of @lobes lobes inside @radius at (@cx, @cy), turned by @angle.
 * The lobes reach @radius at full @morph, at the distance where neighbors
 * touch; a disc of the same distance fills the middle.
 */
static void loading_shape(iui_context *ctx,
                          float cx,
                          float cy,
                          float radius,
                          int lobes,
                          float morph,
                          float angle,
                          uint32_t color)
{
    float s = sinf(IUI_PI / (float) lobes);
    float lobe_r = radius * s / (1.f + s);
    float dist = (radius - lobe_r) * morph;

    /* A lobe grows as it nears the middle, so the form stays within @radius
     * Half a pixel at least, so a plain disc keeps its middle
     */
    iui_draw_circle_soft(ctx, cx, cy, fmaxf(dist, 0.5f), color, 0, 0.f);
    for (int i = 0; i < lobes; i++) {
        float a = angle + 2.f * IUI_PI * (float) i / (float) lobes;
        iui_draw_circle_soft(ctx, cx + cosf(a) * dist, cy + sinf(a) * dist,
                             radius - dist, color, 0, 0.f);
    }
}

#ifdef CONFIG_FEATURE_LOADING_CONTOURS
/* A read position in the table of one outline: the next byte and the last two
 * points, which the next one is guessed from
 */
typedef struct {
    const uint8_t *at;
    int p1[2], p2[2];
} loading_reader;

/* The next point of the outline: the two values it is stored with (see the
 * table) added to the straight-line guess from the points before it
 */
static void loading_read(loading_reader *r, int v[2])
{
    for (int k = 0; k < 2; k++) {
        unsigned u = 0;
        int shift = 0;
        uint8_t byte;
        do {
            byte = *r->at++;
            u |= (unsigned) (byte & 0x7f) << shift;
            shift += 7;
        } while (byte & 0x80);
        v[k] = 2 * r->p1[k] - r->p2[k] + ((int) (u >> 1) ^ -(int) (u & 1));
        r->p2[k] = r->p1[k];
        r->p1[k] = v[k];
    }
}

/* The point @morph of the way from the point @from to the point @to, turned and
 * scaled by (@cs, @sn) about (@cx, @cy)
 */
static void loading_point(const int *from,
                          const int *to,
                          float morph,
                          float cs,
                          float sn,
                          float cx,
                          float cy,
                          float *x,
                          float *y)
{
    float u = (float) from[0] + (float) (to[0] - from[0]) * morph;
    float v = (float) from[1] + (float) (to[1] - from[1]) * morph;
    *x = cx + u * cs - v * sn;
    *y = cy + u * sn + v * cs;
}

/* Fill the contour @morph of the way from shape @step to the next one, turned
 * by @angle, inside @radius about (@cx, @cy). Every cubic of one outline goes
 * to its partner on the other (the generator pairs them), so the frames between
 * are a blend of control points.
 */
static void loading_contour(iui_context *ctx,
                            float cx,
                            float cy,
                            float radius,
                            int step,
                            float morph,
                            float angle,
                            uint32_t color)
{
    const iui_vector_t *vector = ctx->vector;
    void *user = ctx->renderer.user;
    int n = loading_cubics[step];
    loading_reader from = {loading_bytes + loading_starts[2 * step], {0}, {0}};
    loading_reader to = {
        loading_bytes + loading_starts[2 * step + 1], {0}, {0}};

    float unit = radius / (float) LOADING_UNIT;
    float cs = cosf(angle) * unit, sn = sinf(angle) * unit;
    float x[3], y[3];
    int a[2], b[2];
    loading_read(&from, a);
    loading_read(&to, b);
    loading_point(a, b, morph, cs, sn, cx, cy, &x[0], &y[0]);
    vector->path_move(x[0], y[0], user);
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) {
            loading_read(&from, a);
            loading_read(&to, b);
            loading_point(a, b, morph, cs, sn, cx, cy, &x[k], &y[k]);
        }
        vector->path_curve(x[0], y[0], x[1], y[1], x[2], y[2], user);
    }
    vector->path_fill(color, user);
    if (vector->path_overflowed && vector->path_overflowed(user))
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_PATH_POINTS);
}

/* Share of a period that holds the shape before the morph starts */
#define LOADING_HOLD 0.4f

/* How far the morph of a period has gone: none while the shape is held, then an
 * ease in and out
 */
static float loading_ease(float fraction)
{
    float t = (fraction - LOADING_HOLD) / (1.f - LOADING_HOLD);
    t = t < 0.f ? 0.f : t;
    return t * t * (3.f - 2.f * t);
}
#endif

void iui_loading_indicator(iui_context *ctx, const iui_loading_options *options)
{
    if (!ctx || !ctx->current_window)
        return;

    float box = IUI_LOADING_CONTAINER_SIZE;
    float cx = ctx->layout.x + ctx->layout.width * 0.5f;
    float cy = ctx->layout.y + box * 0.5f;
    bool contained = options && options->contained;

    iui_rect_t rect = {cx - box * 0.5f, ctx->layout.y, box, box};
    uint32_t color = ctx->colors.primary;
    if (contained) {
        iui_emit_box(ctx, rect, box * 0.5f, ctx->colors.primary_container);
        color = ctx->colors.on_primary_container;
    }

    /* One cycle runs every form once; the shape turns a whole circle in it */
    int forms = LOADING_FORMS;
#ifdef CONFIG_FEATURE_LOADING_CONTOURS
    bool contour = ctx->vector && ctx->vector->path_fill;
    if (contour)
        forms = LOADING_STEPS;
#endif
    float cycle = IUI_LOADING_SHAPE_PERIOD * (float) forms;
    float phase = iui_progress_phase(ctx, cycle) * (float) forms;
    /* The clamp guards a phase that rounds up to the form count */
    int form = (int) phase;
    if (form >= forms)
        form = forms - 1;
    float fraction = phase - (float) form;
    float angle = phase / (float) forms * 2.f * IUI_PI;
    float half = IUI_LOADING_INDICATOR_SIZE * 0.5f;
#ifdef CONFIG_FEATURE_LOADING_CONTOURS
    if (contour)
        loading_contour(ctx, cx, cy, half, form, loading_ease(fraction), angle,
                        color);
    else
#endif
        loading_shape(ctx, cx, cy, half, loading_lobes[form],
                      sinf(fraction * IUI_PI), angle, color);

    iui_md3_track(ctx, IUI_MD3_COMP_LOADING_INDICATOR, rect, box * 0.5f);
    ctx->layout.y += box;
}
