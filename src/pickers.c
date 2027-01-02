/* Date and Time Picker components implementation */

#include "internal.h"

/* Year range accepted by the date picker */
#define DATE_PICKER_MIN_YEAR 1900
#define DATE_PICKER_MAX_YEAR 2100

/* Calendar helpers */

static bool iui_is_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

/* Get days in month (1-12) */
static int iui_days_in_month(int year, int month)
{
    static const int days[] = {
        0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
    };
    if (month < 1 || month > 12)
        return 0;
    if (month == 2 && iui_is_leap_year(year))
        return 29;
    return days[month];
}

/* Get day of week for given date (0=Sunday, 6=Saturday)
 *
 * Uses Zeller's congruence algorithm
 */
static int iui_day_of_week(int year, int month, int day)
{
    if (month < 3) {
        month += 12;
        year--;
    }
    int k = year % 100, j = year / 100,
        h = (day + (13 * (month + 1)) / 5 + k + k / 4 + j / 4 - 2 * j) % 7;
    /* Convert from Zeller's (0=Saturday) to standard (0=Sunday) */
    return ((h + 6) % 7);
}

/* Month names for display */
static const char *iui_month_names[] = {
    "",     "January", "February",  "March",   "April",    "May",      "June",
    "July", "August",  "September", "October", "November", "December",
};

/* Short weekday names */
static const char *iui_weekday_short[] = {"S", "M", "T", "W", "T", "F", "S"};

/* Shared picker chrome */

#define PICKER_BUTTON_HEIGHT 40.f /* confirmation button height */

typedef enum {
    PICKER_ACTION_NONE,
    PICKER_ACTION_CANCEL,
    PICKER_ACTION_OK,
} picker_action;

/* Draw right-aligned "Cancel" (text) and "OK" (filled) buttons whose right edge
 * is @right_x, and report which one is clicked (consumed) this frame.
 */
static picker_action picker_confirm_buttons(iui_context *ctx,
                                            float right_x,
                                            float y)
{
    const float spacing = 8.f, padding_h = 24.f, h = PICKER_BUTTON_HEIGHT;
    float cancel_tw = iui_get_text_width(ctx, "Cancel");
    float ok_tw = iui_get_text_width(ctx, "OK");
    float cancel_w = cancel_tw + padding_h * 2.f,
          ok_w = ok_tw + padding_h * 2.f;
    float ok_x = right_x - ok_w;
    float cancel_x = ok_x - spacing - cancel_w;

    iui_state_t cancel =
        iui_dialog_button(ctx, (iui_rect_t) {cancel_x, y, cancel_w, h},
                          h * 0.5f, "Cancel", cancel_tw, false);
    iui_state_t ok = iui_dialog_button(ctx, (iui_rect_t) {ok_x, y, ok_w, h},
                                       h * 0.5f, "OK", ok_tw, true);

    if (iui_overlay_clicked(ctx, cancel))
        return PICKER_ACTION_CANCEL;
    if (iui_overlay_clicked(ctx, ok))
        return PICKER_ACTION_OK;
    return PICKER_ACTION_NONE;
}

/* Month navigation button with a chevron pointing left or right */
static iui_state_t picker_nav_button(iui_context *ctx,
                                     iui_rect_t rect,
                                     bool forward)
{
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    iui_draw_hover_layer(ctx, rect, rect.width * 0.5f, ctx->colors.on_surface,
                         state);

    const float arrow = 8.f;
    float dir = forward ? 1.f : -1.f;
    float cx = rect.x + rect.width * 0.5f, cy = rect.y + rect.height * 0.5f;
    float tip_x = cx + dir * arrow * 0.5f, tail_x = cx - dir * arrow * 0.3f;
    iui_draw_line_soft(ctx, tail_x, cy - arrow, tip_x, cy, 2.f,
                       ctx->colors.on_surface);
    iui_draw_line_soft(ctx, tip_x, cy, tail_x, cy + arrow, 2.f,
                       ctx->colors.on_surface);
    return state;
}

/* Close a picker once Cancel or OK is clicked, ending its modal content (and
 * releasing it if closed).
 *
 * Returns true if it closed; *@confirmed tells whether by OK.
 */
