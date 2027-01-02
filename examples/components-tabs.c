/*
 * examples/components-tabs.c - elevation, progress and extras tabs of the UI
 * Components window
 */

#include "components.h"
#include "demo.h"

void components_tab_elevation(iui_context *ui)
{
    /* Elevation Tab */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "ELEVATION LEVELS");
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Shadow depth increases with level");

    uint32_t panel_bg = 0xFFE8E4E0;
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 200.f})) {
        iui_rect_t panel = iui_layout_next(ui, NULL);
        iui_draw_elevated_box(ui, panel, 12.f, IUI_ELEVATION_0, panel_bg);

        float gx = panel.x + 12.f;
        float gy = panel.y + 12.f;
        float cw = 165.f, ch = 48.f, gapx = 12.f, gapy = 12.f;

        for (int i = 0; i <= 5; i++) {
            int col = i % 2, row = i / 2;
            iui_rect_t box = {.x = gx + col * (cw + gapx),
                              .y = gy + row * (ch + gapy),
                              .width = cw,
                              .height = ch};
            iui_draw_elevated_box(ui, box, 8.f, (enum iui_elevation) i,
                                  0xFFFFFFFF);
        }
        iui_layout_end(ui);
    }

    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 3,
                                               .cell_w = 115,
                                               .cell_h = 20,
                                               .pad = 4});
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "0: Flat");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "1: Cards");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "2: Buttons");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "3: Dialogs");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "4: Drawers");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "5: Modals");
    iui_layout_end(ui);

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "CARD STYLES");
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 80.f})) {
        iui_rect_t cp = iui_layout_next(ui, NULL);
        iui_draw_elevated_box(ui, cp, 12.f, IUI_ELEVATION_0, panel_bg);

        float cardw = 100.f, cardh = 45.f, gap = 12.f;
        float sx = cp.x + 16.f, sy = cp.y + 10.f;

        iui_rect_t c1 = {sx, sy, cardw, cardh};
        iui_draw_elevated_box(ui, c1, 8.f, IUI_ELEVATION_2, 0xFFFFFFFF);

        iui_rect_t c2 = {sx + cardw + gap, sy, cardw, cardh};
        iui_draw_elevated_box(ui, c2, 8.f, IUI_ELEVATION_0, 0xFFD0D0D0);

        iui_rect_t c3 = {sx + 2 * (cardw + gap), sy, cardw, cardh};
        iui_draw_elevated_box(ui, c3, 8.f, IUI_ELEVATION_0, 0xFFFFFFFF);
        iui_layout_end(ui);
    }

    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 3,
                                               .cell_w = 115,
                                               .cell_h = 20,
                                               .pad = 4});
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "Elevated");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "Filled");
    iui_layout_next(ui, NULL);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_CENTER, "Outlined");
    iui_layout_end(ui);
}

void components_tab_progress(iui_context *ui, float delta_time)
{
    /* Progress Tab */
    static float animated_progress = 0.f;
    animated_progress = fmodf(animated_progress + delta_time * 20.f, 100.f);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "SLIDERS");

    static float slider_val = 50.f;
    iui_slider(ui, &slider_val, 0, 100, 1,
               &(iui_slider_options) {.start_text = "Progress",
                                      .value_format = "%.0f%%"});

    static float slider_ex1 = 70.f;
    iui_slider_options opts1 = {
        .start_text = "Min",
        .end_text = "Max",
        .show_value_indicator = true,
        .show_ticks = true,
        .value_format = "%.0f%%",
    };
    iui_slider(ui, &slider_ex1, 0.f, 100.f, 5.f, &opts1);

    static float slider_ex2 = 30.f;
    iui_slider_options opts2 = {
        .active_track_color = 0x4CAF50FF,
        .inactive_track_color = 0xE0E0E0FF,
        .handle_color = 0x388E3CFF,
        .show_value_indicator = true,
        .value_format = "%.1f",
    };
    iui_slider(ui, &slider_ex2, 0.f, 100.f, 0.5f, &opts2);

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "LINEAR PROGRESS");
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                    "Slider-controlled:");
    iui_progress_linear(ui, slider_val, 100, false);
    iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Animated:");
    iui_progress_linear(ui, animated_progress, 100, false);

    iui_divider(ui);

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "CIRCULAR PROGRESS");
    if (iui_has_vector_primitives(ui)) {
        iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                                   .cols = 4,
                                                   .cell_w = 85,
                                                   .cell_h = 50,
                                                   .pad = 4});
        iui_progress_circular(ui, slider_val, 100, 40, false);
        iui_layout_next(ui, NULL);
        iui_progress_circular(ui, animated_progress, 100, 40, false);
        iui_layout_next(ui, NULL);
        iui_progress_circular(ui, 100 - animated_progress, 100, 40, false);
        iui_layout_next(ui, NULL);
        iui_progress_circular(ui, 0, 100, 40, true);
        iui_layout_end(ui);
    } else {
        iui_text_styled(ui, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT,
                        "Requires vector primitives");
    }

    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT,
                    "LOADING INDICATOR");
    iui_loading_indicator(ui, NULL);
    iui_loading_indicator(ui, &(iui_loading_options) {.contained = true});
}

