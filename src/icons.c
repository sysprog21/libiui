#include "internal.h"

/* MD3 icon drawing functions */

static void iui_draw_icon_search(iui_context *ctx,
                                 float cx,
                                 float cy,
                                 float size,
                                 uint32_t color)
{
    /* Magnifying glass: circle + diagonal handle. */
    float radius = size * 0.35f;
    float handle_len = size * 0.3f;

    iui_draw_circle_soft(ctx, cx - size * 0.1f, cy - size * 0.1f, radius, 0,
                         color, 1.5f);

    float start_x = cx + radius * 0.5f;
    float start_y = cy + radius * 0.5f;
    iui_draw_line_soft(ctx, start_x, start_y, start_x + handle_len,
                       start_y + handle_len, 1.5f, color);
}

static void iui_draw_icon_clear(iui_context *ctx,
                                float cx,
                                float cy,
                                float size,
                                uint32_t color)
{
    /* X mark: two crossed lines */
    float half = size * 0.35f;

    iui_draw_line_soft(ctx, cx - half, cy - half, cx + half, cy + half, 1.5f,
                       color);
    iui_draw_line_soft(ctx, cx - half, cy + half, cx + half, cy - half, 1.5f,
                       color);
}

static void iui_draw_icon_visibility(iui_context *ctx,
                                     float cx,
                                     float cy,
                                     float size,
                                     uint32_t color)
{
    /* Eye: ellipse shape with pupil */
    float w = size * 0.45f, h = size * 0.25f;

    /* Draw eye outline using arcs or fallback */
    iui_draw_arc_soft(ctx, cx, cy + h * 0.5f, w, IUI_PI + 0.5f,
                      2.f * IUI_PI - 0.5f, 1.5f, color);
    iui_draw_arc_soft(ctx, cx, cy - h * 0.5f, w, 0.5f, IUI_PI - 0.5f, 1.5f,
                      color);

    /* Pupil (small filled circle) */
    float pupil_r = size * 0.12f;
    iui_draw_circle_soft(ctx, cx, cy, pupil_r, color, 0, 0);
}

static void iui_draw_icon_visibility_off(iui_context *ctx,
                                         float cx,
                                         float cy,
                                         float size,
                                         uint32_t color)
{
    /* Eye with diagonal slash */
    iui_draw_icon_visibility(ctx, cx, cy, size, color);

    /* Diagonal slash */
    float half = size * 0.4f;
    iui_draw_line_soft(ctx, cx - half, cy + half, cx + half, cy - half, 2.f,
                       color);
}

void iui_draw_icon_check(iui_context *ctx,
                         float cx,
                         float cy,
                         float size,
                         uint32_t color)
{
    /* Checkmark: two connected lines forming a check */
    float w = size * 0.4f, h = size * 0.3f;

    /* Short leg going down-left to bottom */
    iui_draw_line_soft(ctx, cx - w * 0.6f, cy - h * 0.3f, cx - w * 0.1f,
                       cy + h * 0.7f, 2.f, color);
    /* Long leg going up-right */
    iui_draw_line_soft(ctx, cx - w * 0.1f, cy + h * 0.7f, cx + w * 0.6f,
                       cy - h * 0.5f, 2.f, color);
}

static void iui_draw_icon_error(iui_context *ctx,
                                float cx,
                                float cy,
                                float size,
                                uint32_t color)
{
    /* Exclamation mark: vertical line + dot */
    float bar_h = size * 0.35f;
    float dot_r = size * 0.08f;

    /* Vertical bar */
    iui_emit_box(ctx, (iui_rect_t) {cx - 1.5f, cy - bar_h, 3.f, bar_h * 1.4f},
                 1.f, color);

    /* Dot below */
    iui_draw_circle_soft(ctx, cx, cy + bar_h * 0.6f, dot_r, color, 0, 0);
}

