#include <limits.h>
#include <stddef.h>

#include "internal.h"

#include "format.inc"

#ifdef CONFIG_FEATURE_ANIMATION
/* Cubic Bezier Easing Functions
 *
 * Calculate y coordinate of cubic bezier curve at parameter t
 * @t: Parameter value [0,1]
 * @y1: Y coordinate of first control point
 * @y2: Y coordinate of second control point
 */
static float cubic_bezier_y(float t, float y1, float y2)
{
    float u = 1.f - t;
    float tt = t * t, uu = u * u;
    float ttt = tt * t;

    /* B(t) = (1-t)^3*P0.y + 3*(1-t)^2*t*P1.y + 3*(1-t)*t^2*P2.y + t^3*P3.y
     *
     * With P0.y=0 and P3.y=1:
     */
    return 3.f * uu * t * y1 + 3.f * u * tt * y2 + ttt;
}

/* Solve for t given x using Newton-Raphson iteration
 * @target_x: Target x-coordinate value [0,1]
 * @x1: X coordinate of first control point
 * @x2: X coordinate of second control point
 *
 * Returns the t value where the bezier x-coordinate equals target_x
 */
static float bezier_solve_t(float target_x, float x1, float x2)
{
    float t = target_x; /* Initial guess */

    /* Newton-Raphson iterations (5 is usually enough for convergence) */
    for (int i = 0; i < 5; i++) {
        float u = 1.f - t, tt = t * t, uu = u * u;

        /* x(t) = 3*(1-t)^2*t*x1 + 3*(1-t)*t^2*x2 + t^3 */
        float x = 3.f * uu * t * x1 + 3.f * u * tt * x2 + tt * t,
              dx = 3.f * uu * x1 + 6.f * u * t * (x2 - x1) +
                   3.f * tt * (1.f - x2),
              error = x - target_x;

        if (fabsf(dx) < 1e-6f)
            break;

        if (fabsf(error) < 1e-6f)
            break;

        t -= error / dx;
        t = fmaxf(0.f, fminf(1.f, t));
    }

    return t;
}

/* Apply cubic bezier easing curve.
 * @x: Input value [0,1]
 * @x1: X coordinate of first control point (P1)
 * @y1: Y coordinate of first control point (P1)
 * @x2: X coordinate of second control point (P2)
 * @y2: Y coordinate of second control point (P2)
 *
 * Returns output value after applying cubic bezier easing.
 */
static float ease_cubic_bezier(float x, float x1, float y1, float x2, float y2)
{
    float t = bezier_solve_t(x, x1, x2);
    return cubic_bezier_y(t, y1, y2);
}

/* MD3 Easing and Motion Functions */

float iui_ease(float t, iui_easing_t easing)
{
    if (!(t > 0.f))
        return 0.f;
    if (t >= 1.f)
        return 1.f;

    switch (easing) {
    case IUI_EASING_LINEAR:
        return t;

    case IUI_EASING_EMPHASIZED:
    case IUI_EASING_STANDARD:
        /* MD3 Standard: cubic-bezier(0.2, 0.0, 0, 1.0) */
        return ease_cubic_bezier(t, 0.2f, 0.0f, 0.0f, 1.0f);

    case IUI_EASING_STANDARD_DECELERATE:
        /* MD3 Standard Decelerate: cubic-bezier(0.0, 0.0, 0, 1.0) */
        return ease_cubic_bezier(t, 0.0f, 0.0f, 0.0f, 1.0f);

    case IUI_EASING_STANDARD_ACCELERATE:
        /* MD3 Standard Accelerate: cubic-bezier(0.3, 0.0, 1.0, 1.0) */
        return ease_cubic_bezier(t, 0.3f, 0.0f, 1.0f, 1.0f);

    case IUI_EASING_EMPHASIZED_DECELERATE:
        /* MD3 Emphasized Decelerate: cubic-bezier(0.05, 0.7, 0.1, 1.0) */
        return ease_cubic_bezier(t, 0.05f, 0.7f, 0.1f, 1.0f);

    case IUI_EASING_EMPHASIZED_ACCELERATE:
        /* MD3 Emphasized Accelerate: cubic-bezier(0.3, 0.0, 0.8, 0.15) */
        return ease_cubic_bezier(t, 0.3f, 0.0f, 0.8f, 0.15f);

    default:
        return t;
    }
}

/* Calculate animation progress from elapsed time using motion config */
float iui_motion_progress(float elapsed,
                          bool is_entering,
                          const iui_motion_config *config)
{
    float duration = IUI_DURATION_SHORT_4;
    iui_easing_t easing = IUI_EASING_LINEAR;
    if (config) {
        duration = is_entering ? config->enter_duration : config->exit_duration;
        easing = is_entering ? config->enter_easing : config->exit_easing;
    }
    return duration > 0.f ? iui_ease(elapsed / duration, easing) : 1.f;
}
#endif /* CONFIG_FEATURE_ANIMATION */

/* MD3 theme presets */

static const iui_theme_t g_theme_light = {
    /* Primary color group */
    .primary = 0xFF6750A4,
    .on_primary = 0xFFFFFFFF,
    .primary_container = 0xFFE0D0F8,
    .on_primary_container = 0xFF21005D,

    /* Secondary color group */
    .secondary = 0xFF625B71,
    .on_secondary = 0xFFFFFFFF,
    .secondary_container = 0xFFE8DEF8,
    .on_secondary_container = 0xFF1D192B,

    /* Tertiary color group (complementary rose/pink) */
    .tertiary = 0xFF7D5260,
    .on_tertiary = 0xFFFFFFFF,
    .tertiary_container = 0xFFFFD8E4,
    .on_tertiary_container = 0xFF31111D,

    /* Surface color group (5-level elevation hierarchy) */
    .surface = 0xFFFEF7FF,
    .on_surface = 0xFF1D1B20,
    .surface_variant = 0xFFE7E0EC,
    .on_surface_variant = 0xFF49454F,
    .surface_container_lowest = 0xFFFFFFFF,
    .surface_container_low = 0xFFF7F2FA,
    .surface_container = 0xFFF3EDF7,
    .surface_container_high = 0xFFECE6F0,
    .surface_container_highest = 0xFFE6E0E9,

    /* Outline group */
    .outline = 0xFF79747E,
    .outline_variant = 0xFFCAC4D0,

    /* Error color group */
    .error = 0xFFB3261E,
    .on_error = 0xFFFFFFFF,
    .error_container = 0xFFF9DEDC,
    .on_error_container = 0xFF410E0B,

    /* Utility colors */
    .shadow = 0xFF000000,
    .scrim = 0xFF000000,
    .inverse_surface = 0xFF313033,
    .inverse_on_surface = 0xFFF4EFF4,
    .inverse_primary = 0xFFD0BCFF,
};

