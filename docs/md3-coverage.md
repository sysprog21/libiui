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
| Common button | filled, outlined, text, elevated | done | iui_button, IUI_BUTTON_FILLED, IUI_BUTTON_OUTLINED, IUI_BUTTON_TEXT, IUI_BUTTON_ELEVATED | button | button_styles | test-component.c::button_style_containers, test-component.c::button_elevated_shadow, test-component.c::outlined_buttons_round_corners | |
| Icon button | standard, filled, tonal, outlined, toggle | done | iui_button, IUI_BUTTON_KIND_ICON | icon_button | icon_buttons | test-component.c::icon_button_styles_and_toggle, test-component.c::icon_button_plain_container_colors | |
| FAB | small, standard, large | done | iui_button, IUI_BUTTON_KIND_FAB, IUI_FAB_SMALL, IUI_FAB_LARGE | fab_small, fab, fab_large | fab | test-component.c::fab_sizes_and_clicks | |
| Extended FAB | label and icon | done | iui_button, IUI_BUTTON_KIND_EXTENDED_FAB | fab_extended | fab | test-component.c::fab_sizes_and_clicks | |
| FAB menu | open stack of actions | done | iui_button, IUI_BUTTON_KIND_FAB_MENU | fab_menu_item | fab_menu | test-fabmenu.c::fab_menu_open_geometry | standard size and one color scheme; no scrim, no per-item colors, no open or close animation |
| Button group | connected, standard | done | iui_button_group, iui_button_group_options | button_group | button_group | test-buttongroup.c::group_single_select | outlined and text styles draw as tonal; no icon-only buttons; no overflow menu |
| Segmented button | single select (legacy form) | done | iui_segmented | segmented | segmented | test-component.c::segmented_touch_target, test-component.c::segmented_labels_centered | the catalog replaces it with the button group |
| Split button | label button with trailing menu toggle | done | iui_button_group, IUI_BUTTON_GROUP_SPLIT | split_button | split_button | test-buttongroup.c::split_button | the menu itself is the caller's; small size only; elevated draws no shadow |
| Loading indicator | uncontained, contained | done | iui_loading_indicator, iui_loading_options | loading_indicator | loading | test-loading.c::loading_geometry | the forms are lobed discs that approximate the catalog shapes |
| Toolbar | docked, floating | done | iui_nav_begin, IUI_NAV_TOOLBAR, iui_toolbar_state | toolbar_docked, toolbar_floating | toolbar_docked, toolbar_floating | test-toolbar.c::toolbar_docked, test-toolbar.c::toolbar_floating | actions only: no labels, overflow menu, vibrant color scheme or FAB |
| Card | elevated | done | iui_card_begin, IUI_CARD_ELEVATED | card | card | test-component.c::card_components | |
| Card | filled, outlined | done | iui_card_begin, IUI_CARD_FILLED, IUI_CARD_OUTLINED | card | card_styles | test-component.c::card_style_containers | |
| Carousel | scrolling items | done | iui_carousel_begin, iui_carousel_item, iui_carousel_end | carousel | carousel | test-scroll.c::carousel_items_scroll, test-scroll.c::carousel_keeps_layout_height | an item shows a text label, not caller content; no multi-browse or hero layouts |
| Checkbox | two-state | partial | iui_checkbox | - | checkbox, selection_controls | test-component.c::checkbox_and_radio_states | no spec entry: the tracked row is 24dp high and the runtime check flags it against the 48dp touch target (src/input.c); the unchecked box is a faint fill with no outline |
| Checkbox | indeterminate | planned | - | - | - | - | not implemented |
| Radio button | | partial | iui_radio | - | radio, selection_controls | test-component.c::checkbox_and_radio_states | no spec entry: the tracked row is 24dp high and the runtime check flags it against the 48dp touch target (src/input.c); the unchosen button is a faint fill with no outline |
| Switch | toggle | done | iui_switch | switch | switch | test-component.c::switch_component | |
| Switch | with on and off icons | done | iui_switch | switch | selection_controls | test-component.c::switch_component | |
| Slider | continuous, stepped value | done | iui_slider | slider | slider | test-slider.c::slider_step_quantization | |
| Slider | value indicator, end labels, custom colors | done | iui_slider_options | slider | sliders | test-slider.c::slider_value_indicator, test-slider.c::slider_labels, test-slider.c::slider_custom_colors | |
| Slider | tick marks | done | iui_slider_options | slider_tick | slider_ticks | test-slider.c::slider_ticks | horizontal only; dots at steps no closer than 8dp, none for a continuous slider |
| Slider | vertical | planned | - | - | - | - | not implemented |
| Range slider | two thumbs | done | iui_range_slider, iui_range_slider_state | range_slider | sliders | test-slider.c::range_slider_tracks_final_thumb | |
| Chip | assist, filter, input, suggestion | done | iui_chip, IUI_CHIP_ASSIST, IUI_CHIP_FILTER, IUI_CHIP_INPUT, IUI_CHIP_SUGGESTION | chip | chips | test-chip.c::chip_assist_click, test-chip.c::chip_filter_toggle, test-chip.c::chip_input_removal, test-chip.c::chip_suggestion_basic | |
| Tabs | primary | done | iui_tabs, IUI_TAB_PRIMARY | tab | tabs | test-component.c::tabs_with_icons_click | |
| Tabs | secondary | done | iui_tabs, IUI_TAB_SECONDARY | tab | tabs_secondary | test-component.c::tab_indicator_styles | |
| Text field | filled | done | iui_textfield, IUI_TEXTFIELD_FILLED | textfield | textfield | test-component.c::textfield_variants | |
| Text field | outlined, leading and trailing icons, password, read-only, disabled | done | iui_textfield_options, IUI_TEXTFIELD_OUTLINED | textfield | textfields, textfield_states | test-component.c::textfield_style_containers, test-component.c::textfield_icon_clicks, test-input.c::password_mask_per_codepoint, test-tracking.c::read_only_field_ignores_typing, test-behavior.c::behavior_disabled_textfield_ignores_typing | |
| Text field | floating label, supporting text, error text, counter | planned | - | - | - | - | only a placeholder is drawn |
| Text field | multi-line | planned | - | - | - | - | single line only |
| Search bar | bar with icons | done | iui_search_bar, iui_search_bar_options | search_bar | search_bar | test-component.c::search_bar_type_submit_clear | |
| Search view | full-screen suggestions | done | iui_overlay_open, IUI_OVERLAY_SEARCH_VIEW | search_view | search_view | test-modal.c::search_view_consumes_click | |
| Exposed dropdown | menu below a field, label, helper text | done | iui_dropdown, iui_dropdown_options | dropdown | dropdown | test-input.c::dropdown_menu_draws_on_open, test-input.c::dropdown_label_and_helper_text | an open menu is drawn under a later field, and its helper text shows through the first option |
| Menu | vertical list | done | iui_overlay_open, IUI_OVERLAY_MENU | menu, menu_item | menu | test-modal.c::menu_item_kinds, test-modal.c::menu_item_basic | |
| Menu | submenu | planned | - | - | - | - | not implemented |
| Dialog | basic | done | iui_overlay_open, IUI_OVERLAY_DIALOG | dialog | dialog | test-modal.c::dialog_button_click_index, test-modal.c::modal_surfaces_dim_the_screen, test-modal.c::dialog_render | |
| Dialog | full-screen | done | iui_overlay_open, IUI_OVERLAY_FULLSCREEN_DIALOG | fullscreen_dialog | fullscreen_dialog | test-modal.c::fullscreen_dialog_content_layout | |
| Date picker | modal | done | iui_overlay_open, IUI_OVERLAY_DATE_PICKER, iui_date_picker_state | date_picker_day | date_picker | test-component.c::date_time_picker_functions, test-modal.c::modal_surfaces_dim_the_screen | |
| Date picker | range, docked, input | planned | - | - | - | - | not implemented |
| Time picker | dial | done | iui_overlay_open, IUI_OVERLAY_TIME_PICKER, iui_time_picker_state | time_picker_dial, time_picker_display | time_picker | test-modal.c::time_picker_24h_inner_ring, test-modal.c::modal_surfaces_dim_the_screen | |
| Time picker | input | planned | - | - | - | - | not implemented |
| Bottom sheet | standard, modal | done | iui_overlay_open, IUI_OVERLAY_BOTTOM_SHEET | bottom_sheet | bottom_sheet_standard, bottom_sheet_modal | test-bottomsheet.c::bottom_sheet_render_open, test-navigation.c::sheets_and_drawer_scrim_only_when_modal | |
| Side sheet | standard, modal | done | iui_overlay_open, IUI_OVERLAY_SIDE_SHEET | side_sheet | side_sheet_standard, side_sheet_modal | test-navigation.c::modal_side_sheet_consumes_scrim_press, test-navigation.c::sheets_and_drawer_scrim_only_when_modal | |
| Snackbar | with action | done | iui_overlay_open, IUI_OVERLAY_SNACKBAR | snackbar | snackbar | test-modal.c::snackbar_action_click, test-modal.c::snackbar_with_action | |
| Tooltip | plain | done | iui_tooltip | tooltip | tooltip_plain | test-component.c::plain_tooltip | |
| Tooltip | rich | done | iui_tooltip_rich | tooltip | tooltip_rich | test-modal.c::rich_tooltip_action_reachable | |
| Banner | | done | iui_banner, iui_banner_options | banner | banner | test-component.c::banner_actions, test-component.c::banner_message_with_full_clip_stack | the catalog no longer lists it |
| Badge | dot, number | done | iui_badge_dot, iui_badge_number | badge_dot, badge_label | badges | test-component.c::badges | |
| Progress indicator | linear, indeterminate | done | iui_progress_linear | progress_bar | progress | test-component.c::progress_determinate_fill, test-component.c::progress_indeterminate_clock | |
| Progress indicator | circular, indeterminate | partial | iui_progress_circular | - | progress | test-component.c::progress_determinate_fill, test-component.c::progress_indeterminate_clock | no spec entry: the diameter is the caller's and no size is required |
| Divider | full width, list inset | partial | iui_divider, iui_list_divider | - | divider, dividers | test-component.c::divider_full_width_and_inset, test-component.c::list_divider | no spec entry: a divider has no size rule of its own; the 16dp inset is checked through the list item entries and the test |
| List | one, two, three line | done | iui_list_item, iui_list_item_options | list_item_one_line, list_item_two_line, list_item_three_line | lists | test-component.c::list_item_heights_clicks_controls, test-component.c::list_item_lines_drawn | |
| Data table | header, rows | done | iui_layout_begin, iui_layout_next | data_table_header, data_table_row | data_table | test-component.c::table_layout | not a catalog component |
| Top app bar | small, medium, large | done | iui_top_app_bar, iui_top_app_bar_action | appbar_small, appbar_medium, appbar_large | top_app_bars, top_app_bar_large | test-component.c::top_app_bar_layout_and_clicks | |
| Bottom app bar | actions and FAB | done | iui_nav_begin, IUI_NAV_BOTTOM_APP_BAR | bottom_app_bar | bottom_app_bar | test-component.c::bottom_app_bar_actions_and_fab | legacy, the catalog replaces it with the toolbar |
| Navigation bar | | done | iui_nav_begin, IUI_NAV_BAR | nav_bar | nav_bar | test-navigation.c::nav_bar_click_detection | |
| Navigation rail | collapsed, expanded | done | iui_nav_begin, IUI_NAV_RAIL | nav_rail | nav_rail, nav_rail_expanded | test-navigation.c::nav_rail_collapsed_and_expanded_widths, test-navigation.c::nav_rail_expanded | |
| Navigation drawer | modal, standard | done | iui_nav_begin, IUI_NAV_DRAWER | nav_drawer | nav_drawer_modal, nav_drawer_standard | test-navigation.c::nav_drawer_basic, test-navigation.c::sheets_and_drawer_scrim_only_when_modal | |
| Text | glyphs beyond ASCII | planned | - | - | - | - | the built-in font covers ASCII; no flash cost recorded, no decision |
| Text | right-to-left | planned | - | - | - | - | no shaping or bidirectional layout; no decision |

## Counts

`make check-md3` prints the rows per state and the families with an
implementation; a family with one implemented variant counts. A family or
variant absent from the table is not implemented.
