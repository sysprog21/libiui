# MD3 coverage

What fraction of Material Design 3 the tree implements, counted apart from
conformance to the sizes it does implement (`src/md3-spec.dsl`, `make check-gen`).
`make check-md3` (`scripts/md3-coverage.py`) reads the table below and fails when
a row's evidence is missing from the tree or a spec entry is in no row. It does
not notice a `planned` row whose feature has since been added.

Catalog snapshot: 2027-01-01, the component list of the public Material Design 3
components index (m3.material.io/components), Baseline and Expressive. The list
is typed in by hand; nothing fetches it, so a later catalog change is not seen
until someone updates this file.

## States

| State          | Meaning                                                              |
|----------------|----------------------------------------------------------------------|
| `done`         | Implemented, and each of spec entry, golden image and test exists    |
| `partial`      | Implemented; at least one of spec entry, golden, test is missing, named in the Gap column |
| `planned`      | Not implemented (no API, spec, golden or test yet)                   |
| `out-of-scope` | Decided against, with the reason in the Gap column                   |

The columns name evidence the script looks up: `API` a symbol of
`include/iui.h`, `Spec` a `COMPONENT` of `src/md3-spec.dsl`, `Golden` a
`tests/golden/<name>.png`, `Test` a `test-file.c::name` (function `test_<name>`).
`-` means none. A golden is a whole-scene image, so a row cites one only when a
scene shows that variant.

The table records no per-item size cost or accessibility entry.

## Matrix