/* MD3 Dark Theme (Purple seed #6750A4 from Material Theme Builder) */
static const iui_theme_t g_theme_dark = {
    /* Primary color group */
    .primary = 0xFFD0BCFF,
    .on_primary = 0xFF381E72,
    .primary_container = 0xFF4F378B,
    .on_primary_container = 0xFFEADDFF,

    /* Secondary color group */
    .secondary = 0xFFCCC2DC,
    .on_secondary = 0xFF332D41,
    .secondary_container = 0xFF4A4458,
    .on_secondary_container = 0xFFE8DEF8,

    /* Tertiary color group (complementary rose/pink) */
    .tertiary = 0xFFEFB8C8,
    .on_tertiary = 0xFF492532,
    .tertiary_container = 0xFF633B48,
    .on_tertiary_container = 0xFFFFD8E4,

    /* Surface color group (5-level elevation hierarchy) */
    .surface = 0xFF141218,
    .on_surface = 0xFFE6E0E9,
    .surface_variant = 0xFF49454F,
    .on_surface_variant = 0xFFCAC4D0,
    .surface_container_lowest = 0xFF0F0D13,
    .surface_container_low = 0xFF1D1B20,
    .surface_container = 0xFF211F26,
    .surface_container_high = 0xFF2B2930,
    .surface_container_highest = 0xFF36343B,

    /* Outline group */
    .outline = 0xFF938F99,
    .outline_variant = 0xFF49454F,

    /* Error color group */
    .error = 0xFFF2B8B5,
    .on_error = 0xFF601410,
    .error_container = 0xFF8C1D18,
    .on_error_container = 0xFFF9DEDC,

    /* Utility colors */
    .shadow = 0xFF000000,
    .scrim = 0xFF000000,
    .inverse_surface = 0xFFE6E0E9,
    .inverse_on_surface = 0xFF313033,
    .inverse_primary = 0xFF6750A4,
};

/* MD3 Shape Token Definitions */

const iui_shape_tokens iui_shape_tokens_default = {
    .none = 0.f,
    .extra_small = 2.f,
    .small = 4.f,
    .medium = 8.f,
    .large = 12.f,
    .extra_large = 16.f,
    .full = 0.f, /* This will be calculated per element */
};

const iui_shape_tokens iui_shape_tokens_compact = {
    .none = 0.f,
    .extra_small = 1.f,
    .small = 2.f,
    .medium = 4.f,
    .large = 8.f,
    .extra_large = 12.f,
    .full = 0.f, /* This will be calculated per element */
};

/* MD3 Typography Scale Definitions */

const iui_typography_scale iui_typography_scale_default = {
    .headline_small = 24.f,
    .title_large = 22.f,
    .title_medium = 16.f,
    .title_small = 14.f,
    .body_large = 16.f,
    .body_medium = 14.f,
    .body_small = 12.f,
    .label_large = 14.f,
    .label_medium = 12.f,
    .label_small = 11.f,
    /* The rest are set to 0 as they are not commonly used */
    .display_large = 0.f,
    .display_medium = 0.f,
    .display_small = 0.f,
    .headline_large = 0.f,
    .headline_medium = 0.f,
};

const iui_typography_scale iui_typography_scale_dense = {
    .headline_small = 20.f,
    .title_large = 18.f,
    .title_medium = 14.f,
    .title_small = 12.f,
    .body_large = 14.f,
    .body_medium = 12.f,
    .body_small = 11.f,
    .label_large = 12.f,
    .label_medium = 11.f,
    .label_small = 10.f,
    /* The rest are set to 0 as they are not commonly used */
    .display_large = 0.f,
    .display_medium = 0.f,
    .display_small = 0.f,
    .headline_large = 0.f,
    .headline_medium = 0.f,
};

/* MD3 spacing token definitions */

static const iui_spacing_tokens iui_spacing_tokens_default = {
    .none = 0.f,
    .xxs = 4.f,  /* micro gaps, icon internal padding */
    .xs = 8.f,   /* standard component gaps, divider margins */
    .sm = 12.f,  /* menu padding, content spacing */
    .md = 16.f,  /* container padding, FAB gaps, search bar padding */
    .lg = 24.f,  /* dialog padding, section spacing */
    .xl = 32.f,  /* large section margins */
    .xxl = 48.f, /* touch targets, major section breaks */
};

/* Core Initialization and Input Handling */

size_t iui_min_memory_size(void)
{
    return sizeof(iui_context);
}

/* IUI_INIT_OK, or why @config is refused (renderer contract: iui.h) */
static iui_init_result_t config_check(const iui_config_t *config)
{
    if (!config || !config->buffer ||
        config->buffer_size < sizeof(iui_context) ||
        (uintptr_t) config->buffer % _Alignof(iui_context) != 0 ||
        !isfinite(config->font_height) || config->font_height <= 0.f)
        return IUI_INIT_ERR_CONFIG;

    if (!config->renderer.draw_box || !config->renderer.set_clip_rect)
        return IUI_INIT_ERR_RENDERER;

    const iui_vector_t *vector = config->vector;
    if (vector && (!vector->path_move || !vector->path_line ||
                   !vector->path_curve || !vector->path_stroke))
        return IUI_INIT_ERR_RENDERER;

    /* Text needs the raster pair, or the vector font */
    if (!vector && !(config->renderer.draw_text && config->renderer.text_width))
        return IUI_INIT_ERR_RENDERER;
    return IUI_INIT_OK;
}

/* Outcome of the latest init call of this thread; see iui_init_result() */
#if defined(IUI_NO_THREAD_LOCAL) || \
    (defined(__ARM_ARCH_PROFILE) && __ARM_ARCH_PROFILE == 'M')
#define IUI_THREAD_LOCAL /* no TLS runtime (microcontrollers): shared */
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && \
    !defined(__STDC_NO_THREADS__)
#define IUI_THREAD_LOCAL _Thread_local
#elif defined(__GNUC__)
#define IUI_THREAD_LOCAL __thread
#else
#define IUI_THREAD_LOCAL /* no thread-local storage: shared */
#endif
static IUI_THREAD_LOCAL iui_init_result_t g_init_result = IUI_INIT_OK;

iui_init_result_t iui_init_result(void)
{
    return g_init_result;
}

iui_context *iui_init_checked(const iui_config_t *config, uint32_t signature)
{
    if (signature != IUI_CONFIG_SIGNATURE) {
        g_init_result = IUI_INIT_ERR_MISMATCH;
        return NULL;
    }
    return (iui_init) (config);
}