void iui_draw_textfield_icon(iui_context *ctx,
                             iui_textfield_icon_t icon,
                             float cx,
                             float cy,
                             float size,
                             uint32_t color)
{
    switch (icon) {
    case IUI_TEXTFIELD_ICON_SEARCH:
        iui_draw_icon_search(ctx, cx, cy, size, color);
        break;
    case IUI_TEXTFIELD_ICON_CLEAR:
        iui_draw_icon_clear(ctx, cx, cy, size, color);
        break;
    case IUI_TEXTFIELD_ICON_VISIBILITY:
        iui_draw_icon_visibility(ctx, cx, cy, size, color);
        break;
    case IUI_TEXTFIELD_ICON_VISIBILITY_OFF:
        iui_draw_icon_visibility_off(ctx, cx, cy, size, color);
        break;
    case IUI_TEXTFIELD_ICON_CHECK:
        iui_draw_icon_check(ctx, cx, cy, size, color);
        break;
    case IUI_TEXTFIELD_ICON_ERROR:
        iui_draw_icon_error(ctx, cx, cy, size, color);
        break;
    default:
        break;
    }
}

/* Named icon drawing, shared by FABs, icon buttons, chips, tabs and lists */

/* Line-art icons: segments in units of half the icon size, from the center,
 * with a stroke-width multiplier.
 */
typedef struct {
    float x0, y0, x1, y1, stroke;
} icon_seg;

typedef struct {
    const char *name, *alias;
    const icon_seg *segs;
    int count;
} line_icon;

#define ICON(name, alias, ...)                      \
    {name, alias, (const icon_seg[]) {__VA_ARGS__}, \
     sizeof((icon_seg[]) {__VA_ARGS__}) / sizeof(icon_seg)}

static const line_icon line_icons[] = {
    /* Plus sign */
    ICON("add", "plus", {0, -1, 0, 1, 1}, {-1, 0, 1, 0, 1}),
    /* Pencil: body, tip, eraser end */
    ICON("edit",
         "pencil",
         {-.7f, .7f, .5f, -.5f, 1},
         {.5f, -.5f, .7f, -.7f, .8f},
         {-.7f, .7f, -.5f, .9f, 1}),
    ICON("check",
         "checkmark",
         {-.5f, 0, -.1f, .4f, 1},
         {-.1f, .4f, .5f, -.3f, 1}),
    ICON("close", "x", {-.6f, -.6f, .6f, .6f, 1}, {-.6f, .6f, .6f, -.6f, 1}),
    /* Arrow up from a base line */
    ICON("share",
         NULL,
         {0, -.6f, 0, .3f, 1},
         {-.4f, -.2f, 0, -.6f, 1},
         {.4f, -.2f, 0, -.6f, 1},
         {-.5f, .5f, .5f, .5f, 1}),
    /* Envelope outline and flap */
    ICON("compose",
         "mail",
         {-.7f, -.4f, .7f, -.4f, 1},
         {-.7f, -.4f, -.7f, .4f, 1},
         {.7f, -.4f, .7f, .4f, 1},
         {-.7f, .4f, .7f, .4f, 1},
         {-.7f, -.4f, 0, .1f, 1},
         {.7f, -.4f, 0, .1f, 1}),
    ICON("menu",
         "hamburger",
         {-.6f, -.4f, .6f, -.4f, 1},
         {-.6f, 0, .6f, 0, 1},
         {-.6f, .4f, .6f, .4f, 1}),
    /* Shaft and head */
    ICON("arrow_back",
         "back",
         {-.5f, 0, .5f, 0, 1},
         {-.5f, 0, -.1f, -.4f, 1},
         {-.5f, 0, -.1f, .4f, 1}),
    ICON("arrow_forward",
         "forward",
         {-.5f, 0, .5f, 0, 1},
         {.5f, 0, .1f, -.4f, 1},
         {.5f, 0, .1f, .4f, 1}),
    /* Sides, top, and the V notch at the bottom */
    ICON("bookmark",
         NULL,
         {-.4f, -.6f, -.4f, .5f, 1},
         {.4f, -.6f, .4f, .5f, 1},
         {-.4f, -.6f, .4f, -.6f, 1},
         {-.4f, .5f, 0, .1f, 1},
         {.4f, .5f, 0, .1f, 1}),
    /* Lid, handle, tapered can */
    ICON("delete",
         "trash",
         {-.5f, -.4f, .5f, -.4f, 1},
         {-.15f, -.4f, -.15f, -.6f, 1},
         {.15f, -.4f, .15f, -.6f, 1},
         {-.15f, -.6f, .15f, -.6f, 1},
         {-.4f, -.4f, -.35f, .6f, 1},
         {.4f, -.4f, .35f, .6f, 1},
         {-.35f, .6f, .35f, .6f, 1}),
    /* Down and up chevrons (dropdown fields) */
    ICON("arrow_down",
         "expand_more",
         {-.4f, -.2f, 0, .2f, 1},
         {0, .2f, .4f, -.2f, 1}),
    ICON("arrow_up",
         "expand_less",
         {-.4f, .2f, 0, -.2f, 1},
         {0, -.2f, .4f, .2f, 1}),
    /* Right chevron (for submenus) */
    ICON("arrow_right",
         "chevron",
         {-.2f, -.4f, .3f, 0, 1},
         {.3f, 0, -.2f, .4f, 1}),
};