| Family | Variant | State | API | Spec | Golden | Test | Gap |
|--------|---------|-------|-----|------|--------|------|-----|
| Common button | tonal | done | iui_button, IUI_BUTTON_TONAL | button | button | test-component.c::button_styled_variants | |
| Common button | filled, outlined, text, elevated | partial | iui_button, IUI_BUTTON_FILLED, IUI_BUTTON_OUTLINED, IUI_BUTTON_TEXT, IUI_BUTTON_ELEVATED | button | - | test-component.c::outlined_buttons_round_corners | no golden for these styles |
| Icon button | standard, filled, tonal, outlined, toggle | partial | iui_button, IUI_BUTTON_KIND_ICON | icon_button | - | test-component.c::icon_button_styles_and_toggle | no golden |
| FAB | small, standard, large | partial | iui_button, IUI_BUTTON_KIND_FAB, IUI_FAB_SMALL, IUI_FAB_LARGE | fab_small, fab, fab_large | - | test-component.c::fab_sizes_and_clicks | no golden |
| Extended FAB | label and icon | partial | iui_button, IUI_BUTTON_KIND_EXTENDED_FAB | fab_extended | - | test-component.c::fab_sizes_and_clicks | no golden |
| FAB menu | open stack of actions | done | iui_button, IUI_BUTTON_KIND_FAB_MENU | fab_menu_item | fab_menu | test-fabmenu.c::fab_menu_open_geometry | standard size and one color scheme; no scrim, no per-item colors, no open or close animation |
| Button group | connected, standard | done | iui_button_group, iui_button_group_options | button_group | button_group | test-buttongroup.c::group_single_select | outlined and text styles draw as tonal; no icon-only buttons; no overflow menu |
| Segmented button | single select (legacy form) | partial | iui_segmented | segmented | - | test-component.c::segmented_touch_target | no golden; the catalog replaces it with the button group |
| Split button | label button with trailing menu toggle | done | iui_button_group, IUI_BUTTON_GROUP_SPLIT | split_button | split_button | test-buttongroup.c::split_button | the menu itself is the caller's; small size only; elevated draws no shadow |
| Loading indicator | uncontained, contained | done | iui_loading_indicator, iui_loading_options | loading_indicator | loading | test-loading.c::loading_geometry | the forms are lobed discs that approximate the catalog shapes |
| Toolbar | docked, floating | done | iui_nav_begin, IUI_NAV_TOOLBAR, iui_toolbar_state | toolbar_docked, toolbar_floating | toolbar_docked, toolbar_floating | test-toolbar.c::toolbar_docked, test-toolbar.c::toolbar_floating | actions only: no labels, overflow menu, vibrant color scheme or FAB |
| Card | elevated | done | iui_card_begin, IUI_CARD_ELEVATED | card | card | test-component.c::card_components | |
| Card | filled, outlined | partial | iui_card_begin, IUI_CARD_FILLED, IUI_CARD_OUTLINED | card | - | test-component.c::card_components | no golden |
| Carousel | scrolling items | partial | iui_carousel_begin, iui_carousel_item, iui_carousel_end | carousel | - | test-scroll.c::carousel_keeps_layout_height | no golden; an item shows a text label, not caller content; no multi-browse or hero layouts |
| Checkbox | two-state | partial | iui_checkbox | - | checkbox | - | no spec entry; toggling is asserted by scripts/headless-test.py, not by a C test |
| Checkbox | indeterminate | planned | - | - | - | - | not implemented |
| Radio button | | partial | iui_radio | - | radio | - | no spec entry; selection is asserted by scripts/headless-test.py, not by a C test |
| Switch | toggle | done | iui_switch | switch | switch | test-component.c::switch_component | |
| Switch | with on and off icons | partial | iui_switch | switch | - | test-component.c::switch_component | no golden |
| Slider | continuous, stepped value | done | iui_slider | slider | slider | test-slider.c::slider_step_quantization | |
| Slider | value indicator, end labels, custom colors | partial | iui_slider_options | slider | - | test-slider.c::slider_value_indicator | no golden |
| Slider | tick marks | done | iui_slider_options | slider_tick | slider_ticks | test-slider.c::slider_ticks | horizontal only; dots at steps no closer than 8dp, none for a continuous slider |
| Slider | vertical | planned | - | - | - | - | not implemented |
| Range slider | two thumbs | partial | iui_range_slider, iui_range_slider_state | range_slider | - | test-slider.c::range_slider_tracks_final_thumb | no golden |
| Chip | assist, filter, input, suggestion | partial | iui_chip, IUI_CHIP_ASSIST, IUI_CHIP_FILTER, IUI_CHIP_INPUT, IUI_CHIP_SUGGESTION | chip | - | test-chip.c::chip_filter_states | no golden |
| Tabs | primary | done | iui_tabs, IUI_TAB_PRIMARY | tab | tabs | test-component.c::tabs_with_icons_click | |
| Tabs | secondary | partial | iui_tabs, IUI_TAB_SECONDARY | tab | - | test-component.c::tab_indicator_styles | no golden |
| Text field | filled | done | iui_textfield, IUI_TEXTFIELD_FILLED | textfield | textfield | test-component.c::textfield_variants | |
| Text field | outlined, leading and trailing icons, password, read-only, disabled | partial | iui_textfield_options, IUI_TEXTFIELD_OUTLINED | textfield | - | test-component.c::textfield_variants | no golden |
| Text field | floating label, supporting text, error text, counter | planned | - | - | - | - | only a placeholder is drawn |
| Text field | multi-line | planned | - | - | - | - | single line only |
| Search bar | bar with icons | partial | iui_search_bar, iui_search_bar_options | search_bar | - | test-component.c::search_bar_type_submit_clear | no golden |
| Search view | full-screen suggestions | partial | iui_overlay_open, IUI_OVERLAY_SEARCH_VIEW | search_view | - | test-modal.c::search_view_consumes_click | no golden |
| Exposed dropdown | menu below a field, label, helper text | partial | iui_dropdown, iui_dropdown_options | dropdown | - | test-input.c::dropdown_draws_arrow | no golden |
| Menu | vertical list | partial | iui_overlay_open, IUI_OVERLAY_MENU | menu, menu_item | - | test-modal.c::menu_item_basic | no golden |
| Menu | submenu | planned | - | - | - | - | not implemented |
| Dialog | basic | partial | iui_overlay_open, IUI_OVERLAY_DIALOG | dialog | - | test-modal.c::dialog_render | no golden |
| Dialog | full-screen | partial | iui_overlay_open, IUI_OVERLAY_FULLSCREEN_DIALOG | fullscreen_dialog | - | test-modal.c::fullscreen_dialog_content_layout | no golden |
| Date picker | modal | partial | iui_overlay_open, IUI_OVERLAY_DATE_PICKER, iui_date_picker_state | date_picker_day | - | test-component.c::date_time_picker_functions | no golden |
| Date picker | range, docked, input | planned | - | - | - | - | not implemented |
| Time picker | dial | partial | iui_overlay_open, IUI_OVERLAY_TIME_PICKER, iui_time_picker_state | time_picker_dial, time_picker_display | - | test-modal.c::time_picker_24h_inner_ring | no golden |
| Time picker | input | planned | - | - | - | - | not implemented |
| Bottom sheet | standard, modal | partial | iui_overlay_open, IUI_OVERLAY_BOTTOM_SHEET | bottom_sheet | - | test-bottomsheet.c::bottom_sheet_render_open | no golden |
| Side sheet | standard, modal | partial | iui_overlay_open, IUI_OVERLAY_SIDE_SHEET | side_sheet | - | test-navigation.c::modal_side_sheet_consumes_scrim_press | no golden |
| Snackbar | with action | partial | iui_overlay_open, IUI_OVERLAY_SNACKBAR | snackbar | - | test-modal.c::snackbar_with_action | no golden |
| Tooltip | plain | partial | iui_tooltip | tooltip | - | test-component.c::plain_tooltip | no golden |
| Tooltip | rich | partial | iui_tooltip_rich | tooltip | - | test-modal.c::rich_tooltip_action_reachable | no golden |
| Banner | | partial | iui_banner, iui_banner_options | banner | - | test-component.c::banner_message_with_full_clip_stack | no golden; the catalog no longer lists it |
| Badge | dot, number | partial | iui_badge_dot, iui_badge_number | badge_dot, badge_label | - | test-component.c::badges | no golden |
| Progress indicator | linear, indeterminate | partial | iui_progress_linear | progress_bar | - | test-component.c::progress_indicators | no golden |
| Progress indicator | circular, indeterminate | partial | iui_progress_circular | - | - | test-component.c::progress_indicators | no spec entry; no golden |
| Divider | full width, list inset | partial | iui_divider, iui_list_divider | - | divider | - | no spec entry; no behavioral test |
| List | one, two, three line | partial | iui_list_item, iui_list_item_options | list_item_one_line, list_item_two_line, list_item_three_line | - | test-component.c::list_item_heights_clicks_controls | no golden |
| Data table | header, rows | partial | iui_layout_begin, iui_layout_next | data_table_header, data_table_row | - | test-component.c::table_layout | no golden; not a catalog component |
| Top app bar | small, medium, large | partial | iui_top_app_bar, iui_top_app_bar_action | appbar_small, appbar_medium, appbar_large | - | test-component.c::top_app_bar_layout_and_clicks | no golden |
| Bottom app bar | actions and FAB | partial | iui_nav_begin, IUI_NAV_BOTTOM_APP_BAR | bottom_app_bar | - | test-component.c::bottom_app_bar_actions_and_fab | no golden; legacy, the catalog replaces it with the toolbar |
| Navigation bar | | partial | iui_nav_begin, IUI_NAV_BAR | nav_bar | - | test-navigation.c::nav_bar_click_detection | no golden |
| Navigation rail | collapsed, expanded | partial | iui_nav_begin, IUI_NAV_RAIL | nav_rail | - | test-navigation.c::nav_rail_expanded | no golden |
| Navigation drawer | modal, standard | partial | iui_nav_begin, IUI_NAV_DRAWER | nav_drawer | - | test-navigation.c::nav_drawer_basic | no golden |
| Text | glyphs beyond ASCII | planned | - | - | - | - | the built-in font covers ASCII; no flash cost recorded, no decision |
| Text | right-to-left | planned | - | - | - | - | no shaping or bidirectional layout; no decision |

## Counts

`make check-md3` prints the rows per state and the families with an
implementation; a family with one implemented variant counts. A family or
variant absent from the table is not implemented.