iui_context *(iui_init) (const iui_config_t *config)
{
    g_init_result = config_check(config);
    if (g_init_result != IUI_INIT_OK)
        return NULL;

    iui_context *ctx = config->buffer;
    *ctx = (iui_context) {
        .font_height = config->font_height,
        .row_height = config->font_height * 1.5f,
        .renderer = config->renderer,
        .vector = config->vector,
        .padding = 8.f,
        .corner = fmaxf(config->font_height / 2.f, 2.f),
        .colors = g_theme_light,
        .focus_index = -1,
        .typography = iui_typography_scale_default,
        .shapes = iui_shape_tokens_default,
        .spacing = iui_spacing_tokens_default,
    };
    iui_ink_bounds_clip(ctx, (iui_clip_rect) {0, 0, UINT16_MAX, UINT16_MAX});
#ifdef CONFIG_FEATURE_DAMAGE
    iui_damage_init(ctx, config->screen_w, config->screen_h);
#endif

    /* Measurement and drawing must use the same font. */
    if (!ctx->renderer.draw_text || !ctx->renderer.text_width) {
        ctx->renderer.draw_text = NULL;
        ctx->renderer.text_width = NULL;
    }

    if (ctx->vector)
        ctx->font_ascent = iui_vector_font_ascent();

    return ctx;
}

/* The extension's layout is fixed: new fields go at the end, so these offsets
 * never change (the array size is negative, a compile error, when one does)
 */
typedef char iui_renderer_ext_layout_check
    [(offsetof(iui_renderer_ext_t, size) == 0 &&
      offsetof(iui_renderer_ext_t, version) == 4 &&
      offsetof(iui_renderer_ext_t, caps) == 8 &&
      offsetof(iui_renderer_ext_t, overflowed) == 16 &&
      offsetof(iui_renderer_ext_t, draw_text_vec) == 16 + sizeof(void *))
         ? 1
         : -1];

bool iui_set_renderer_ext(iui_context *ctx, const iui_renderer_ext_t *ext)
{
    if (!ctx)
        return false;

    uint64_t caps = 0;
    bool (*overflowed)(void *) = NULL;
    void (*text_vec)(float, float, const char *, float, int, uint32_t, void *) =
        NULL;
    if (ext) {
        if (ext->size < offsetof(iui_renderer_ext_t, caps))
            return false;

        /* Only a field that lies whole within @size counts: a partial one is
         * missing, not half read
         */
        if (ext->size >= offsetof(iui_renderer_ext_t, caps) + sizeof(ext->caps))
            caps = ext->caps & IUI_RENDERER_CAP_VECTOR_TEXT;
        if (ext->version >= 2u &&
            ext->size >= offsetof(iui_renderer_ext_t, overflowed) +
                             sizeof(ext->overflowed))
            overflowed = ext->overflowed;
        if (ext->version >= 3u &&
            ext->size >= offsetof(iui_renderer_ext_t, draw_text_vec) +
                             sizeof(ext->draw_text_vec))
            text_vec = ext->draw_text_vec;
    }

    /* The text width cache keys on the measuring source (see
     * iui_text_is_raster()), so it needs no flush when the source changes.
     */
    ctx->renderer_caps = (uint32_t) caps;
    ctx->renderer_overflowed = overflowed;
    ctx->renderer_text_vec = text_vec;
    return true;
}

/* IDs the frame ID set stores: a quarter of its slots stay empty, and at least
 * one does, so the probe of frame_id_claim() always ends, even for
 * IUI_MAX_FOCUSABLE_WIDGETS of 1 (two slots, of which a quarter is none)
 */
static int frame_id_limit(void)
{
    enum { SLOTS = IUI_FRAME_ID_SLOTS };
    int limit = SLOTS - SLOTS / 4;
    return limit >= SLOTS ? SLOTS - 1 : limit;
}

bool iui_get_memory_stats(iui_context *ctx, iui_memory_stats_t *out, bool reset)
{
    if (!ctx || !out)
        return false;

    *out = (iui_memory_stats_t) {0};
    size_t accounted = 0;
#define ADD(category, member)               \
    do {                                    \
        size_t bytes = sizeof(ctx->member); \
        accounted += bytes;                 \
        out->category += bytes;             \
    } while (0);
    IUI_CONTEXT_ACCOUNTED(ADD)
#undef ADD
    out->core = sizeof(*ctx) - accounted;

    const iui_memory_marks *m = &ctx->marks;
#define MARK(field, peak, capacity) \
    out->field = (iui_memory_mark_t) {(uint32_t) (peak), (uint32_t) (capacity)}
    MARK(windows_used, ctx->num_windows, IUI_MAX_WINDOWS);
    MARK(box_depth, m->box_depth, IUI_MAX_LAYOUT_DEPTH);
    MARK(focus_widgets, m->focus_widgets, IUI_MAX_FOCUSABLE_WIDGETS);
    MARK(frame_ids, m->frame_ids, frame_id_limit());
    MARK(clip_depth, m->clip_depth, IUI_CLIP_STACK_SIZE);
    MARK(id_depth, m->id_depth, IUI_ID_STACK_SIZE);
    MARK(input_layers, m->input_layers, IUI_MAX_INPUT_LAYERS);
    MARK(blocking_regions, m->blocking_regions, IUI_MAX_BLOCKING_REGIONS);
    MARK(modal_depth, m->modal_depth, IUI_MODAL_STACK_DEPTH);
#if IUI_TEXT_CACHE_SIZE > 0
    MARK(text_cache_entries, m->text_cache_entries, IUI_TEXT_CACHE_SIZE);
#endif
#undef MARK

    if (reset) {
        /* The text cache only grows: its mark is its fill, not a peak */
        uint32_t cache_entries = m->text_cache_entries;
        ctx->marks = (iui_memory_marks) {.text_cache_entries = cache_entries};
    }
    return true;
}

const iui_theme_t *iui_get_theme(const iui_context *ctx)
{
    return ctx ? &ctx->colors : NULL;
}

const iui_theme_t *iui_theme_light(void)
{
    return &g_theme_light;
}

const iui_theme_t *iui_theme_dark(void)
{
    return &g_theme_dark;
}

void iui_set_theme(iui_context *ctx, const iui_theme_t *theme)
{
    if (!ctx || !theme)
        return;
    ctx->colors = *theme;
}

/* A table of floats (a token struct) holds distances or sizes in px: finite,
 * not negative, at most 4096, and above zero from the field @positive_from on
 */
static bool style_table_valid(const void *table,
                              size_t bytes,
                              size_t positive_from)
{
    for (size_t i = 0; i < bytes / sizeof(float); i++) {
        float v;
        memcpy(&v, (const char *) table + i * sizeof(float), sizeof(v));
        if (!isfinite(v) || v < 0.f || v > 4096.f ||
            (i >= positive_from && v == 0.f))
            return false;
    }
    return true;
}

