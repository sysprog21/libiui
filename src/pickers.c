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

/* Draw right-aligned "Cancel" (text) and "OK" (filled) buttons whose right
 * edge is @right_x, and report which one is pressed this frame.
 */
static picker_action picker_confirm_buttons(iui_context *ctx,
                                            float right_x,
                                            float y)
{
    const float spacing = 8.f, padding_h = 24.f, h = PICKER_BUTTON_HEIGHT;
    float cancel_w = iui_get_text_width(ctx, "Cancel") + padding_h * 2.f;
    float ok_w = iui_get_text_width(ctx, "OK") + padding_h * 2.f;
    float ok_x = right_x - ok_w;
    float cancel_x = ok_x - spacing - cancel_w;

    iui_state_t cancel =
        iui_dialog_button(ctx, (iui_rect_t) {cancel_x, y, cancel_w, h},
                          h * 0.5f, "Cancel", false);
    iui_state_t ok = iui_dialog_button(ctx, (iui_rect_t) {ok_x, y, ok_w, h},
                                       h * 0.5f, "OK", true);

    if (cancel == IUI_STATE_PRESSED)
        return PICKER_ACTION_CANCEL;
    if (ok == IUI_STATE_PRESSED)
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

/* Selectable box with a centered label (time segments, AM/PM toggle).
 * @text_h is the height used to center the label vertically.
 */
static iui_state_t picker_toggle_box(iui_context *ctx,
                                     iui_rect_t rect,
                                     const char *label,
                                     float text_h,
                                     uint32_t bg,
                                     uint32_t fg)
{
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    iui_emit_box(ctx, rect, 8.f, bg);
    iui_draw_hover_layer(ctx, rect, 8.f, fg, state);
    float text_w = iui_get_text_width(ctx, label);
    iui_internal_draw_text(ctx, rect.x + (rect.width - text_w) * 0.5f,
                           rect.y + (rect.height - text_h) * 0.5f, label, fg);
    return state;
}

/* Date Picker */

void iui_date_picker_show(iui_date_picker_state *picker,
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
    picker->open = true;
    picker->frames_since_open = 0;
    picker->confirmed = false;
}

void iui_date_picker_close(iui_date_picker_state *picker)
{
    if (!picker)
        return;

    picker->open = false;
    picker->frames_since_open = 0;
    picker->confirmed = false;
}

bool iui_date_picker(iui_context *ctx,
                     iui_date_picker_state *picker,
                     float screen_width,
                     float screen_height)
{
    if (!ctx || !picker)
        return false;

    /* Closed via iui_date_picker_close(): release the modal it still holds */
    if (!picker->open) {
        iui_overlay_modal_release(ctx, "date_picker_modal",
                                  &picker->modal_held);
        return false;
    }

    /* Capture frame count BEFORE incrementing for click protection.
     * This ensures the first frame after opening (frames_active == 0) blocks
     * clicks, preventing click-through from the button that opened this picker.
     */
    int frames_active = picker->frames_since_open++;

    /* Keep the view inside the supported range. This also bounds the
     * month-name lookup below if the caller edited the state directly.
     */
    if (picker->view_month < 1 || picker->view_month > 12)
        picker->view_month =
            picker->month >= 1 && picker->month <= 12 ? picker->month : 1;
    if (picker->view_year < DATE_PICKER_MIN_YEAR)
        picker->view_year = DATE_PICKER_MIN_YEAR;
    if (picker->view_year > DATE_PICKER_MAX_YEAR)
        picker->view_year = DATE_PICKER_MAX_YEAR;

    /* Calculate dialog dimensions using MD3 specs */
    float day_w = IUI_DATE_PICKER_DAY_WIDTH;
    float day_h = IUI_DATE_PICKER_DAY_HEIGHT;
    float day_corner = IUI_DATE_PICKER_DAY_CORNER;
    float padding = IUI_DATE_PICKER_PADDING;
    float weekday_h = IUI_DATE_PICKER_WEEKDAY_HEIGHT;
    float nav_h = IUI_DATE_PICKER_NAV_HEIGHT;
    float nav_btn_size = IUI_DATE_PICKER_NAV_BUTTON_SIZE;
    float touch_target = IUI_DATE_PICKER_TOUCH_TARGET;
    float button_h = PICKER_BUTTON_HEIGHT;

    /* Grid: 7 columns (days) x 6 rows max - use touch target for cell spacing
     */
    float cell_w = touch_target; /* MD3: 48dp touch target per cell */
    float cell_h = touch_target;
    float grid_w = cell_w * 7.f;
    float grid_h = cell_h * 6.f;

    float dialog_w = grid_w + padding * 2.f;
    float dialog_h =
        padding + nav_h + weekday_h + grid_h + padding + button_h + padding;

    /* Center on screen, then draw scrim, shadow and container */
    float dialog_x = (screen_width - dialog_w) * 0.5f;
    float dialog_y = (screen_height - dialog_h) * 0.5f;
    iui_rect_t dialog_rect = {dialog_x, dialog_y, dialog_w, dialog_h};
    iui_modal_surface(ctx, "date_picker_modal", &picker->modal_held,
                      dialog_rect, IUI_DIALOG_CORNER_RADIUS, screen_width,
                      screen_height);

    /* Navigation: Month Year with arrows (MD3 uses nav_h for this row) */
    float nav_y = dialog_y + padding;
    float nav_x = dialog_x + padding;

    /* Month/Year text */
    char header_text[64];
    snprintf(header_text, sizeof(header_text), "%s %d",
             iui_month_names[picker->view_month], picker->view_year);
    float header_text_w = iui_get_text_width(ctx, header_text);
    float header_text_x = dialog_x + (dialog_w - header_text_w) * 0.5f;
    float header_text_y = nav_y + (nav_h - ctx->font_height) * 0.5f;
    iui_internal_draw_text(ctx, header_text_x, header_text_y, header_text,
                           ctx->colors.on_surface);

    /* Previous / next month buttons */
    float nav_btn_y = nav_y + (nav_h - nav_btn_size) * 0.5f;
    iui_state_t prev_state = picker_nav_button(
        ctx, (iui_rect_t) {nav_x, nav_btn_y, nav_btn_size, nav_btn_size},
        false);
    iui_state_t next_state = picker_nav_button(
        ctx,
        (iui_rect_t) {dialog_x + dialog_w - padding - nav_btn_size, nav_btn_y,
                      nav_btn_size, nav_btn_size},
        true);

    /* Handle navigation clicks - use pre-increment value to ensure first frame
     * after opening is protected against click-through
     */
    bool at_first_month =
        picker->view_year == DATE_PICKER_MIN_YEAR && picker->view_month == 1;
    bool at_last_month =
        picker->view_year == DATE_PICKER_MAX_YEAR && picker->view_month == 12;
    if (frames_active >= 1) {
        if (prev_state == IUI_STATE_PRESSED && !at_first_month) {
            picker->view_month--;
            if (picker->view_month < 1) {
                picker->view_month = 12;
                picker->view_year--;
            }
        }
        if (next_state == IUI_STATE_PRESSED && !at_last_month) {
            picker->view_month++;
            if (picker->view_month > 12) {
                picker->view_month = 1;
                picker->view_year++;
            }
        }
    }

    /* Weekday labels */
    float weekday_y = nav_y + nav_h;
    for (int i = 0; i < 7; i++) {
        float wx = dialog_x + padding + i * cell_w;
        float label_w = iui_get_text_width(ctx, iui_weekday_short[i]);
        float label_x = wx + (cell_w - label_w) * 0.5f;
        float label_y = weekday_y + (weekday_h - ctx->font_height) * 0.5f;
        iui_internal_draw_text(ctx, label_x, label_y, iui_weekday_short[i],
                               ctx->colors.on_surface_variant);
    }

    /* Calendar grid */
    float grid_y = weekday_y + weekday_h;
    int first_day = iui_day_of_week(picker->view_year, picker->view_month, 1);
    int days_in_month =
        iui_days_in_month(picker->view_year, picker->view_month);
    int clicked_day = -1;

    for (int week = 0; week < 6; week++) {
        for (int dow = 0; dow < 7; dow++) {
            int cell_index = week * 7 + dow;
            int day_num = cell_index - first_day + 1;

            if (day_num < 1 || day_num > days_in_month)
                continue; /* Empty cell */

            /* Cell position uses touch target size for proper spacing */
            float touch_x = dialog_x + padding + dow * cell_w;
            float touch_y = grid_y + week * cell_h;
            iui_rect_t touch_rect = {touch_x, touch_y, cell_w, cell_h};

            /* Visual circle centered within touch target */
            float vis_x = touch_x + (cell_w - day_w) * 0.5f;
            float vis_y = touch_y + (cell_h - day_h) * 0.5f;
            iui_rect_t vis_rect = {vis_x, vis_y, day_w, day_h};

            bool is_selected = (day_num == picker->day &&
                                picker->view_month == picker->month &&
                                picker->view_year == picker->year);

            /* Use touch target rect for hit testing (MD3: 48dp) */
            iui_state_t cell_state =
                iui_get_component_state(ctx, touch_rect, false);

            /* Draw selection background OR state layer (mutually exclusive) */
            if (is_selected) {
                /* Selected day: filled primary rounded rect */
                iui_emit_box(ctx, vis_rect, day_corner, ctx->colors.primary);
            } else {
                /* Circular state layer over the full touch target */
                iui_draw_hover_layer(ctx, touch_rect, cell_w * 0.5f,
                                     ctx->colors.on_surface, cell_state);
            }

            /* Draw day number centered in visual rect */
            char day_str[4];
            snprintf(day_str, sizeof(day_str), "%d", day_num);
            float text_w = iui_get_text_width(ctx, day_str);
            float text_x = vis_x + (day_w - text_w) * 0.5f;
            float text_y = vis_y + (day_h - ctx->font_height) * 0.5f;
            uint32_t day_color =
                is_selected ? ctx->colors.on_primary : ctx->colors.on_surface;
            iui_internal_draw_text(ctx, text_x, text_y, day_str, day_color);

            /* Handle click */
            if (frames_active >= 1 && cell_state == IUI_STATE_PRESSED) {
                clicked_day = day_num;
            }
        }
    }

    /* Update selected day on click */
    if (clicked_day > 0) {
        picker->day = clicked_day;
        picker->month = picker->view_month;
        picker->year = picker->view_year;
    }

    /* Confirmation buttons (Cancel / OK), with click-through protection */
    picker_action action = picker_confirm_buttons(
        ctx, dialog_x + dialog_w - padding, grid_y + grid_h + padding);
    if (frames_active >= 1 && action != PICKER_ACTION_NONE) {
        picker->confirmed = (action == PICKER_ACTION_OK);
        picker->open = false;
        iui_overlay_modal_release(ctx, "date_picker_modal",
                                  &picker->modal_held);
        return picker->confirmed;
    }

    iui_end_modal(ctx);
    return false;
}

/* Time Picker */

void iui_time_picker_show(iui_time_picker_state *picker,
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
    picker->open = true;
    picker->frames_since_open = 0;
    picker->confirmed = false;
    picker->selecting_minute = false; /* Start with hour selection */
}

void iui_time_picker_close(iui_time_picker_state *picker)
{
    if (!picker)
        return;

    picker->open = false;
    picker->frames_since_open = 0;
    picker->confirmed = false;
}

/* Helper: convert polar coordinates to cartesian */
static void iui_polar_to_cart(float cx,
                              float cy,
                              float radius,
                              float angle_rad,
                              float *out_x,
                              float *out_y)
{
    *out_x = cx + radius * cosf(angle_rad);
    *out_y = cy + radius * sinf(angle_rad);
}

bool iui_time_picker(iui_context *ctx,
                     iui_time_picker_state *picker,
                     float screen_width,
                     float screen_height)
{
    if (!ctx || !picker)
        return false;

    /* Closed via iui_time_picker_close(): release the modal it still holds */
    if (!picker->open) {
        iui_overlay_modal_release(ctx, "time_picker_modal",
                                  &picker->modal_held);
        return false;
    }

    /* Capture frame count BEFORE incrementing for click protection.
     * This ensures the first frame after opening (frames_active == 0) blocks
     * clicks, preventing click-through from the button that opened this picker.
     */
    int frames_active = picker->frames_since_open++;

    /* Calculate dialog dimensions */
    float dial_size = IUI_TIME_PICKER_DIAL_SIZE;
    float padding = IUI_TIME_PICKER_PADDING;
    float header_h = IUI_TIME_PICKER_HEADER_HEIGHT;
    float selector_size = IUI_TIME_PICKER_SELECTOR_SIZE;
    float center_dot = IUI_TIME_PICKER_CENTER_DOT;
    float button_h = PICKER_BUTTON_HEIGHT;

    float dialog_w = dial_size + padding * 2.f;
    float dialog_h =
        padding + header_h + padding + dial_size + padding + button_h + padding;

    /* Add space for AM/PM toggle if using 12H format */
    float ampm_width = 0.f;
    if (!picker->use_24h) {
        ampm_width = IUI_TIME_PICKER_AMPM_WIDTH; /* 52dp */
        dialog_w += ampm_width + padding;
    }

    /* Center on screen, then draw scrim, shadow and container */
    float dialog_x = (screen_width - dialog_w) * 0.5f;
    float dialog_y = (screen_height - dialog_h) * 0.5f;
    iui_rect_t dialog_rect = {dialog_x, dialog_y, dialog_w, dialog_h};
    iui_modal_surface(ctx, "time_picker_modal", &picker->modal_held,
                      dialog_rect, IUI_SHAPE_EXTRA_LARGE, screen_width,
                      screen_height);

    /* Header: Time display (HH:MM) */
    float header_y = dialog_y + padding;

    /* Format time display */
    char hour_str[4], minute_str[4];
    if (picker->use_24h) {
        snprintf(hour_str, sizeof(hour_str), "%02d", picker->hour);
    } else {
        snprintf(hour_str, sizeof(hour_str), "%d", picker->hour);
    }
    snprintf(minute_str, sizeof(minute_str), "%02d", picker->minute);

    /* Calculate time display position (MD3: material_clock_display_width =
     * 96dp) */
    float time_box_h = header_h; /* Use full header height (80dp) */
    float time_box_w = IUI_TIME_PICKER_DISPLAY_WIDTH; /* 96dp */
    float colon_w = iui_get_text_width(ctx, ":");
    float time_display_w = time_box_w * 2.f + colon_w;

    float time_center_x = dialog_x + padding + dial_size * 0.5f;
    float hour_box_x = time_center_x - time_display_w * 0.5f;
    float minute_box_x = hour_box_x + time_box_w + colon_w;
    float time_box_y = header_y + (header_h - time_box_h) * 0.5f;

    /* Hour and minute boxes (selectable); the active one is highlighted.
     * Labels are centered for the 2x display type size.
     */
    bool minute_active = picker->selecting_minute;
    float display_h = ctx->font_height * 2.f;
    iui_state_t hour_state = picker_toggle_box(
        ctx, (iui_rect_t) {hour_box_x, time_box_y, time_box_w, time_box_h},
        hour_str, display_h,
        !minute_active ? ctx->colors.primary_container
                       : ctx->colors.surface_container_highest,
        !minute_active ? ctx->colors.on_primary_container
                       : ctx->colors.on_surface);

    /* Colon */
    float colon_y = time_box_y + (time_box_h - display_h) * 0.5f;
    iui_internal_draw_text(ctx, hour_box_x + time_box_w, colon_y, ":",
                           ctx->colors.on_surface);

    iui_state_t minute_state = picker_toggle_box(
        ctx, (iui_rect_t) {minute_box_x, time_box_y, time_box_w, time_box_h},
        minute_str, display_h,
        minute_active ? ctx->colors.primary_container
                      : ctx->colors.surface_container_highest,
        minute_active ? ctx->colors.on_primary_container
                      : ctx->colors.on_surface);

    /* Handle hour/minute selection toggle */
    if (frames_active >= 1) {
        if (hour_state == IUI_STATE_PRESSED)
            picker->selecting_minute = false;
        if (minute_state == IUI_STATE_PRESSED)
            picker->selecting_minute = true;
    }

    /* AM/PM toggle (12H only) */
    if (!picker->use_24h) {
        float ampm_total_height = IUI_TIME_PICKER_AMPM_HEIGHT; /* 96dp total */
        float ampm_x = dialog_x + dialog_w - padding - ampm_width;
        /* MD3: total height 96dp with 12dp gap = 42dp per button */
        float ampm_gap = 12.f; /* material_clock_period_toggle_vertical_gap */
        float ampm_h = (ampm_total_height - ampm_gap) * 0.5f; /* 42dp each */

        /* AM/PM buttons stacked, vertically centered with time display */
        float ampm_start_y =
            time_box_y + (time_box_h - ampm_total_height) * 0.5f;
        iui_state_t am_state = picker_toggle_box(
            ctx, (iui_rect_t) {ampm_x, ampm_start_y, ampm_width, ampm_h}, "AM",
            ctx->font_height,
            !picker->is_pm ? ctx->colors.tertiary_container
                           : ctx->colors.surface_container_highest,
            !picker->is_pm ? ctx->colors.on_tertiary_container
                           : ctx->colors.on_surface_variant);
        iui_state_t pm_state = picker_toggle_box(
            ctx,
            (iui_rect_t) {ampm_x, ampm_start_y + ampm_h + ampm_gap, ampm_width,
                          ampm_h},
            "PM", ctx->font_height,
            picker->is_pm ? ctx->colors.tertiary_container
                          : ctx->colors.surface_container_highest,
            picker->is_pm ? ctx->colors.on_tertiary_container
                          : ctx->colors.on_surface_variant);

        /* Handle AM/PM toggle */
        if (frames_active >= 1) {
            if (am_state == IUI_STATE_PRESSED)
                picker->is_pm = false;
            if (pm_state == IUI_STATE_PRESSED)
                picker->is_pm = true;
        }
    }

    /* Clock dial */
    float dial_x = dialog_x + padding;
    float dial_y = header_y + header_h + padding;
    float dial_cx = dial_x + dial_size * 0.5f;
    float dial_cy = dial_y + dial_size * 0.5f;
    float dial_r = dial_size * 0.5f;

    /* Draw dial background */
    iui_rect_t dial_bg_rect = {dial_x, dial_y, dial_size, dial_size};
    iui_emit_box(ctx, dial_bg_rect, dial_r,
                 ctx->colors.surface_container_highest);

    /* Draw center dot */
    iui_rect_t center_dot_rect = {dial_cx - center_dot * 0.5f,
                                  dial_cy - center_dot * 0.5f, center_dot,
                                  center_dot};
    iui_emit_box(ctx, center_dot_rect, center_dot * 0.5f, ctx->colors.primary);

    /* Number rings. Minutes and 12H hours use one ring at 75% of the radius.
     * MD3 24H hours add an inner ring: the outer ring holds 12 and 1-11, the
     * inner ring 00 and 13-23, both with "12"/"00" at the top.
     */
    float outer_radius = dial_r * 0.75f;
    float inner_radius = outer_radius - selector_size;
    bool two_rings = picker->use_24h && !picker->selecting_minute;
    int ring_count = two_rings ? 2 : 1;

    /* Dial position 0-11 and ring of the current value */
    int selected_pos =
        picker->selecting_minute ? picker->minute / 5 : picker->hour % 12;
    int selected_ring =
        (two_rings && (picker->hour == 0 || picker->hour > 12)) ? 1 : 0;

    /* Value of the pressed number nearest to the pointer, if any */
    int clicked_value = -1;
    float clicked_dist = 0.f;

    for (int ring = 0; ring < ring_count; ring++) {
        float num_radius = ring == 0 ? outer_radius : inner_radius;
        for (int i = 0; i < 12; i++) {
            /* Angle: position 0 at 12 o'clock, clockwise */
            float angle = (i - 3) * (2.f * IUI_PI / 12.f);
            float num_x, num_y;
            iui_polar_to_cart(dial_cx, dial_cy, num_radius, angle, &num_x,
                              &num_y);

            /* Number label and the value it selects */
            int value;
            char num_str[4];
            if (picker->selecting_minute) {
                value = i * 5;
                snprintf(num_str, sizeof(num_str), "%02d", value);
            } else if (ring == 1) {
                value = i == 0 ? 0 : 12 + i;
                snprintf(num_str, sizeof(num_str), "%02d", value);
            } else {
                value = i == 0 ? 12 : i;
                snprintf(num_str, sizeof(num_str), "%d", value);
            }

            iui_rect_t num_rect = {num_x - selector_size * 0.5f,
                                   num_y - selector_size * 0.5f, selector_size,
                                   selector_size};

            /* Highlight the same position the selector hand points at */
            bool is_selected = selected_ring == ring && selected_pos == i;

            iui_state_t num_state =
                iui_get_component_state(ctx, num_rect, false);

            /* Draw selection circle */
            if (is_selected) {
                iui_emit_box(ctx, num_rect, selector_size * 0.5f,
                             ctx->colors.primary);
            } else {
                iui_draw_hover_layer(ctx, num_rect, selector_size * 0.5f,
                                     ctx->colors.on_surface, num_state);
            }

            /* Draw number text */
            uint32_t num_color =
                is_selected ? ctx->colors.on_primary : ctx->colors.on_surface;
            iui_draw_text_centered(ctx, num_rect, num_str, num_color);

            /* Inner targets overlap their neighbors: take the nearest */
            if (frames_active >= 1 && num_state == IUI_STATE_PRESSED) {
                float dx = ctx->mouse_pos.x - num_x;
                float dy = ctx->mouse_pos.y - num_y;
                float dist = dx * dx + dy * dy;
                if (clicked_value < 0 || dist < clicked_dist) {
                    clicked_value = value;
                    clicked_dist = dist;
                }
            }
        }
    }

    /* Draw selector hand (line from center to selected) */
    if (ctx->renderer.draw_line) {
        float hand_radius = selected_ring == 1 ? inner_radius : outer_radius;
        float sel_angle = (selected_pos - 3) * (2.f * IUI_PI / 12.f);
        float sel_x, sel_y;
        iui_polar_to_cart(dial_cx, dial_cy, hand_radius - selector_size * 0.3f,
                          sel_angle, &sel_x, &sel_y);

        iui_ink_bounds_extend(
            ctx, fminf(dial_cx, sel_x) - 1.f, fminf(dial_cy, sel_y) - 1.f,
            fabsf(sel_x - dial_cx) + 2.f, fabsf(sel_y - dial_cy) + 2.f);
        ctx->renderer.draw_line(dial_cx, dial_cy, sel_x, sel_y, 2.f,
                                ctx->colors.primary, ctx->renderer.user);
    }

    /* Update selected value on click */
    if (clicked_value >= 0) {
        if (picker->selecting_minute) {
            picker->minute = clicked_value;
        } else {
            picker->hour = clicked_value;
            /* Auto-advance to minute selection after hour is selected */
            picker->selecting_minute = true;
        }
    }

    /* Confirmation buttons, with click-through protection */
    picker_action action = picker_confirm_buttons(
        ctx, dialog_x + dialog_w - padding, dial_y + dial_size + padding);
    if (frames_active >= 1 && action != PICKER_ACTION_NONE) {
        picker->confirmed = (action == PICKER_ACTION_OK);
        /* Report the confirmed time in 24H form */
        if (picker->confirmed && !picker->use_24h) {
            if (picker->hour == 12)
                picker->hour = picker->is_pm ? 12 : 0;
            else if (picker->is_pm)
                picker->hour += 12;
        }
        picker->open = false;
        iui_overlay_modal_release(ctx, "time_picker_modal",
                                  &picker->modal_held);
        return picker->confirmed;
    }

    iui_end_modal(ctx);
    return false;
}