static bool picker_finish(iui_context *ctx,
                          const void *owner,
                          picker_action action,
                          bool *open,
                          bool *confirmed)
{
    bool closed = action != PICKER_ACTION_NONE;
    if (closed) {
        *confirmed = action == PICKER_ACTION_OK;
        *open = false;
    }
    iui_overlay_modal_end(ctx, owner, !closed);
    return closed;
}

/* Date Picker */

void ov_date_picker_open(iui_date_picker_state *picker,
                         int year,
                         int month,
                         int day)
{
    if (!picker)
        return;

    /* Validate and clamp input */
    if (year < DATE_PICKER_MIN_YEAR)
        year = DATE_PICKER_MIN_YEAR;
    if (year > DATE_PICKER_MAX_YEAR)
        year = DATE_PICKER_MAX_YEAR;
    if (month < 1)
        month = 1;
    if (month > 12)
        month = 12;
    int max_day = iui_days_in_month(year, month);
    if (day < 1)
        day = 1;
    if (day > max_day)
        day = max_day;

    picker->year = year;
    picker->month = month;
    picker->day = day;
    picker->view_year = year;
    picker->view_month = month;
    if (!picker->open)
        picker->scrim = 0.f;
    picker->open = true;
    picker->confirmed = false;
}

void ov_date_picker_close(iui_date_picker_state *picker)
{
    if (!picker)
        return;

    picker->open = false;
    picker->confirmed = false;
}

/* Move the viewed month by @delta, staying inside the supported years */
static void date_picker_step(iui_date_picker_state *picker, int delta)
{
    int index = picker->view_year * 12 + picker->view_month - 1 + delta;
    if (index < DATE_PICKER_MIN_YEAR * 12 ||
        index > DATE_PICKER_MAX_YEAR * 12 + 11)
        return;
    picker->view_year = index / 12;
    picker->view_month = index % 12 + 1;
}

/* Month/year title between the previous/next month buttons in @row */
static void date_picker_nav(iui_context *ctx,
                            iui_date_picker_state *picker,
                            iui_rect_t row)
{
    char title[64];
    iui_format(title, sizeof(title), "%s %d",
               iui_month_names[picker->view_month], picker->view_year);
    iui_draw_text_centered(ctx, row, title, ctx->colors.on_surface);

    float size = IUI_DATE_PICKER_NAV_BUTTON_SIZE;
    float pad = IUI_DATE_PICKER_PADDING;
    float y = row.y + (row.height - size) * 0.5f;
    iui_state_t prev = picker_nav_button(
        ctx, (iui_rect_t) {row.x + pad, y, size, size}, false);
    iui_state_t next = picker_nav_button(
        ctx, (iui_rect_t) {row.x + row.width - pad - size, y, size, size},
        true);

    if (iui_overlay_pressed(ctx, prev))
        date_picker_step(picker, -1);
    if (iui_overlay_pressed(ctx, next))
        date_picker_step(picker, 1);
}

/* Weekday initials, then the viewed month's days in a 7x6 grid of 48dp touch
 * cells starting at (@x, @y).
 *
 * Returns the day clicked, or -1.
 */