bool iui_set_style(iui_context *ctx, const iui_style *style)
{
    if (!ctx || !style || style->version != IUI_STYLE_VERSION ||
        style->size < sizeof(*style))
        return false;

    /* Check every table first, so a bad one leaves the context as it was. The
     * ten roles of iui_text_style_t are the last ten sizes of the scale; the
     * five display and headline sizes before them may stay 0.
     */
    if ((style->typography &&
         !style_table_valid(style->typography, sizeof(*style->typography),
                            5)) ||
        (style->shapes &&
         !style_table_valid(style->shapes, sizeof(*style->shapes), SIZE_MAX)) ||
        (style->spacing &&
         !style_table_valid(style->spacing, sizeof(*style->spacing), SIZE_MAX)))
        return false;

    if (style->typography)
        ctx->typography = *style->typography;
    if (style->shapes)
        ctx->shapes = *style->shapes;
    if (style->spacing)
        ctx->spacing = *style->spacing;
    return true;
}

void iui_status_report(iui_context *ctx,
                       iui_status status,
                       iui_status_detail_t detail)
{
    if (ctx->status != IUI_OK)
        return;
    ctx->status = status;
    ctx->status_detail = detail;
}

iui_status iui_get_status(const iui_context *ctx)
{
    return ctx ? ctx->status : IUI_OK;
}

iui_status_detail_t iui_get_status_detail(const iui_context *ctx)
{
    return ctx ? ctx->status_detail : IUI_DETAIL_NONE;
}

bool iui_push_id(iui_context *ctx, const void *data, size_t size)
{
    if (!ctx || (!data && size != 0))
        return false;
    if (ctx->id_stack_index >= IUI_ID_STACK_SIZE) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_ID_STACK);
        return false;
    }

    iui_mark(&ctx->marks.id_depth, ctx->id_stack_index + 1);
    uint32_t key = iui_hash(data, size);
    uint32_t seed = iui_id_seed(ctx);
    ctx->id_stack[ctx->id_stack_index++] =
        iui_hash_extend(seed, &key, sizeof(key));
    return true;
}

void iui_pop_id(iui_context *ctx)
{
    if (ctx && ctx->id_stack_index > 0)
        ctx->id_stack_index--;
}

/* MD3 keyboard focus system
 *
 * Every focusable widget has an ID, unique within the frame, and a name key:
 * its label within the iui_push_id() scope it is drawn in. Tab navigation moves
 * between IDs; iui_set_focus() and iui_has_focus() refer to widgets by name
 * key, so a name resolves in the scope active at the call.
 */

/* Claim the nonzero @id for this frame.
 *
 * Returns false if a widget drawn earlier this frame has it. Once the set is
 * three quarters full, new IDs are no longer stored, so they are no longer
 * deduplicated.
 */
static bool frame_id_claim(iui_context *ctx, uint32_t id)
{
    enum { SLOTS = IUI_FRAME_ID_SLOTS }; /* whole, whatever its spelling */
    size_t slot = id % SLOTS;
    while (ctx->frame_ids[slot] != 0) {
        if (ctx->frame_ids[slot] == id)
            return false;
        slot = (slot + 1) % SLOTS;
    }

    if (ctx->frame_id_count < frame_id_limit()) {
        ctx->frame_ids[slot] = id;
        ctx->frame_id_count++;
        iui_mark(&ctx->marks.frame_ids, ctx->frame_id_count);
    } else {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_FRAME_IDS);
    }
    return true;
}

/* Window of a focusable widget as a 16-bit tag: its slot in the windows table
 * plus one, 0 for none, 0xFFFF for a full-screen surface (which is not in the
 * table). Windows are never moved or removed, so a tag stays valid.
 */
static uint16_t window_tag(const iui_context *ctx)
{
    const iui_window *w = ctx->current_window;
    if (!w)
        return 0;
    if (w >= ctx->windows && w < ctx->windows + IUI_MAX_WINDOWS)
        return (uint16_t) (w - ctx->windows + 1);
    return UINT16_MAX;
}

/* Offset that brings [@pos, @pos + @size) into [@lo, @lo + @extent): 0 if it is
 * inside already, and the start of a span longer than the view
 */
static float reveal_delta(float pos, float size, float lo, float extent)
{
    if (pos < lo)
        return pos - lo;
    if (pos + size > lo + extent)
        return fminf(pos + size - (lo + extent), pos - lo);
    return 0.f;
}

/* Ask the scroll region being drawn, if any, to show the focused widget at @r:
 * iui_scroll_end() applies the offset, once the content it was laid out in is
 * measured, so the rest of the frame is drawn consistently
 */
static void focus_reveal(iui_context *ctx, iui_rect_t r)
{
    if (!ctx->active_scroll)
        return;
    iui_rect_t view = ctx->scroll_viewport;
    ctx->reveal_scroll = ctx->active_scroll;
    ctx->reveal_dx = reveal_delta(r.x, r.width, view.x, view.width);
    ctx->reveal_dy = reveal_delta(r.y, r.height, view.y, view.height);
}

/* A coordinate in the 16-bit focus table */
static int16_t focus_coord(float v)
{
    return (int16_t) clamp_float(-32768.f, 32767.f, roundf(v));
}

static void register_focusable(iui_context *ctx,
                               uint32_t id,
                               uint32_t key,
                               iui_rect_t rect)
{
    uint16_t window = window_tag(ctx);

    /* Focus set by name before its widget was drawn lands on the first one */
    if (ctx->focus_by_name_pending && key == ctx->focused_key) {
        ctx->focused_widget_id = id;
        ctx->focus_by_name_pending = false;
    }

    /* Another widget with the focused name may take the focus over, but only in
     * the window the focused one was in (iui_label_id() already holds the ID
     * scope).
     */
    if (id == ctx->focused_widget_id) {
        ctx->focus_seen = true;
        ctx->focus_window = window;
        ctx->focus_window_known = true;
        if (ctx->focus_reveal) {
            ctx->focus_reveal = false;
            focus_reveal(ctx, rect);
        }
    } else if (key == ctx->focused_key &&
               (!ctx->focus_window_known || window == ctx->focus_window)) {
        if (!ctx->focus_key_match)
            ctx->focus_key_match = id;
        else
            ctx->focus_key_ambiguous = true;
    }

    if (iui_modal_blocks_input(ctx))
        return;
    if (ctx->focus_count >= IUI_MAX_FOCUSABLE_WIDGETS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_FOCUSABLE_WIDGETS);
        return;
    }

    if (id == ctx->focused_widget_id)
        ctx->focus_index = ctx->focus_count;
    ctx->focus_windows[ctx->focus_count] = window;
    ctx->focus_keys[ctx->focus_count] = key;
    ctx->focus_centers[ctx->focus_count][0] =
        focus_coord(rect.x + rect.width * .5f);
    ctx->focus_centers[ctx->focus_count][1] =
        focus_coord(rect.y + rect.height * .5f);
    ctx->focus_order[ctx->focus_count++] = id;
    iui_mark(&ctx->marks.focus_widgets, ctx->focus_count);
}