void components_tab_extras(iui_context *ui, float screen_w, float screen_h)
{
#ifndef CONFIG_MODULE_NAVIGATION
    (void) screen_w, (void) screen_h; /* only the side sheet reads them */
#endif

    /* Extras Tab - tooltips, badges, banner, table, carousel, side sheet */
    static bool show_banner = true;

    /* Tooltip demo */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "TOOLTIPS");
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = 2,
                                               .cell_w = 170,
                                               .cell_h = 36,
                                               .pad = 8});
    if (iui_button(ui, &(iui_button_options) {.label = "Hover for tip",
                                              .alignment = IUI_ALIGN_CENTER,
                                              .style = IUI_BUTTON_FILLED}))
        (void) 0;
    iui_tooltip(ui, "This is a plain tooltip");
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "Rich tooltip",
                                              .alignment = IUI_ALIGN_CENTER,
                                              .style = IUI_BUTTON_TONAL}))
        (void) 0;
    if (iui_tooltip_rich(ui, "Rich Tooltip", "Detailed explanation here",
                         "Learn more"))
        printf("Tooltip action clicked\n");
    iui_layout_end(ui);

    iui_divider(ui);

    /* Badge demo */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "BADGES");
    if (iui_layout_begin(ui, &(iui_layout_opts_t) {
                                 .child_count = 4, .cross = 50.f, .gap = 8})) {
        /* Badge dot */
        iui_rect_t notif_slot = iui_layout_next(ui, NULL);
        float notif_cx = notif_slot.x + notif_slot.width * 0.5f;
        float notif_cy = notif_slot.y + notif_slot.height * 0.5f;
        if (iui_button(ui, &(iui_button_options) {
                               .kind = IUI_BUTTON_KIND_ICON,
                               .icon = "notifications",
                               .icon_style = IUI_ICON_BUTTON_STANDARD}))
            (void) 0;
        iui_badge_dot(ui, notif_cx + 12.f, notif_cy - 12.f);

        /* Badge with count */
        iui_rect_t mail_slot = iui_layout_next(ui, NULL);
        float mail_cx = mail_slot.x + mail_slot.width * 0.5f;
        float mail_cy = mail_slot.y + mail_slot.height * 0.5f;
        if (iui_button(ui, &(iui_button_options) {
                               .kind = IUI_BUTTON_KIND_ICON,
                               .icon = "mail",
                               .icon_style = IUI_ICON_BUTTON_STANDARD}))
            (void) 0;
        iui_badge_number(ui, mail_cx + 12.f, mail_cy - 12.f, 7, 99);

        /* Badge with large count (clamped) */
        iui_rect_t chat_slot = iui_layout_next(ui, NULL);
        float chat_cx = chat_slot.x + chat_slot.width * 0.5f;
        float chat_cy = chat_slot.y + chat_slot.height * 0.5f;
        if (iui_button(ui, &(iui_button_options) {
                               .kind = IUI_BUTTON_KIND_ICON,
                               .icon = "chat",
                               .icon_style = IUI_ICON_BUTTON_STANDARD}))
            (void) 0;
        iui_badge_number(ui, chat_cx + 12.f, chat_cy - 12.f, 150, 99);

        /* Badge with count 0 (hidden) */
        iui_rect_t inbox_slot = iui_layout_next(ui, NULL);
        float inbox_cx = inbox_slot.x + inbox_slot.width * 0.5f;
        float inbox_cy = inbox_slot.y + inbox_slot.height * 0.5f;
        if (iui_button(ui, &(iui_button_options) {
                               .kind = IUI_BUTTON_KIND_ICON,
                               .icon = "inbox",
                               .icon_style = IUI_ICON_BUTTON_STANDARD}))
            (void) 0;
        iui_badge_number(ui, inbox_cx + 12.f, inbox_cy - 12.f, 0, 99);

        iui_layout_end(ui);
    }

    iui_divider(ui);

    /* Banner demo */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "BANNER");
    if (show_banner) {
        iui_banner_options banner_opts = {
            .message = "Network connection lost",
            .action1 = "Retry",
            .action2 = "Dismiss",
            .icon = "warning",
        };
        int banner_action = iui_banner(ui, &banner_opts);
        if (banner_action == 1) {
            printf("Banner: Retry clicked\n");
        } else if (banner_action == 2) {
            show_banner = false;
        }
    } else {
        if (iui_button(ui, &(iui_button_options) {.label = "Show Banner",
                                                  .alignment = IUI_ALIGN_LEFT,
                                                  .style = IUI_BUTTON_TEXT}))
            show_banner = true;
        iui_newline(ui); /* Advance layout to match banner height */
    }

    iui_divider(ui);

    /* Data Table demo */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "DATA TABLE");
    static iui_table_state table = {0}; /* user-provided state */
    const float col_widths[] = {-1.f, 80.f, 60.f};
    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE,
                                               .table = &table,
                                               .cols = 3,
                                               .widths = col_widths,
                                               .header = true});

    iui_layout_next(ui, "Name");
    iui_layout_next(ui, "Role");
    iui_layout_next(ui, "ID");

    iui_layout_next(ui, "Alice");
    iui_layout_next(ui, "Admin");
    iui_layout_next(ui, "001");

    iui_layout_next(ui, "Bob");
    iui_layout_next(ui, "User");
    iui_layout_next(ui, "002");

    iui_layout_next(ui, "Carol");
    iui_layout_next(ui, "Guest");
    iui_layout_next(ui, "003");

    iui_layout_end(ui);

    iui_divider(ui);

    /* Carousel: a row of items that scrolls sideways */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "CAROUSEL");
    static iui_carousel_state carousel = {0};
    static const char *const carousel_titles[] = {"Lake", "Forest", "Desert",
                                                  "Coast", "Mountain"};
    iui_carousel_begin(ui, &carousel, 0.f, 90.f);
    for (int i = 0; i < 5; i++) {
        char image[16];
        snprintf(image, sizeof(image), "Photo %d", i + 1);
        if (iui_carousel_item(ui, &carousel, image, carousel_titles[i]))
            printf("Carousel item %d clicked\n", i + 1);
    }
    iui_carousel_end(ui, &carousel);