static int date_picker_days(iui_context *ctx,
                            const iui_date_picker_state *picker,
                            float x,
                            float y)
{
    float cell = IUI_DATE_PICKER_TOUCH_TARGET;
    float weekday_h = IUI_DATE_PICKER_WEEKDAY_HEIGHT;
    float day_w = IUI_DATE_PICKER_DAY_WIDTH, day_h = IUI_DATE_PICKER_DAY_HEIGHT;

    for (int i = 0; i < 7; i++) {
        iui_draw_text_centered(
            ctx, (iui_rect_t) {x + i * cell, y, cell, weekday_h},
            iui_weekday_short[i], ctx->colors.on_surface_variant);
    }
    y += weekday_h;

    int first_day = iui_day_of_week(picker->view_year, picker->view_month, 1);
    int days = iui_days_in_month(picker->view_year, picker->view_month);
    bool viewing_selection = picker->view_month == picker->month &&
                             picker->view_year == picker->year;
    int clicked = -1;
    for (int day = 1; day <= days; day++) {
        int index = first_day + day - 1;
        iui_rect_t touch = {x + (index % 7) * cell, y + (index / 7) * cell,
                            cell, cell};
        iui_rect_t visual = {touch.x + (cell - day_w) * 0.5f,
                             touch.y + (cell - day_h) * 0.5f, day_w, day_h};
        bool selected = viewing_selection && day == picker->day;
        iui_state_t state = iui_get_component_state(ctx, touch, false);

        /* Selected day: filled primary shape; others: circular state layer */
        if (selected)
            iui_emit_box(ctx, visual, IUI_DATE_PICKER_DAY_CORNER,
                         ctx->colors.primary);
        else
            iui_draw_hover_layer(ctx, touch, cell * 0.5f,
                                 ctx->colors.on_surface, state);

        char label[12];
        iui_format(label, sizeof(label), "%d", day);
        iui_draw_text_centered(
            ctx, visual, label,
            selected ? ctx->colors.on_primary : ctx->colors.on_surface);

        if (iui_overlay_pressed(ctx, state))
            clicked = day;
    }
    return clicked;
}

static bool ov_date_picker_begin_surface(iui_context *ctx,
                                         iui_date_picker_state *picker,
                                         float screen_width,
                                         float screen_height);

bool ov_date_picker_begin(iui_context *ctx,
                          iui_date_picker_state *state,
                          float screen_width,
                          float screen_height)
{
    bool was_open = state && state->open;
    bool result =
        ov_date_picker_begin_surface(ctx, state, screen_width, screen_height);

    /* Once closed, the scrim fades out over the frames that follow; the frame
     * that closed it from a button drew its scrim with the surface already
     */
    if (ctx && state && !was_open)
        iui_modal_scrim_fade_out(ctx, &state->scrim, screen_width,
                                 screen_height);
    return result;
}

static bool ov_date_picker_begin_surface(iui_context *ctx,
                                         iui_date_picker_state *picker,
                                         float screen_width,
                                         float screen_height)
{
    if (!ctx || !picker)
        return false;

    /* Closed via ov_date_picker_close(): release the modal it still holds */
    if (!iui_overlay_modal_enter(ctx, picker, picker->open))
        return false;

    /* Escape closes the picker without choosing */
    if (iui_overlay_escape_end(ctx, picker)) {
        ov_date_picker_close(picker);
        iui_modal_scrim_fade_out(ctx, &picker->scrim, screen_width,
                                 screen_height);
        return false;
    }

    /* Keep the view inside the supported range. This also bounds the month-name
     * lookup if the caller edited the state directly.
     */
    if (picker->view_month < 1 || picker->view_month > 12)
        picker->view_month =
            picker->month >= 1 && picker->month <= 12 ? picker->month : 1;
    if (picker->view_year < DATE_PICKER_MIN_YEAR)
        picker->view_year = DATE_PICKER_MIN_YEAR;
    if (picker->view_year > DATE_PICKER_MAX_YEAR)
        picker->view_year = DATE_PICKER_MAX_YEAR;

    /* MD3 layout: month navigation, weekday row, 6 weeks of 48dp cells, then
     * the confirmation buttons.
     */
    float padding = IUI_DATE_PICKER_PADDING;
    float nav_h = IUI_DATE_PICKER_NAV_HEIGHT;
    float grid_w = IUI_DATE_PICKER_TOUCH_TARGET * 7.f;
    float grid_h = IUI_DATE_PICKER_TOUCH_TARGET * 6.f;
    float dialog_w = grid_w + padding * 2.f;
    float dialog_h = padding + nav_h + IUI_DATE_PICKER_WEEKDAY_HEIGHT + grid_h +
                     padding + PICKER_BUTTON_HEIGHT + padding;
    iui_rect_t dialog =
        iui_modal_surface(ctx, dialog_w, dialog_h, IUI_DIALOG_CORNER_RADIUS,
                          screen_width, screen_height, &picker->scrim);

    float nav_y = dialog.y + padding;
    date_picker_nav(ctx, picker,
                    (iui_rect_t) {dialog.x, nav_y, dialog_w, nav_h});

    int clicked_day =
        date_picker_days(ctx, picker, dialog.x + padding, nav_y + nav_h);
    if (clicked_day > 0) {
        picker->day = clicked_day;
        picker->month = picker->view_month;
        picker->year = picker->view_year;
    }

    float buttons_y =
        nav_y + nav_h + IUI_DATE_PICKER_WEEKDAY_HEIGHT + grid_h + padding;
    picker_action action =
        picker_confirm_buttons(ctx, dialog.x + dialog_w - padding, buttons_y);
    return picker_finish(ctx, picker, action, &picker->open,
                         &picker->confirmed) &&
           picker->confirmed;
}

