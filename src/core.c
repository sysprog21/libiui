#include <limits.h>

#include "internal.h"

/* MD3 Runtime Validation - global state (when enabled) */
#ifdef IUI_MD3_RUNTIME_VALIDATION
iui_md3_validation_state_t g_md3_validation;
#endif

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

static bool config_is_valid(const iui_config_t *config)
{
    if (!config || !config->buffer ||
        config->buffer_size < sizeof(iui_context) ||
        (uintptr_t) config->buffer % _Alignof(iui_context) != 0 ||
        !isfinite(config->font_height) || config->font_height <= 0.f ||
        !config->renderer.draw_box || !config->renderer.set_clip_rect)
        return false;

    const iui_vector_t *vector = config->vector;
    if (vector && (!vector->path_move || !vector->path_line ||
                   !vector->path_curve || !vector->path_stroke))
        return false;

    return vector ||
           (config->renderer.draw_text && config->renderer.text_width);
}

iui_context *iui_init(const iui_config_t *config)
{
    if (!config_is_valid(config))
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
    iui_set_current_clip(ctx, (iui_clip_rect) {0, 0, UINT16_MAX, UINT16_MAX});

    /* Measurement and drawing must use the same font. */
    if (!ctx->renderer.draw_text || !ctx->renderer.text_width) {
        ctx->renderer.draw_text = NULL;
        ctx->renderer.text_width = NULL;
    }

    if (ctx->vector)
        ctx->font_ascent = iui_vector_font_ascent();

    return ctx;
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

bool iui_push_id(iui_context *ctx, const void *data, size_t size)
{
    if (!ctx || (!data && size != 0) ||
        ctx->id_stack_index >= IUI_ID_STACK_SIZE)
        return false;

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

/* MD3 keyboard focus system */

void iui_register_focusable(iui_context *ctx, uint32_t id)
{
    if (ctx->focus_count >= IUI_MAX_FOCUSABLE_WIDGETS ||
        (ctx->modal.active && !ctx->modal.rendering))
        return;

    if (id == ctx->focused_widget_id)
        ctx->focus_index = ctx->focus_count;
    ctx->focus_order[ctx->focus_count++] = id;
}

/* Set focus to a specific widget by its string identifier */
void iui_set_focus(iui_context *ctx, const char *id)
{
    if (!ctx)
        return;
    ctx->focused_widget_id = id ? iui_label_id(ctx, id) : 0;
    ctx->focus_index = -1;
    for (int i = 0; id && i < ctx->focus_count; ++i) {
        if (ctx->focus_order[i] == ctx->focused_widget_id) {
            ctx->focus_index = i;
            break;
        }
    }
}

/* Check if a widget currently has keyboard focus */
bool iui_has_focus(const iui_context *ctx, const char *id)
{
    if (!ctx || !id || ctx->focused_widget_id == 0)
        return false;
    return ctx->focused_widget_id == iui_label_id(ctx, id);
}

/* Internal: Check if widget with given ID is focused */
bool iui_widget_is_focused(const iui_context *ctx, uint32_t id)
{
    return ctx->focused_widget_id == id && id != 0;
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
}

/* Move focus to the previous focusable widget (Shift+Tab) */
void iui_focus_prev(iui_context *ctx)
{
    if (!ctx)
        return;
    ctx->focus_navigation_pending = true;
    ctx->focus_navigation_direction = -1;
}

/* Get the currently focused widget ID (0 if none) */
uint32_t iui_get_focused_id(const iui_context *ctx)
{
    return ctx ? ctx->focused_widget_id : 0;
}

void iui_process_focus_navigation(iui_context *ctx)
{
    if (!ctx->focus_navigation_pending)
        return;

    ctx->focus_navigation_pending = false;
    if (ctx->focus_count == 0)
        return;

    int min_index = 0;
    int max_index = ctx->focus_count - 1;

    /* If no current focus, start from beginning or end of valid range */
    if (ctx->focus_index < min_index || ctx->focus_index > max_index) {
        ctx->focus_index =
            (ctx->focus_navigation_direction > 0) ? min_index : max_index;
    } else {
        /* Move in direction with wrap-around within bounds */
        ctx->focus_index += ctx->focus_navigation_direction;
        if (ctx->focus_index > max_index)
            ctx->focus_index = min_index;
        else if (ctx->focus_index < min_index)
            ctx->focus_index = max_index;
    }

    /* Update focused widget ID */
    if (ctx->focus_index >= 0 && ctx->focus_index < ctx->focus_count)
        ctx->focused_widget_id = ctx->focus_order[ctx->focus_index];
}

#ifdef CONFIG_FEATURE_FOCUS
/* Draw focus ring around a rect (MD3 spec: 3dp width, 2dp offset, primary
 * color)
 */
void iui_draw_focus_ring(iui_context *ctx,
                         iui_rect_t bounds,
                         float corner_radius)
{
    if (!ctx->renderer.draw_box)
        return;

    /* MD3 focus ring: 3dp stroke, 2dp offset from component edge */
    float offset = IUI_FOCUS_RING_OFFSET;
    float stroke = IUI_FOCUS_RING_WIDTH;

    /* Expand bounds by offset */
    iui_rect_t ring = {
        .x = bounds.x - offset - stroke,
        .y = bounds.y - offset - stroke,
        .width = bounds.width + 2.f * (offset + stroke),
        .height = bounds.height + 2.f * (offset + stroke),
    };

    /* Adjust corner radius for outer ring */
    float outer_corner = corner_radius + offset + stroke;

    /* Use primary color for focus ring (MD3 spec) */
    uint32_t ring_color = ctx->colors.primary;

    /* Draw outer ring (full box) */
    iui_emit_box(ctx, ring, outer_corner, ring_color);

    /* Draw inner cutout with surface color to create ring effect */
    iui_rect_t inner = {
        .x = bounds.x - offset,
        .y = bounds.y - offset,
        .width = bounds.width + 2.f * offset,
        .height = bounds.height + 2.f * offset,
    };
    float inner_corner = corner_radius + offset;

    /* Use surface color to "cut out" the inner area */
    iui_emit_box(ctx, inner, inner_corner, ctx->colors.surface);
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

const iui_a11y_callbacks *iui_get_a11y_callbacks(const iui_context *ctx)
{
    if (!ctx)
        return NULL;

    const iui_a11y_callbacks *cbs = &ctx->a11y_callbacks;
    return (cbs->announce || cbs->on_focus || cbs->on_state || cbs->on_value)
               ? cbs
               : NULL;
}

void iui_announce(iui_context *ctx, const char *text, iui_a11y_live_t priority)
{
    if (!ctx || !ctx->a11y_callbacks.announce || !text)
        return;
    ctx->a11y_callbacks.announce(text, priority, ctx->a11y_callbacks.user);
}

void iui_a11y_notify_state(iui_context *ctx,
                           const iui_a11y_hint *widget,
                           uint32_t old_state,
                           uint32_t new_state)
{
    if (!ctx || !ctx->a11y_callbacks.on_state || !widget)
        return;
    if (old_state == new_state)
        return;
    ctx->a11y_callbacks.on_state(widget, old_state, new_state,
                                 ctx->a11y_callbacks.user);
}

void iui_a11y_notify_value(iui_context *ctx,
                           const iui_a11y_hint *widget,
                           float old_value,
                           float new_value)
{
    if (!ctx || !ctx->a11y_callbacks.on_value || !widget)
        return;
    if (old_value == new_value)
        return;
    ctx->a11y_callbacks.on_value(widget, old_value, new_value,
                                 ctx->a11y_callbacks.user);
}

void iui_a11y_notify_focus(iui_context *ctx,
                           const iui_a11y_hint *widget,
                           iui_rect_t bounds)
{
    if (!ctx || !ctx->a11y_callbacks.on_focus || !widget)
        return;
    ctx->a11y_callbacks.on_focus(widget, bounds, ctx->a11y_callbacks.user);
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
    int count = vsnprintf(buffer + offset, remaining, format, args);
    va_end(args);
    if (count < 0) {
        buffer[offset] = '\0';
        return offset;
    }
    return offset +
           ((size_t) count < remaining ? (size_t) count : remaining - 1);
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
            written =
                append_description(buf, buf_size, written, ", %.0f of %.0f",
                                   hint->value_now, hint->value_max);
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

int iui_push_layer(iui_context *ctx, int z_order)
{
    if (ctx->input_layer.layer_depth >= IUI_MAX_INPUT_LAYERS)
        return 0; /* Stack overflow */

    /* Generate unique layer ID */
    if (ctx->input_layer.next_layer_id == INT_MAX)
        ctx->input_layer.next_layer_id = 0;
    ctx->input_layer.next_layer_id++;
    int layer_id = ctx->input_layer.next_layer_id;

    /* Push onto stack with both ID and z_order for proper restoration */
    iui_layer_entry_t *entry =
        &ctx->input_layer.layer_stack[ctx->input_layer.layer_depth];
    entry->layer_id = layer_id;
    entry->z_order = z_order;

    ctx->input_layer.layer_depth++;
    ctx->input_layer.current_layer_id = layer_id;
    ctx->input_layer.current_z_order = z_order;

    return layer_id;
}

void iui_pop_layer(iui_context *ctx)
{
    if (ctx->input_layer.layer_depth <= 0)
        return;

    ctx->input_layer.layer_depth--;

    /* Restore previous layer's ID and z_order from stack */
    if (ctx->input_layer.layer_depth == 0) {
        ctx->input_layer.current_layer_id = 0;
        ctx->input_layer.current_z_order = 0;
    } else {
        /* Restore to previous stack entry */
        const iui_layer_entry_t *prev =
            &ctx->input_layer.layer_stack[ctx->input_layer.layer_depth - 1];
        ctx->input_layer.current_layer_id = prev->layer_id;
        ctx->input_layer.current_z_order = prev->z_order;
    }
}

bool iui_register_blocking_region(iui_context *ctx, iui_rect_t bounds)
{
    int buf = ctx->input_layer.current_buffer;
    if (ctx->input_layer.region_count[buf] >= IUI_MAX_BLOCKING_REGIONS)
        return false; /* Region limit reached */

    iui_block_region_t *reg =
        &ctx->input_layer.regions[buf][ctx->input_layer.region_count[buf]];
    reg->bounds = bounds;
    reg->layer_id = ctx->input_layer.current_layer_id;
    reg->z_order = ctx->input_layer.current_z_order;

    ctx->input_layer.region_count[buf]++;
    return true;
}

bool iui_should_process_input(iui_context *ctx, iui_rect_t bounds)
{
    if (ctx->modal.active && !ctx->modal.rendering) {
        return false;
    }

    /* No layers active = process all input */
    if (ctx->input_layer.layer_depth == 0) {
        return true;
    }

    /* Read from previous frame's buffer (double-buffering) */
    int read_buf = 1 - ctx->input_layer.current_buffer;
    int region_count = ctx->input_layer.region_count[read_buf];

    if (region_count == 0) {
        return true;
    }

    /* Later registrations win ties between overlapping regions. */
    const iui_block_region_t *top = NULL;
    for (int i = 0; i < region_count; i++) {
        const iui_block_region_t *reg = &ctx->input_layer.regions[read_buf][i];
        if (iui_rect_intersects(bounds, reg->bounds) &&
            (!top || reg->z_order >= top->z_order))
            top = reg;
    }

    return !top || ctx->input_layer.current_layer_id == top->layer_id;
}

int iui_get_current_layer(const iui_context *ctx)
{
    return ctx->input_layer.current_layer_id;
}

int iui_get_layer_depth(const iui_context *ctx)
{
    return ctx->input_layer.layer_depth;
}

/* Per-Frame Field ID Tracking
 * Prevents stale state bugs when widgets are conditionally hidden or their
 * render order changes. Text fields and sliders register themselves each frame.
 * State is cleared for fields not seen during the current frame.
 */

void iui_field_tracking_frame_begin(iui_context *ctx)
{
    memset(ctx->field_tracking.textfield_ids, 0,
           sizeof(ctx->field_tracking.textfield_ids));
    memset(ctx->field_tracking.slider_ids, 0,
           sizeof(ctx->field_tracking.slider_ids));
    ctx->field_tracking.textfield_count = 0;
    ctx->field_tracking.slider_count = 0;
    ctx->field_tracking.frame_number++;
}

/* Hash pointer to table index using multiplicative hash.
 * Simple >> 3 shift causes collisions for page-aligned allocations (4KB apart).
 * Knuth's multiplicative hash (golden ratio) provides better bit mixing.
 */
static inline uint32_t iui_ptr_hash_idx(const void *ptr, uint32_t mask)
{
    uint32_t h = (uint32_t) ((uintptr_t) ptr >> 3);
    h *= 2654435769u; /* 2^32 / phi (golden ratio) */
    return h & mask;
}

void iui_register_textfield(iui_context *ctx, void *buffer)
{
    if (!buffer)
        return;

    /* Hash index with linear probing for collisions */
    uint32_t idx = iui_ptr_hash_idx(buffer, IUI_MAX_TRACKED_TEXTFIELDS - 1);

    /* Probe entire table until finding empty slot or duplicate */
    for (int probe = 0; probe < IUI_MAX_TRACKED_TEXTFIELDS; probe++) {
        const void *cached = ctx->field_tracking.textfield_ids[idx];
        if (!cached) {
            /* Found empty slot, insert here */
            ctx->field_tracking.textfield_ids[idx] = buffer;
            ctx->field_tracking.textfield_count++;
            return;
        }
        if (cached == buffer) /* Already registered, done */
            return;

        /* Collision, continue probing */
        idx = (idx + 1) & (IUI_MAX_TRACKED_TEXTFIELDS - 1);
    }
}

void iui_register_slider(iui_context *ctx, uint32_t slider_id)
{
    if (slider_id == 0)
        return;

    /* Direct hash index with linear probing for collisions */
    uint32_t idx = slider_id & (IUI_MAX_TRACKED_SLIDERS - 1);

    /* Probe entire table until finding empty slot or duplicate */
    for (int probe = 0; probe < IUI_MAX_TRACKED_SLIDERS; probe++) {
        uint32_t cached = ctx->field_tracking.slider_ids[idx];
        if (!cached) {
            /* Found empty slot, insert here */
            ctx->field_tracking.slider_ids[idx] = slider_id;
            ctx->field_tracking.slider_count++;
            return;
        }
        if (cached == slider_id) {
            /* Already registered, done */
            return;
        }
        /* Collision, continue probing */
        idx = (idx + 1) & (IUI_MAX_TRACKED_SLIDERS - 1);
    }
}

bool iui_textfield_is_registered(const iui_context *ctx, const void *buffer)
{
    if (!buffer)
        return false;

    uint32_t idx = iui_ptr_hash_idx(buffer, IUI_MAX_TRACKED_TEXTFIELDS - 1);

    /* Probe entire table looking for match or empty slot */
    for (int probe = 0; probe < IUI_MAX_TRACKED_TEXTFIELDS; probe++) {
        const void *cached = ctx->field_tracking.textfield_ids[idx];
        if (cached == buffer)
            return true;
        if (!cached)
            return false;
        idx = (idx + 1) & (IUI_MAX_TRACKED_TEXTFIELDS - 1);
    }
    return false;
}

static bool iui_slider_is_registered(const iui_context *ctx, uint32_t slider_id)
{
    if (slider_id == 0)
        return false;

    uint32_t idx = slider_id & (IUI_MAX_TRACKED_SLIDERS - 1);

    /* Probe entire table looking for match or empty slot */
    for (int probe = 0; probe < IUI_MAX_TRACKED_SLIDERS; probe++) {
        uint32_t cached = ctx->field_tracking.slider_ids[idx];
        if (cached == slider_id)
            return true;
        if (!cached)
            return false;
        idx = (idx + 1) & (IUI_MAX_TRACKED_SLIDERS - 1);
    }
    return false;
}

void iui_field_tracking_frame_end(iui_context *ctx)
{
    /* Clear focused_edit if the text field was not rendered this frame */
    if (ctx->focused_edit &&
        !iui_textfield_is_registered(ctx, ctx->focused_edit))
        ctx->focused_edit = NULL;

    /* Clear slider state if the active slider was not rendered this frame.
     * Use IUI_SLIDER_ID_MASK to extract the 31-bit slider ID (ignoring
     * the animation flag in bit 31) for comparison against tracked sliders.
     */
    uint32_t active_slider = ctx->slider.active_id & IUI_SLIDER_ID_MASK;
    if (active_slider != 0 && !iui_slider_is_registered(ctx, active_slider)) {
        ctx->slider.active_id = 0;
        ctx->slider.drag_offset = 0.f;
        ctx->slider.anim_t = 0.f;
    }
}