static uint32_t claim_id(iui_context *ctx,
                         uint32_t key,
                         iui_rect_t rect,
                         bool by_name)
{
    /* ID 0 means no widget */
    uint32_t base = by_name ? iui_widget_id_named(ctx, key)
                            : iui_widget_id_from_key(ctx, key, rect);
    uint32_t id = base ? base : 1;
    for (uint32_t n = 1; !frame_id_claim(ctx, id); n++) {
        id = iui_hash_extend(base, &n, sizeof(n));
        if (!id)
            id = 1;
    }
    return id;
}

uint32_t iui_widget_claim(iui_context *ctx,
                          const char *label,
                          iui_rect_t rect,
                          uint32_t *key_out)
{
    uint32_t key = iui_label_id(ctx, label);
    if (key_out)
        *key_out = key;
    return claim_id(ctx, key, rect, false);
}

uint32_t iui_widget_register_key(iui_context *ctx,
                                 uint32_t key,
                                 iui_rect_t rect,
                                 bool by_name)
{
    uint32_t id = claim_id(ctx, key, rect, by_name);
    register_focusable(ctx, id, key, rect);
    return id;
}

uint32_t iui_widget_register(iui_context *ctx,
                             const char *label,
                             iui_rect_t rect)
{
    return iui_widget_register_key(ctx, iui_label_id(ctx, label), rect, false);
}

/* Set focus to a widget by name, resolved in the current ID scope */
void iui_set_focus(iui_context *ctx, const char *id)
{
    if (!ctx)
        return;
    ctx->focus_index = -1;
    ctx->focus_by_name_pending = false;
    ctx->focused_edit = NULL; /* a text field gives up editing */
    ctx->focused_key = id ? iui_label_id(ctx, id) : 0;
    ctx->focused_widget_id = ctx->focused_key;
    ctx->focus_window_known = false;
    if (!id)
        return;

    for (int i = 0; i < ctx->focus_count; ++i) {
        if (ctx->focus_keys[i] == ctx->focused_key) {
            ctx->focused_widget_id = ctx->focus_order[i];
            ctx->focus_window = ctx->focus_windows[i];
            ctx->focus_window_known = true;
            ctx->focus_index = i;
            return;
        }
    }
    /* Not drawn yet (this frame or the last): resolve when it registers */
    ctx->focus_by_name_pending = true;
}

/* Check if the focused widget has the given name in the current ID scope */
bool iui_has_focus(const iui_context *ctx, const char *id)
{
    if (!ctx || !id || ctx->focused_widget_id == 0)
        return false;
    return ctx->focused_key == iui_label_id(ctx, id);
}

/* Internal: Check if widget with given ID is focused */
bool iui_widget_is_focused(const iui_context *ctx, uint32_t id)
{
    return id != 0 && ctx->focused_widget_id == id &&
           !iui_modal_blocks_input(ctx);
}

/* Clear all keyboard focus */
void iui_clear_focus(iui_context *ctx)
{
    iui_set_focus(ctx, NULL);
}

/* Move focus to the next focusable widget (Tab key) */
void iui_focus_next(iui_context *ctx)
{
    if (!ctx)
        return;
    ctx->focus_navigation_pending = true;
    ctx->focus_navigation_direction = 1;
    ctx->focus_move = 0;
}

/* Move focus to the previous focusable widget (Shift+Tab) */
void iui_focus_prev(iui_context *ctx)
{
    if (!ctx)
        return;
    ctx->focus_navigation_pending = true;
    ctx->focus_navigation_direction = -1;
    ctx->focus_move = 0;
}

/* Move focus to the nearest focusable widget in direction @dir */
void iui_focus_move(iui_context *ctx, iui_focus_direction dir)
{
    if (!ctx || dir < IUI_FOCUS_UP || dir > IUI_FOCUS_RIGHT)
        return;
    ctx->focus_move = dir;
    ctx->focus_navigation_pending = false;
}

/* Get the currently focused widget ID (0 if none) */
uint32_t iui_get_focused_id(const iui_context *ctx)
{
    return ctx ? ctx->focused_widget_id : 0;
}

/* Outside an ID scope a widget's ID depends on its position, so a row added
 * above the focused widget gives it a new ID. If the focused ID was not drawn
 * this frame but a widget with its name was in the same window, focus follows
 * the name. When several were, which one is meant is unknown: focus is cleared
 * rather than given to a control the user never chose.
 */
static void focus_follow_name(iui_context *ctx)
{
    if (ctx->focused_widget_id == 0 || ctx->focus_by_name_pending ||
        ctx->focus_seen || !ctx->focus_key_match)
        return;

    if (ctx->focus_key_ambiguous) {
        iui_clear_focus(ctx);
        return;
    }

    ctx->focused_widget_id = ctx->focus_key_match;
    ctx->focus_index = -1;
    for (int i = 0; i < ctx->focus_count; i++) {
        if (ctx->focus_order[i] == ctx->focus_key_match) {
            ctx->focus_index = i;
            break;
        }
    }
}

/* Entry of the focus table that focus moves to from entry @cur in direction
 * @dir: among the entries in the same window that lie that way (their centers
 * farther along @dir), the one nearest by straight distance, preferring those
 * within about 60 degrees of @dir over the rest (the first drawn on a tie).
 * With none that way, the one at the opposite end that is nearest across, so
 * focus wraps to the far side of a grid row or column. @cur itself if it is
 * alone.
 */
static int focus_scan(const iui_context *ctx, int cur, int dir)
{
    const int vertical = dir == IUI_FOCUS_UP || dir == IUI_FOCUS_DOWN;
    const int sign = dir == IUI_FOCUS_DOWN || dir == IUI_FOCUS_RIGHT ? 1 : -1;
    const int16_t *c = ctx->focus_centers[cur];
    const int along = c[vertical], across = c[!vertical];

    /* The cost is a squared distance, past 32 bits for a far entry; entries
     * outside the cone cost more than any inside it
     */
    const long long outside = 1ll << 40;
    long long best_cost = 0;
    int best = -1, far = INT_MAX;

    for (int i = 0; i < ctx->focus_count; i++) {
        if (i == cur || ctx->focus_windows[i] != ctx->focus_windows[cur])
            continue;
        const int16_t *r = ctx->focus_centers[i];
        int dist = sign * (r[vertical] - along);
        int lateral = r[!vertical] - across;
        if (lateral < 0)
            lateral = -lateral;
        long long cost =
            (long long) dist * dist + (long long) lateral * lateral;
        if (dist > 0 && 2 * dist < lateral)
            cost += outside;
        if (dist > 0 && (best < 0 || cost < best_cost)) {
            best = i;
            best_cost = cost;
        }
        if (sign * r[vertical] < far)
            far = sign * r[vertical];
    }
    if (best >= 0)
        return best;

    /* Nothing that way: wrap to the far end (the entry itself competes) */
    for (int i = 0; i < ctx->focus_count; i++) {
        if (ctx->focus_windows[i] != ctx->focus_windows[cur])
            continue;
        const int16_t *r = ctx->focus_centers[i];
        long long dist = sign * r[vertical] - far;
        long long lateral = r[!vertical] - across;
        if (lateral < 0)
            lateral = -lateral;
        long long cost = dist + 8 * lateral; /* the same column or row first */
        if (best < 0 || cost < best_cost) {
            best = i;
            best_cost = cost;
        }
    }
    return best < 0 ? cur : best;
}