/* Time Picker */

void ov_time_picker_open(iui_time_picker_state *picker,
                         int hour,
                         int minute,
                         bool use_24h)
{
    if (!picker)
        return;

    /* Clamp input values */
    if (hour < 0)
        hour = 0;
    if (hour > 23)
        hour = 23;
    if (minute < 0)
        minute = 0;
    if (minute > 59)
        minute = 59;

    picker->use_24h = use_24h;

    if (use_24h) {
        picker->hour = hour;
        picker->is_pm = false;
    } else {
        /* Convert to 12H format */
        picker->is_pm = (hour >= 12);
        picker->hour = hour % 12;
        if (picker->hour == 0)
            picker->hour = 12;
    }

    picker->minute = minute;
    if (!picker->open)
        picker->scrim = 0.f;
    picker->open = true;
    picker->confirmed = false;
    picker->selecting_minute = false; /* Start with hour selection */
}

void ov_time_picker_close(iui_time_picker_state *picker)
{
    if (!picker)
        return;

    picker->open = false;
    picker->confirmed = false;
}

/* Point at @radius from (@cx, @cy) for dial position @pos (0-11, 0 at 12
 * o'clock, clockwise)
 */
static iui_vec2 dial_point(float cx, float cy, float radius, int pos)
{
    float angle = (pos - 3) * (2.f * IUI_PI / 12.f);
    return (iui_vec2) {cx + radius * cosf(angle), cy + radius * sinf(angle)};
}

/* Time picker toggle box: highlighted in primary (hour/minute) or tertiary
 * (AM/PM) colors while @active; sets *@target to @value when pressed.
 */
static void time_picker_toggle(iui_context *ctx,
                               iui_rect_t rect,
                               const char *label,
                               bool active,
                               bool tertiary,
                               bool *target,
                               bool value)
{
    const iui_theme_t *c = &ctx->colors;
    uint32_t bg = !active    ? c->surface_container_highest
                  : tertiary ? c->tertiary_container
                             : c->primary_container;
    uint32_t fg =
        active ? (tertiary ? c->on_tertiary_container : c->on_primary_container)
               : (tertiary ? c->on_surface_variant : c->on_surface);
    iui_state_t state = iui_label_button(
        ctx, rect, 8.f, label, iui_get_text_width(ctx, label), true, bg, fg);
    if (iui_overlay_pressed(ctx, state))
        *target = value;
}

/* Hour and minute boxes, and the AM/PM toggle in 12H mode, in the header row
 * @row of the dial's width
 */
