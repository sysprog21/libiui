/*
 * Loading indicator: a shape that turns and changes form while work is pending.
 * Every form is a disc with lobes around it, so the indicator needs only filled
 * circles, which the renderer boxes draw as well.
 */

#include "internal.h"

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
    float cycle = IUI_LOADING_SHAPE_PERIOD * (float) LOADING_FORMS;
    float phase = iui_progress_phase(ctx, cycle) * (float) LOADING_FORMS;
    /* The clamp guards a phase that rounds up to the form count */
    int form = (int) phase;
    if (form >= LOADING_FORMS)
        form = LOADING_FORMS - 1;
    loading_shape(ctx, cx, cy, IUI_LOADING_INDICATOR_SIZE * 0.5f,
                  loading_lobes[form], sinf((phase - (float) form) * IUI_PI),
                  phase / (float) LOADING_FORMS * 2.f * IUI_PI, color);

    iui_md3_track(ctx, IUI_MD3_COMP_LOADING_INDICATOR, rect, box * 0.5f);
    ctx->layout.y += box;
}