#ifdef CONFIG_MODULE_NAVIGATION
    iui_divider(ui);

    /* Side sheet: a standard one, which leaves the windows usable. It is begun
     * in this window and drawn over the screen.
     */
    iui_text_styled(ui, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "SIDE SHEET");
    static iui_side_sheet_state side_sheet = {.width = 220.f};
    const iui_overlay_opts_t side = {.kind = IUI_OVERLAY_SIDE_SHEET,
                                     .state = &side_sheet,
                                     .screen_w = screen_w,
                                     .screen_h = screen_h};
    if (iui_button(ui, &(iui_button_options) {.label = "Open side sheet",
                                              .alignment = IUI_ALIGN_CENTER,
                                              .style = IUI_BUTTON_TONAL}))
        iui_overlay_open(ui, &side);
    if (iui_overlay_begin(ui, &side)) {
        iui_text_styled(ui, IUI_TEXT_TITLE_MEDIUM, IUI_ALIGN_LEFT,
                        "Side sheet");
        iui_divider(ui);
        iui_text(ui, IUI_ALIGN_LEFT, "Supplementary content");
        iui_divider(ui); /* not iui_newline(): it returns to the window's x */
        if (iui_button(ui, &(iui_button_options) {.label = "Close",
                                                  .alignment = IUI_ALIGN_CENTER,
                                                  .style = IUI_BUTTON_TONAL}))
            iui_overlay_close(ui, &side);
        iui_overlay_end(ui, &side);
    }
#endif
}