static void time_picker_header(iui_context *ctx,
                               iui_time_picker_state *picker,
                               iui_rect_t row,
                               float ampm_x)
{
    char hour_str[4], minute_str[4];
    iui_format(hour_str, sizeof(hour_str), picker->use_24h ? "%02d" : "%d",
               picker->hour);
    iui_format(minute_str, sizeof(minute_str), "%02d", picker->minute);

    /* MD3: material_clock_display_width = 96dp per box, full header height */
    float box_w = IUI_TIME_PICKER_DISPLAY_WIDTH, box_h = row.height;
    float colon_w = iui_get_text_width(ctx, ":");
    float hour_x = row.x + row.width * 0.5f - (box_w * 2.f + colon_w) * 0.5f;
    bool minute = picker->selecting_minute;

    time_picker_toggle(ctx, (iui_rect_t) {hour_x, row.y, box_w, box_h},
                       hour_str, !minute, false, &picker->selecting_minute,
                       false);
    iui_internal_draw_text(ctx, hour_x + box_w,
                           row.y + (box_h - iui_text_line_height(ctx)) * 0.5f,
                           ":", ctx->colors.on_surface);
    time_picker_toggle(
        ctx, (iui_rect_t) {hour_x + box_w + colon_w, row.y, box_w, box_h},
        minute_str, minute, false, &picker->selecting_minute, true);

    if (picker->use_24h)
        return;

    /* AM over PM, 96dp in total with a 12dp gap, centered on the boxes */
    float total_h = IUI_TIME_PICKER_AMPM_HEIGHT, gap = 12.f;
    float h = (total_h - gap) * 0.5f, w = IUI_TIME_PICKER_AMPM_WIDTH;
    float y = row.y + (box_h - total_h) * 0.5f;
    bool pm = picker->is_pm;
    time_picker_toggle(ctx, (iui_rect_t) {ampm_x, y, w, h}, "AM", !pm, true,
                       &picker->is_pm, false);
    time_picker_toggle(ctx, (iui_rect_t) {ampm_x, y + h + gap, w, h}, "PM", pm,
                       true, &picker->is_pm, true);
}

/* Clock dial in the square @dial with its numbers and selector hand.
 * Returns the value of the number clicked, or -1.
 */
static int time_picker_dial(iui_context *ctx,
                            const iui_time_picker_state *picker,
                            iui_rect_t dial)
{
    float selector = IUI_TIME_PICKER_SELECTOR_SIZE;
    float dot = IUI_TIME_PICKER_CENTER_DOT;
    float r = dial.width * 0.5f;
    float cx = dial.x + r, cy = dial.y + r;

    iui_emit_box(ctx, dial, r, ctx->colors.surface_container_highest);
    iui_emit_box(ctx, (iui_rect_t) {cx - dot * 0.5f, cy - dot * 0.5f, dot, dot},
                 dot * 0.5f, ctx->colors.primary);

    /* Number rings. Minutes and 12H hours use one ring at 75% of the radius.
     * MD3 24H hours add an inner ring: the outer ring holds 12 and 1-11, the
     * inner ring 00 and 13-23, both with "12"/"00" at the top.
     */
    float outer_radius = r * 0.75f;
    float inner_radius = outer_radius - selector;
    bool minutes = picker->selecting_minute;
    bool two_rings = picker->use_24h && !minutes;

    /* Dial position 0-11 and ring of the current value */
    int selected_pos = minutes ? picker->minute / 5 : picker->hour % 12;
    int selected_ring =
        (two_rings && (picker->hour == 0 || picker->hour > 12)) ? 1 : 0;

    /* Value of the pressed number nearest to the pointer, if any */
    int clicked = -1;
    float clicked_dist = 0.f;

    for (int ring = 0; ring < (two_rings ? 2 : 1); ring++) {
        float radius = ring == 0 ? outer_radius : inner_radius;
        for (int i = 0; i < 12; i++) {
            iui_vec2 p = dial_point(cx, cy, radius, i);

            /* Number label and the value it selects */
            int value = minutes     ? i * 5
                        : ring == 1 ? (i == 0 ? 0 : 12 + i)
                                    : (i == 0 ? 12 : i);
            char label[4];
            iui_format(label, sizeof(label),
                       minutes || ring == 1 ? "%02d" : "%d", value);

            iui_rect_t rect = {p.x - selector * 0.5f, p.y - selector * 0.5f,
                               selector, selector};
            /* Highlight the same position the selector hand points at */
            bool selected = selected_ring == ring && selected_pos == i;
            iui_state_t state = iui_get_component_state(ctx, rect, false);

            if (selected)
                iui_emit_box(ctx, rect, selector * 0.5f, ctx->colors.primary);
            else
                iui_draw_hover_layer(ctx, rect, selector * 0.5f,
                                     ctx->colors.on_surface, state);
            iui_draw_text_centered(
                ctx, rect, label,
                selected ? ctx->colors.on_primary : ctx->colors.on_surface);

            /* Inner targets overlap their neighbors: take the nearest */
            if (iui_overlay_pressed(ctx, state)) {
                iui_vec2 hit = iui_hit_pos(ctx);
                float dx = hit.x - p.x, dy = hit.y - p.y;
                float dist = dx * dx + dy * dy;
                if (clicked < 0 || dist < clicked_dist) {
                    clicked = value;
                    clicked_dist = dist;
                }
            }
        }
    }

    /* Selector hand from the center toward the selected number */
    float hand = selected_ring == 1 ? inner_radius : outer_radius;
    iui_vec2 tip = dial_point(cx, cy, hand - selector * 0.3f, selected_pos);
    iui_draw_line_soft(ctx, cx, cy, tip.x, tip.y, 2.f, ctx->colors.primary);
    return clicked;
}