/* Give focus to entry @index of the focus table */
static void focus_entry(iui_context *ctx, int index)
{
    ctx->focus_index = index;
    ctx->focused_widget_id = ctx->focus_order[index];
    ctx->focused_key = ctx->focus_keys[index];
    ctx->focus_window = ctx->focus_windows[index];
    ctx->focus_window_known = true;
    ctx->focus_by_name_pending = false;
}

void iui_widget_focus(iui_context *ctx, uint32_t id)
{
    for (int i = 0; i < ctx->focus_count; i++) {
        if (ctx->focus_order[i] == id) {
            focus_entry(ctx, i);
            return;
        }
    }
}

/* Move focus to entry @index, and the region it is in to show it */
static void focus_commit(iui_context *ctx, int index)
{
    if (ctx->focus_order[index] != ctx->focused_widget_id)
        ctx->focused_edit = NULL; /* focus leaves the text field it was in */
    focus_entry(ctx, index);
    ctx->focus_reveal = true;
}

void iui_process_focus_navigation(iui_context *ctx)
{
    focus_follow_name(ctx);
    ctx->focus_reveal = false;
    ctx->reveal_scroll = NULL;

    int move = ctx->focus_move;
    bool tab = ctx->focus_navigation_pending;
    ctx->focus_move = 0;
    ctx->focus_navigation_pending = false;
    if (ctx->focus_count == 0 || (!move && !tab))
        return;

    int max_index = ctx->focus_count - 1;
    int index = ctx->focus_index;
    if (index < 0 || index > max_index) {
        /* With no current focus, start from the beginning, or from the end for
         * Shift+Tab
         */
        index = tab && ctx->focus_navigation_direction < 0 ? max_index : 0;
    } else if (tab) {
        /* Move in direction with wrap-around within bounds */
        index += ctx->focus_navigation_direction;
        if (index > max_index)
            index = 0;
        else if (index < 0)
            index = max_index;
    } else {
        index = focus_scan(ctx, index, move);
    }
    focus_commit(ctx, index);
}

#ifdef CONFIG_FEATURE_FOCUS
/* Draw focus ring around a rect (MD3 spec: 3dp width, 2dp offset, primary
 * color)
 */
void iui_draw_focus_ring(iui_context *ctx,
                         iui_rect_t bounds,
                         float corner_radius)
{
    /* MD3 focus ring: 3dp stroke, 2dp offset from component edge */
    float offset = IUI_FOCUS_RING_OFFSET;
    float stroke = IUI_FOCUS_RING_WIDTH;

    iui_rect_t ring = bounds;
    expand_rect(&ring, offset + stroke);

    /* A stroke in the primary color (MD3 spec). Without arcs the ring is cut
     * out with the color of the surface behind the widget: windows are filled
     * with surface_container_high, the screen and full-screen surfaces with
     * surface.
     */
    uint32_t behind = ctx->current_window && !ctx->surface.active
                          ? ctx->colors.surface_container_high
                          : ctx->colors.surface;
    iui_draw_round_outline(ctx, ring, corner_radius + offset + stroke, stroke,
                           ctx->colors.primary, behind);
}

/* The high-contrast variant adds a two-pixel outline just inside the widget,
 * where it is not lost against a fill of the primary color
 */
void iui_draw_focus_inner(iui_context *ctx,
                          iui_rect_t bounds,
                          float corner_radius)
{
    if (ctx->colors.focus_ring)
        iui_draw_round_outline(ctx, bounds, corner_radius, 2.f,
                               ctx->colors.focus_ring, 0);
}
#else
/* Stub: Focus ring disabled - draw nothing */
void iui_draw_focus_ring(iui_context *ctx,
                         iui_rect_t bounds,
                         float corner_radius)
{
    (void) ctx;
    (void) bounds;
    (void) corner_radius;
}

void iui_draw_focus_inner(iui_context *ctx,
                          iui_rect_t bounds,
                          float corner_radius)
{
    (void) ctx;
    (void) bounds;
    (void) corner_radius;
}
#endif /* CONFIG_FEATURE_FOCUS */

/* WCAG accessibility - Color contrast utilities */

#ifdef CONFIG_FEATURE_ACCESSIBILITY
/* Apply sRGB gamma correction to a single channel (0-255 -> 0.0-1.0 linear) */
static float srgb_to_linear(uint8_t channel)
{
    float c = (float) channel / 255.f;
    /* WCAG 2.1 formula: threshold at 0.04045 (updated May 2021; was 0.03928) */
    if (c <= 0.04045f)
        return c / 12.92f;
    return powf((c + 0.055f) / 1.055f, 2.4f);
}

float iui_relative_luminance(uint32_t color)
{
    /* Extract RGB from 0xAARRGGBB format */
    uint8_t r = (color >> 16) & 0xFF, g = (color >> 8) & 0xFF, b = color & 0xFF;

    /* Convert to linear RGB */
    float r_lin = srgb_to_linear(r), g_lin = srgb_to_linear(g),
          b_lin = srgb_to_linear(b);

    /* WCAG relative luminance formula
     *
     * Coefficients based on human perception (green most sensitive)
     */
    return 0.2126f * r_lin + 0.7152f * g_lin + 0.0722f * b_lin;
}

float iui_contrast_ratio(uint32_t color1, uint32_t color2)
{
    float l1 = iui_relative_luminance(color1);
    float l2 = iui_relative_luminance(color2);

    /* Ensure l1 is the lighter color (higher luminance) */
    if (l2 > l1) {
        float tmp = l1;
        l1 = l2;
        l2 = tmp;
    }

    /* WCAG contrast ratio formula */
    return (l1 + 0.05f) / (l2 + 0.05f);
}

int iui_theme_validate_contrast(const iui_theme_t *theme)
{
    if (!theme)
        return -1;

    const uint32_t pairs[][2] = {
        {theme->on_surface, theme->surface},
        {theme->on_surface_variant, theme->surface_variant},
        {theme->on_primary, theme->primary},
        {theme->on_primary_container, theme->primary_container},
        {theme->on_secondary, theme->secondary},
        {theme->on_secondary_container, theme->secondary_container},
        {theme->on_tertiary, theme->tertiary},
        {theme->on_tertiary_container, theme->tertiary_container},
        {theme->on_error, theme->error},
        {theme->on_error_container, theme->error_container},
        {theme->inverse_on_surface, theme->inverse_surface},
        {theme->on_surface, theme->surface_container},
        {theme->on_surface, theme->surface_container_high},
        {theme->on_surface, theme->surface_container_highest},
    };
    int failures = 0;
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); ++i) {
        if (iui_contrast_ratio(pairs[i][0], pairs[i][1]) < IUI_WCAG_AA_NORMAL)
            failures++;
    }

    return failures;
}