#undef ICON

/* Whether @name is @a or the alias @b. Icons are looked up by name for every
 * icon drawn every frame, so names are told apart by their first byte before
 * any strcmp call: most never get one.
 */
static bool icon_is(const char *name, const char *a, const char *b)
{
    return (name[0] == a[0] && !strcmp(name, a)) ||
           (b && name[0] == b[0] && !strcmp(name, b));
}

void iui_draw_icon(iui_context *ctx,
                   float cx,
                   float cy,
                   float size,
                   const char *icon_name,
                   uint32_t color)
{
    if (!icon_name || !ctx)
        return;

    float half = size * 0.5f;
    float stroke = fmaxf(2.f, size / 12.f);

    for (size_t i = 0; i < sizeof(line_icons) / sizeof(line_icons[0]); i++) {
        const line_icon *icon = &line_icons[i];
        if (!icon_is(icon_name, icon->name, icon->alias))
            continue;
        for (int j = 0; j < icon->count; j++) {
            const icon_seg *g = &icon->segs[j];
            iui_draw_line_soft(ctx, cx + half * g->x0, cy + half * g->y0,
                               cx + half * g->x1, cy + half * g->y1,
                               stroke * g->stroke, color);
        }
        return;
    }

    if (icon_is(icon_name, "search", NULL)) {
        /* Magnifying glass: ring and handle */
        float radius = size * 0.3f;
        iui_draw_circle_soft(ctx, cx - size * 0.1f, cy - size * 0.1f, radius, 0,
                             color, stroke);
        float handle_start = radius * 0.7f;
        iui_draw_line_soft(ctx, cx + handle_start * 0.5f,
                           cy + handle_start * 0.5f, cx + half * 0.7f,
                           cy + half * 0.7f, stroke, color);
    } else if (icon_is(icon_name, "favorite", "heart")) {
        /* Heart: two lobes over a V */
        float r = size * 0.2f;
        iui_draw_circle_soft(ctx, cx - r * 0.8f, cy - r * 0.3f, r, color, 0, 0);
        iui_draw_circle_soft(ctx, cx + r * 0.8f, cy - r * 0.3f, r, color, 0, 0);
        iui_draw_line_soft(ctx, cx - half * 0.6f, cy, cx, cy + half * 0.6f,
                           stroke * 1.5f, color);
        iui_draw_line_soft(ctx, cx + half * 0.6f, cy, cx, cy + half * 0.6f,
                           stroke * 1.5f, color);
    } else if (icon_is(icon_name, "settings", "gear")) {
        /* Gear: ring, hub and four teeth */
        float r = size * 0.25f;
        iui_draw_circle_soft(ctx, cx, cy, r, 0, color, stroke);
        iui_draw_circle_soft(ctx, cx, cy, r * 0.4f, color, 0, 0);
        float tr = r * 1.3f;
        for (int i = 0; i < 4; i++) {
            float angle = i * IUI_PI / 2.f;
            float dx = cosf(angle), dy = sinf(angle);
            iui_draw_line_soft(ctx, cx + dx * r, cy + dy * r, cx + dx * tr,
                               cy + dy * tr, stroke * 1.2f, color);
        }
    } else if (icon_is(icon_name, "more_vert", NULL) ||
               icon_is(icon_name, "more_horiz", NULL)) {
        /* Three dots in a column or a row */
        float dot_r = size * 0.08f, step = half * 0.4f;
        bool vert = icon_name[5] == 'v';
        for (int i = -1; i <= 1; i++) {
            float d = i == 0 ? 0.f : i < 0 ? -step : step;
            iui_draw_circle_soft(ctx, vert ? cx : cx + d, vert ? cy + d : cy,
                                 dot_r, color, 0, 0);
        }
    } else {
        /* Default / "dot": draw a simple filled circle */
        iui_draw_circle_soft(ctx, cx, cy, size * 0.15f, color, 0, 0);
    }
}