static bool ov_time_picker_begin_surface(iui_context *ctx,
                                         iui_time_picker_state *picker,
                                         float screen_width,
                                         float screen_height);

bool ov_time_picker_begin(iui_context *ctx,
                          iui_time_picker_state *state,
                          float screen_width,
                          float screen_height)
{
    bool was_open = state && state->open;
    bool result =
        ov_time_picker_begin_surface(ctx, state, screen_width, screen_height);

    /* Once closed, the scrim fades out over the frames that follow; the frame
     * that closed it from a button drew its scrim with the surface already
     */
    if (ctx && state && !was_open)
        iui_modal_scrim_fade_out(ctx, &state->scrim, screen_width,
                                 screen_height);
    return result;
}

static bool ov_time_picker_begin_surface(iui_context *ctx,
                                         iui_time_picker_state *picker,
                                         float screen_width,
                                         float screen_height)
{
    if (!ctx || !picker)
        return false;

    /* Closed via ov_time_picker_close(): release the modal it still holds */
    if (!iui_overlay_modal_enter(ctx, picker, picker->open))
        return false;

    /* Escape closes the picker without choosing */
    if (iui_overlay_escape_end(ctx, picker)) {
        ov_time_picker_close(picker);
        iui_modal_scrim_fade_out(ctx, &picker->scrim, screen_width,
                                 screen_height);
        return false;
    }

    /* Header, dial and confirmation buttons stacked; in 12H mode the AM/PM
     * toggle sits right of the dial column.
     */
    float dial_size = IUI_TIME_PICKER_DIAL_SIZE;
    float padding = IUI_TIME_PICKER_PADDING;
    float header_h = IUI_TIME_PICKER_HEADER_HEIGHT;
    float dialog_w = dial_size + padding * 2.f;
    float dialog_h = padding + header_h + padding + dial_size + padding +
                     PICKER_BUTTON_HEIGHT + padding;
    if (!picker->use_24h)
        dialog_w += IUI_TIME_PICKER_AMPM_WIDTH + padding;
    iui_rect_t dialog =
        iui_modal_surface(ctx, dialog_w, dialog_h, IUI_SHAPE_EXTRA_LARGE,
                          screen_width, screen_height, &picker->scrim);

    float x = dialog.x + padding, header_y = dialog.y + padding;
    time_picker_header(
        ctx, picker, (iui_rect_t) {x, header_y, dial_size, header_h},
        dialog.x + dialog_w - padding - IUI_TIME_PICKER_AMPM_WIDTH);

    float dial_y = header_y + header_h + padding;
    int clicked = time_picker_dial(
        ctx, picker, (iui_rect_t) {x, dial_y, dial_size, dial_size});
    if (clicked >= 0) {
        if (picker->selecting_minute) {
            picker->minute = clicked;
        } else {
            picker->hour = clicked;
            /* Auto-advance to minute selection after hour is selected */
            picker->selecting_minute = true;
        }
    }

    picker_action action = picker_confirm_buttons(
        ctx, dialog.x + dialog_w - padding, dial_y + dial_size + padding);
    if (!picker_finish(ctx, picker, action, &picker->open, &picker->confirmed))
        return false;

    /* Report the confirmed time in 24H form */
    if (picker->confirmed && !picker->use_24h) {
        if (picker->hour == 12)
            picker->hour = picker->is_pm ? 12 : 0;
        else if (picker->is_pm)
            picker->hour += 12;
    }
    return picker->confirmed;
}