/* Accessibility - Screen reader support */

void iui_set_a11y_callbacks(iui_context *ctx, const iui_a11y_callbacks *cbs)
{
    if (ctx)
        ctx->a11y_callbacks = cbs ? *cbs : (iui_a11y_callbacks) {0};
}

void iui_announce(iui_context *ctx, const char *text, iui_a11y_live_t priority)
{
    if (!ctx || !ctx->a11y_callbacks.announce || !text)
        return;
    ctx->a11y_callbacks.announce(text, priority, ctx->a11y_callbacks.user);
}

void iui_a11y_notify(iui_context *ctx, const iui_a11y_event_t *event)
{
    if (!ctx || !event || !event->widget)
        return;
    const iui_a11y_callbacks *cb = &ctx->a11y_callbacks;
    switch (event->type) {
    case IUI_A11Y_EVENT_FOCUS:
        if (cb->on_focus)
            cb->on_focus(event->widget, event->bounds, cb->user);
        break;
    case IUI_A11Y_EVENT_STATE:
        if (cb->on_state && event->old_state != event->new_state)
            cb->on_state(event->widget, event->old_state, event->new_state,
                         cb->user);
        break;
    case IUI_A11Y_EVENT_VALUE:
        if (cb->on_value && event->old_value != event->new_value)
            cb->on_value(event->widget, event->old_value, event->new_value,
                         cb->user);
        break;
    }
}

static const char *a11y_role_name(iui_a11y_role_t role)
{
    static const char *role_names[] = {
        "none",        /* a11y_role_none */
        "button",      /* a11y_role_button */
        "checkbox",    /* a11y_role_checkbox */
        "radio",       /* a11y_role_radio */
        "switch",      /* a11y_role_switch */
        "slider",      /* a11y_role_slider */
        "textfield",   /* a11y_role_textfield */
        "combobox",    /* a11y_role_combobox */
        "menu",        /* a11y_role_menu */
        "menuitem",    /* a11y_role_menuitem */
        "tab",         /* a11y_role_tab */
        "tabpanel",    /* a11y_role_tabpanel */
        "dialog",      /* a11y_role_dialog */
        "alertdialog", /* a11y_role_alertdialog */
        "alert",       /* a11y_role_alert */
        "status",      /* a11y_role_status */
        "progressbar", /* a11y_role_progressbar */
        "link",        /* a11y_role_link */
        "heading",     /* a11y_role_heading */
        "list",        /* a11y_role_list */
        "listitem",    /* a11y_role_listitem */
        "img",         /* a11y_role_img */
        "search",      /* a11y_role_search */
        "scrollbar",   /* a11y_role_scrollbar */
    };
    int idx = (int) role;
    if (idx < 0 || idx >= (int) (sizeof(role_names) / sizeof(role_names[0])))
        return "unknown";
    return role_names[idx];
}

/* Return the number of bytes actually appended, even after truncation. */
static size_t append_description(char *buffer,
                                 size_t capacity,
                                 size_t offset,
                                 const char *format,
                                 ...)
{
    size_t remaining = capacity - offset;
    if (remaining <= 1)
        return offset;

    va_list args;
    va_start(args, format);
    size_t count = iui_vformat(buffer + offset, remaining, format, args);
    va_end(args);
    return offset + (count < remaining ? count : remaining - 1);
}

int iui_a11y_describe(const iui_a11y_hint *hint, char *buf, size_t buf_size)
{
    if (!buf || buf_size == 0)
        return 0;
    buf[0] = '\0';
    if (!hint)
        return 0;
    if (buf_size > INT_MAX)
        buf_size = INT_MAX;

    size_t written = 0;
    if (hint->label)
        written = append_description(buf, buf_size, written, "%s", hint->label);
    if (hint->role != IUI_A11Y_ROLE_NONE)
        written =
            append_description(buf, buf_size, written, "%s%s",
                               written ? ", " : "", a11y_role_name(hint->role));

    if (hint->role == IUI_A11Y_ROLE_SLIDER ||
        hint->role == IUI_A11Y_ROLE_PROGRESSBAR) {
        if (hint->value_text && *hint->value_text) {
            written = append_description(buf, buf_size, written, ", %s",
                                         hint->value_text);
        } else {
            char now[48], max[48]; /* sign, 39 digits at most, NUL */
            iui_format_float(now, sizeof(now), "%.0f", hint->value_now);
            iui_format_float(max, sizeof(max), "%.0f", hint->value_max);
            written = append_description(buf, buf_size, written, ", %s of %s",
                                         now, max);
        }
    }
    if (hint->set_size > 0 && hint->position_in_set > 0)
        written = append_description(buf, buf_size, written, ", %d of %d",
                                     hint->position_in_set, hint->set_size);

    static const struct {
        uint32_t flag;
        const char *name;
    } states[] = {
        {IUI_A11Y_STATE_CHECKED, "checked"},
        {IUI_A11Y_STATE_SELECTED, "selected"},
        {IUI_A11Y_STATE_DISABLED, "disabled"},
        {IUI_A11Y_STATE_EXPANDED, "expanded"},
        {IUI_A11Y_STATE_COLLAPSED, "collapsed"},
        {IUI_A11Y_STATE_PRESSED, "pressed"},
        {IUI_A11Y_STATE_FOCUSED, "focused"},
        {IUI_A11Y_STATE_BUSY, "busy"},
        {IUI_A11Y_STATE_INVALID, "invalid"},
        {IUI_A11Y_STATE_REQUIRED, "required"},
        {IUI_A11Y_STATE_READONLY, "read-only"},
        {IUI_A11Y_STATE_MULTISELECTABLE, "multi-selectable"},
        {IUI_A11Y_STATE_HASPOPUP, "has popup"},
    };
    for (size_t i = 0; i < sizeof(states) / sizeof(states[0]); ++i) {
        if (hint->state & states[i].flag)
            written = append_description(buf, buf_size, written, "%s%s",
                                         written ? ", " : "", states[i].name);
    }

    if (hint->description && *hint->description)
        written = append_description(buf, buf_size, written, ". %s",
                                     hint->description);
    if (hint->hint && *hint->hint)
        written =
            append_description(buf, buf_size, written, ". %s", hint->hint);
    return (int) written;
}
#endif /* CONFIG_FEATURE_ACCESSIBILITY */

/* Input layer system */

