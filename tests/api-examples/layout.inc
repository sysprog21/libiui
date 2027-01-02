/* Layout, containers and data display examples */

static void api_example_layout(iui_context *ctx)
{
    /* example: iui_text iui_newline iui_divider */
    iui_text(ctx, IUI_ALIGN_LEFT, "Total: %d items", 3); /* printf-style */
    iui_newline(ctx);
    iui_divider(ctx);
    /* end */

    /* example: iui_text_styled */
    iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT, "Settings");
    iui_newline(ctx);
    /* end */

    /* example: iui_box_begin iui_box_next iui_box_end */
    iui_sizing_t sizes[] = {IUI_FIXED(80), IUI_GROW(1)};
    if (iui_box_begin(ctx, &(iui_box_config_t) {.direction = IUI_DIR_ROW,
                                                .child_count = 2,
                                                .sizes = sizes,
                                                .gap = 8.f})) {
        iui_rect_t label_cell = iui_box_next(ctx);
        iui_rect_t field_cell = iui_box_next(ctx);
        (void) label_cell, (void) field_cell; /* draw into the cells */
        iui_box_end(ctx);
    }
    /* end */

    /* example: iui_grid_begin iui_grid_next iui_grid_end */
    iui_grid_begin(ctx, 3, 64.f, 32.f, 8.f); /* 3 columns of 64x32 cells */
    for (int i = 0; i < 6; i++) {
        iui_rect_t cell = iui_grid_next(ctx);
        (void) cell;
    }
    iui_grid_end(ctx);
    /* end */

    /* example: iui_layout_metrics */
    iui_layout_metrics_t metrics = iui_layout_metrics(600.f);
    /* columns, margin and gutter for the window-size class of a 600 wide screen */
    /* end */
    (void) metrics;

    /* example: iui_get_layout_rect iui_get_window_rect iui_get_remaining_height */
    iui_rect_t next_row = iui_get_layout_rect(ctx);
    iui_rect_t window = iui_get_window_rect(ctx);
    float room = iui_get_remaining_height(ctx);
    /* end */
    (void) next_row, (void) window, (void) room;

    /* example: iui_require_content_width */
    iui_require_content_width(ctx, 240.f); /* an AUTO_WIDTH window grows to fit */
    /* end */

    /* example: iui_table_begin iui_table_header iui_table_row_begin iui_table_cell iui_table_row_end iui_table_end */
    iui_table_state table;
    iui_table_begin(ctx, &table, 2, (float[]) {-1, 80});
    iui_table_header(ctx, &table, "Name");
    iui_table_header(ctx, &table, "Qty");
    iui_table_row_begin(ctx, &table);
    iui_table_cell(ctx, &table, "Apples");
    iui_table_cell(ctx, &table, "%d", 3);
    iui_table_row_end(ctx, &table);
    iui_table_end(ctx, &table);
    /* end */

    /* example: iui_scroll_begin iui_scroll_end iui_scroll_by iui_scroll_to */
    static iui_scroll_state scroll;
    iui_scroll_begin(ctx, &scroll, 200.f, 100.f); /* 200x100 viewport */
    for (int i = 0; i < 20; i++) {
        iui_text(ctx, IUI_ALIGN_LEFT, "Item %d", i);
        iui_newline(ctx);
    }
    bool scrolls = iui_scroll_end(ctx, &scroll); /* content taller than the view */
    iui_scroll_by(&scroll, 0.f, 16.f);            /* momentum or touch drag */
    iui_scroll_to(&scroll, 0.f, 0.f);             /* back to the top */
    /* end */
    (void) scrolls;

    /* example: iui_carousel_begin iui_carousel_item iui_carousel_end */
    static iui_carousel_state carousel;
    iui_carousel_begin(ctx, &carousel, 240.f, 120.f);
    if (iui_carousel_item(ctx, &carousel, "Mountain", "Alps"))
        puts("Alps chosen");
    iui_carousel_item(ctx, &carousel, "Sea", "Coast");
    iui_carousel_end(ctx, &carousel);
    /* end */

    /* example: iui_list_item iui_list_divider */
    if (iui_list_item(ctx, &(iui_list_item_options) {.headline = "Inbox",
                                                     .supporting = "3 unread"}))
        puts("opened inbox");
    iui_list_divider(ctx);
    /* end */

    /* example: iui_card_begin */
    iui_card_begin(ctx, 10.f, 200.f, 160.f, 80.f, IUI_CARD_ELEVATED);
    /* widgets drawn next lie on the card */
    /* end */
}