/* Internal: Swap double buffers at frame start */
void iui_input_layer_frame_begin(iui_context *ctx)
{
    /* Swap buffers: previous write buffer becomes read buffer */
    ctx->input_layer.current_buffer = 1 - ctx->input_layer.current_buffer;
    /* Clear the new write buffer for this frame's registrations */
    ctx->input_layer.region_count[ctx->input_layer.current_buffer] = 0;
}

bool iui_push_layer(iui_context *ctx, int *layer_id)
{
    iui_layer_state_t *in = &ctx->input_layer;
    if (in->layer_depth >= IUI_MAX_INPUT_LAYERS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_INPUT_LAYERS);
        return false;
    }

    /* Hand out an ID once; the surface keeps it so regions it registers in one
     * frame match the layer it pushes in the next.
     */
    if (*layer_id <= 0) {
        if (in->next_layer_id == INT_MAX)
            in->next_layer_id = 0;
        *layer_id = ++in->next_layer_id;
    }

    in->layer_stack[in->layer_depth].id = *layer_id;
    in->layer_stack[in->layer_depth++].modal = ctx->modal.rendering;
    iui_mark(&ctx->marks.input_layers, in->layer_depth);
    return true;
}

void iui_remove_layer(iui_context *ctx, int layer_id)
{
    iui_layer_state_t *in = &ctx->input_layer;
    if (layer_id <= 0)
        return;

    for (int i = in->layer_depth - 1; i >= 0; i--) {
        if (in->layer_stack[i].id != layer_id)
            continue;
        in->layer_depth--;
        memmove(&in->layer_stack[i], &in->layer_stack[i + 1],
                (size_t) (in->layer_depth - i) * sizeof(in->layer_stack[0]));
        return;
    }
}

static int current_layer_id(const iui_layer_state_t *in)
{
    return in->layer_depth > 0 ? in->layer_stack[in->layer_depth - 1].id : 0;
}

bool iui_register_region(iui_context *ctx, iui_rect_t bounds, bool window)
{
    iui_layer_state_t *in = &ctx->input_layer;
    int modal = ctx->modal.rendering;

    /* Inside a modal: a press or release here is inside the top owner. Only a
     * surface layered inside the modal's content (a standard sheet) is stored,
     * to block the rest of that content.
     */
    if (modal > 0) {
        if (modal == ctx->modal.depth && (ctx->mouse_released & IUI_MOUSE_LEFT))
            iui_modal_note_inside(ctx,
                                  in_rect(&bounds, ctx->left_release_press_pos),
                                  in_rect(&bounds, ctx->left_release_pos));
        if (in->layer_depth == 0 ||
            in->layer_stack[in->layer_depth - 1].modal != modal)
            return true;
    }

    int buf = in->current_buffer;
    if (in->region_count[buf] >= IUI_MAX_BLOCKING_REGIONS) {
        iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_BLOCKING_REGIONS);
        return false;
    }

    iui_mark(&ctx->marks.blocking_regions, in->region_count[buf] + 1);
    in->regions[buf][in->region_count[buf]++] = (iui_block_region_t) {
        .bounds = bounds,
        .layer_id = current_layer_id(in),
        .modal = modal,
        .window = window,
    };
    return true;
}

/* True if a surface drawn last frame covers @pos and is not the surface drawing
 * now. Only surfaces drawn in the same modal's content (or outside any modal)
 * count: content of a modal owner is drawn above every surface outside it.
 * Windows count only for the content of another window: what is drawn outside
 * windows is not ordered against them.
 */
bool iui_layer_blocks_point(const iui_context *ctx, iui_vec2 pos)
{
    const iui_layer_state_t *in = &ctx->input_layer;
    int read_buf = 1 - in->current_buffer;

    /* Surfaces drawn later are on top, so the last match wins. */
    for (int i = in->region_count[read_buf] - 1; i >= 0; i--) {
        const iui_block_region_t *reg = &in->regions[read_buf][i];
        if (reg->window && !ctx->current_window)
            continue;
        if (reg->modal == ctx->modal.rendering && in_rect(&reg->bounds, pos))
            return reg->layer_id != current_layer_id(in);
    }
    return false;
}

/* Per-Frame Field Tracking
 *
 * Prevents stale state when the focused text field or the active slider is
 * conditionally hidden: each widget reports itself while drawn, and state is
 * cleared at frame end if its owner was not drawn. Only the one focused field
 * and the one active slider are compared, so any number of fields can be drawn
 * per frame.
 */

void iui_field_tracking_frame_begin(iui_context *ctx)
{
    ctx->field_tracking = (iui_field_tracking) {
        .edit_at_begin = ctx->focused_edit,
        .slider_at_begin = ctx->slider.active_id & IUI_SLIDER_ID_MASK,
    };
}

void iui_register_textfield(iui_context *ctx, const void *buffer)
{
    if (buffer && buffer == ctx->focused_edit)
        ctx->field_tracking.edit_seen = true;
}

void iui_register_slider(iui_context *ctx, uint32_t slider_id)
{
    if (slider_id && slider_id == (ctx->slider.active_id & IUI_SLIDER_ID_MASK))
        ctx->field_tracking.slider_seen = true;
}

void iui_field_tracking_frame_end(iui_context *ctx)
{
    /* A focus or drag that began this frame was set by a widget being drawn;
     * one carried over from the previous frame needs its widget drawn again.
     */
    const iui_field_tracking *t = &ctx->field_tracking;
    if (ctx->focused_edit && ctx->focused_edit == t->edit_at_begin &&
        !t->edit_seen)
        ctx->focused_edit = NULL;

    uint32_t active_slider = ctx->slider.active_id & IUI_SLIDER_ID_MASK;
    if (active_slider != 0 && active_slider == t->slider_at_begin &&
        !t->slider_seen) {
        ctx->slider.active_id = 0;
        ctx->slider.drag_offset = 0.f;
        ctx->slider.anim_t = 0.f;
    }
}

bool iui_button(iui_context *ctx, const iui_button_options *options)
{
    if (!ctx || !options)
        return false;
    switch (options->kind) {
#ifdef CONFIG_MODULE_BASIC
    case IUI_BUTTON_KIND_TEXT:
        return btn_text(ctx, options->label, options->alignment,
                        options->style);
#endif
#ifdef CONFIG_MODULE_ACTION
    case IUI_BUTTON_KIND_ICON:
        return btn_icon(ctx, options->icon, options->icon_style,
                        options->selected);
    case IUI_BUTTON_KIND_FAB:
        return btn_fab(ctx, options->x, options->y, options->icon,
                       options->fab_size);
    case IUI_BUTTON_KIND_EXTENDED_FAB:
        return btn_fab_extended(ctx, options->x, options->y, options->icon,
                                options->label);
    case IUI_BUTTON_KIND_FAB_MENU:
        return btn_fab_menu(ctx, options);
#endif
    default:
        return false;
    }
}
