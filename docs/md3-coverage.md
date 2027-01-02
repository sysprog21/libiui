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
| `done`         | Implemented, and each of spec entry, golden image and test exists; the Gap column is empty: a gap is its own row |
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
| FAB menu | open stack of actions | done | iui_button, IUI_BUTTON_KIND_FAB_MENU | fab_menu_item | fab_menu | test-fabmenu.c::fab_menu_open_geometry |  |
| FAB menu | other sizes and color schemes | out-of-scope | - | - | - | - | the menu is one 56dp FAB with the primary container scheme; the catalog sizes and schemes change the FAB and every item together, and each needs its own size and color entries in the spec with no layout in the tree asking for them |
| FAB menu | scrim behind the open menu | out-of-scope | - | - | - | - | a scrim must be drawn after everything it covers; widgets are drawn in call order and there is no deferred overlay pass (see the dropdown placement rule in include/iui.h), so a scrim drawn by the menu would cover only what the caller drew before it; a caller that wants one draws its own |
| FAB menu | per-item colors | out-of-scope | - | - | - | - | every item uses the menu scheme; per-item color overrides need a color array in the options, and no layout in the tree asks for one |
| FAB menu | open and close animation | out-of-scope | - | - | - | - | the menu is shown while the caller's bool is true and takes no progress state of its own; an animation needs a progress value kept in the caller's state, which the options struct does not hold |
| Button group | connected, standard | done | iui_button_group, iui_button_group_options | button_group | button_group, button_group_elevated, button_group_styles | test-buttongroup.c::group_single_select, test-buttongroup.c::group_elevated_shadow, test-buttongroup.c::group_outlined_and_text, test-buttongroup.c::group_icon_only |  |
| Button group | overflow menu | out-of-scope | - | - | - | - | a group that does not fit squeezes its labels instead of moving buttons into a menu; the menu itself would be the caller's overlay, as for the toolbar, and the group has no slot to open it |
| Segmented button | single select (legacy form, replaced by the button group in the catalog) | done | iui_segmented | segmented | segmented | test-component.c::segmented_touch_target, test-component.c::segmented_labels_centered |  |
| Split button | label button with trailing menu toggle | done | iui_button_group, IUI_BUTTON_GROUP_SPLIT | split_button | split_button, button_group_elevated | test-buttongroup.c::split_button, test-buttongroup.c::group_elevated_shadow |  |
| Split button | sizes other than small | out-of-scope | - | - | - | - | the height is the 40dp of the button group; the catalog sizes change height, label style, icon size, corner radii and padding together, and each needs its own size entry in the spec with no layout in the tree asking for them |
| Split button | menu contents | out-of-scope | - | - | - | - | the chevron button only toggles the caller's menu_open flag; the menu it opens is an IUI_OVERLAY_MENU the caller draws |
| Loading indicator | uncontained, contained | done | iui_loading_indicator, iui_loading_options | loading_indicator | loading | test-loading.c::loading_geometry | |
| Loading indicator | catalog contour morph | done | iui_loading_indicator | loading_indicator | loading | test-loading.c::loading_contour | |
| Loading indicator | contour morph in the tiny preset | out-of-scope | - | - | - | - | `CONFIG_FEATURE_LOADING_CONTOURS` is off there and the indicator keeps its lobed discs: with it on the replay image of the Cortex-M4 port is about 840 B over its flash budget (measured with arm-none-eabi-gcc 13.2), and the outlines are 6.4 KB of flash for an application that draws the indicator (docs/config.md) |
| Toolbar | docked, floating | done | iui_nav_begin, IUI_NAV_TOOLBAR, iui_toolbar_state | toolbar_docked, toolbar_floating | toolbar_docked, toolbar_floating | test-toolbar.c::toolbar_docked, test-toolbar.c::toolbar_floating |  |
| Toolbar | vibrant color scheme | done | iui_nav_begin, IUI_NAV_TOOLBAR, iui_toolbar_state | toolbar_docked, toolbar_floating | toolbar_vibrant | test-toolbar.c::toolbar_vibrant_scheme | |
| Toolbar | FAB | out-of-scope | - | - | - | - | a FAB beside a toolbar is an ordinary iui_button FAB placed next to the bar; the bar has no slot that lays it out or sizes the bar around it |
| Toolbar | labels, overflow, keyboard | done | iui_nav_begin, IUI_NAV_TOOLBAR, iui_toolbar_state, IUI_NAV_ITEM_OVERFLOW | toolbar_docked | toolbar_labels | test-toolbar.c::toolbar_focus_and_activation, test-toolbar.c::toolbar_labels_and_overflow, test-toolbar.c::toolbar_clipped_actions_take_no_focus, test-toolbar.c::toolbar_same_label_actions_have_own_ids, test-toolbar.c::toolbar_clipped_action_keeps_neighbor_id, test-toolbar.c::toolbar_enclosing_clip_keeps_focus_order |  |
| Toolbar | overflow menu contents | out-of-scope | - | - | - | - | the overflow action toggles overflow_open and reports where the menu goes; the menu is an IUI_OVERLAY_MENU the caller draws |
| Toolbar | full label in a floating toolbar | out-of-scope | - | - | - | - | a floating bar is as wide as its actions, so a label is cut at the 48dp cell; a wider cell would change the bar's width for every floating toolbar |
| Card | elevated | done | iui_card_begin, IUI_CARD_ELEVATED | card | card | test-component.c::card_components | |
| Card | filled, outlined | done | iui_card_begin, IUI_CARD_FILLED, IUI_CARD_OUTLINED | card | card_styles | test-component.c::card_style_containers | |
| Carousel | scrolling items | done | iui_carousel_begin, iui_carousel_item, iui_carousel_end | carousel | carousel | test-scroll.c::carousel_items_scroll, test-scroll.c::carousel_keeps_layout_height |  |
| Carousel | caller content in an item | out-of-scope | - | - | - | - | an item draws a tile with a text label; the tree has no way to hand a caller the item rectangle between two calls and keep the carousel clip and scroll, and an image or arbitrary widget would need one |
| Carousel | multi-browse and hero layouts | out-of-scope | - | - | - | - | every item has one size; the catalog layouts resize items from their scroll position (large, medium and small masks), which needs a per-item size function of the offset and is not present |
| Checkbox | two-state | done | iui_checkbox | checkbox | checkbox, selection_controls | test-component.c::checkbox_and_radio_states, test-component.c::selection_touch_target_and_outline | |
| Checkbox | indeterminate | done | iui_checkbox, iui_checkbox_state_t | checkbox | checkbox_mixed | test-component.c::checkbox_mixed | |
| Radio button | | done | iui_radio | radio | radio, selection_controls | test-component.c::checkbox_and_radio_states, test-component.c::selection_touch_target_and_outline | |
| Switch | toggle | done | iui_switch | switch | switch | test-component.c::switch_component | |
| Switch | with on and off icons | done | iui_switch | switch | selection_controls | test-component.c::switch_component | |
| Slider | continuous, stepped value | done | iui_slider | slider | slider | test-slider.c::slider_step_quantization | |
| Slider | value indicator, end labels, custom colors | done | iui_slider_options | slider | sliders | test-slider.c::slider_value_indicator, test-slider.c::slider_labels, test-slider.c::slider_custom_colors | |
| Slider | tick marks | done | iui_slider_options | slider_tick | slider_ticks | test-slider.c::slider_ticks | |
| Slider | vertical | out-of-scope | - | - | - | - | the track, thumb and pointer mapping are horizontal only; a vertical slider would need a second axis in the drawing and the pointer mapping, and no supported layout asks for one |
| Range slider | two thumbs | done | iui_range_slider, iui_range_slider_state | range_slider | sliders | test-slider.c::range_slider_tracks_final_thumb | |
| Chip | assist, filter, input, suggestion | done | iui_chip, IUI_CHIP_ASSIST, IUI_CHIP_FILTER, IUI_CHIP_INPUT, IUI_CHIP_SUGGESTION | chip | chips | test-chip.c::chip_assist_click, test-chip.c::chip_filter_toggle, test-chip.c::chip_input_removal, test-chip.c::chip_input_body_click, test-chip.c::chip_input_remove_click, test-chip.c::chip_suggestion_basic | |
| Tabs | primary | done | iui_tabs, IUI_TAB_PRIMARY | tab | tabs | test-component.c::tabs_with_icons_click | |
| Tabs | secondary | done | iui_tabs, IUI_TAB_SECONDARY | tab | tabs_secondary | test-component.c::tab_indicator_styles | |
| Text field | filled | done | iui_textfield, IUI_TEXTFIELD_FILLED | textfield | textfield | test-component.c::textfield_variants | |
| Text field | outlined, leading and trailing icons, password, read-only, disabled | done | iui_textfield_options, IUI_TEXTFIELD_OUTLINED | textfield | textfields, textfield_states | test-component.c::textfield_style_containers, test-component.c::textfield_icon_clicks, test-input.c::password_mask_per_codepoint, test-tracking.c::read_only_field_ignores_typing, test-behavior.c::behavior_disabled_textfield_ignores_typing | |
| Text field | supporting text, error text, counter | done | iui_textfield_options | textfield_supporting | textfield_supporting | test-component.c::textfield_supporting_text | |
| Text field | floating label | out-of-scope | - | - | - | - | the field has no label member: a caller draws the label row above it and a placeholder hints inside, so no per-field animation state is kept |
| Text field | multi-line | out-of-scope | - | - | - | - | the field is one line: it scrolls horizontally and Enter submits it; wrapping, a caret across lines and vertical scroll are an editor, left to the application |
| Search bar | bar with icons | done | iui_search_bar, iui_search_bar_options | search_bar | search_bar | test-component.c::search_bar_type_submit_clear | |
| Search view | full-screen suggestions | done | iui_overlay_open, IUI_OVERLAY_SEARCH_VIEW | search_view | search_view | test-modal.c::search_view_consumes_click | |
| Exposed dropdown | menu below a field, label, helper text | done | iui_dropdown, iui_dropdown_options | dropdown | dropdown | test-input.c::dropdown_menu_draws_on_open, test-input.c::dropdown_label_and_helper_text, test-input.c::dropdown_open_menu_takes_layout_height | |
| Exposed dropdown | menu above a field that is cut off below or in a grid | done | iui_dropdown, iui_dropdown_options | dropdown | dropdown_upward | test-input.c::dropdown_opens_upward_when_cut_off | |
| Menu | vertical list | done | iui_overlay_open, IUI_OVERLAY_MENU | menu, menu_item | menu | test-modal.c::menu_item_kinds, test-modal.c::menu_item_basic | |
| Menu | submenu | out-of-scope | - | - | - | - | a menu is one level; the overlay stack nests, but built-in submenu behavior (keeping the child open while the pointer crosses from its parent item) is not provided, and a caller can open a second menu from an item |
| Dialog | basic | done | iui_overlay_open, IUI_OVERLAY_DIALOG | dialog | dialog, dialog_fading | test-modal.c::dialog_button_click_index, test-modal.c::modal_surfaces_dim_the_screen, test-modal.c::dialog_render, test-modal.c::modal_surface_scrim_fade_and_theme_alpha, test-modal.c::modal_surface_scrim_fades_out | |
| Dialog | full-screen | done | iui_overlay_open, IUI_OVERLAY_FULLSCREEN_DIALOG | fullscreen_dialog | fullscreen_dialog | test-modal.c::fullscreen_dialog_content_layout | |
| Date picker | modal | done | iui_overlay_open, IUI_OVERLAY_DATE_PICKER, iui_date_picker_state | date_picker_day | date_picker | test-component.c::date_time_picker_functions, test-modal.c::modal_surfaces_dim_the_screen, test-modal.c::modal_surface_scrim_fade_and_theme_alpha | |
| Date picker | range, docked, input | out-of-scope | - | - | - | - | only the modal single-date picker exists; a range needs a second selection state, a docked calendar needs anchoring to its field, and typed input needs date parsing |
| Time picker | dial | done | iui_overlay_open, IUI_OVERLAY_TIME_PICKER, iui_time_picker_state | time_picker_dial, time_picker_display | time_picker | test-modal.c::time_picker_24h_inner_ring, test-modal.c::modal_surfaces_dim_the_screen, test-modal.c::modal_surface_scrim_fade_and_theme_alpha | |
| Time picker | input | out-of-scope | - | - | - | - | only the dial picker exists; the keyboard form needs numeric text fields with 12 and 24 hour parsing |
| Bottom sheet | standard, modal | done | iui_overlay_open, IUI_OVERLAY_BOTTOM_SHEET | bottom_sheet | bottom_sheet_standard, bottom_sheet_modal | test-bottomsheet.c::bottom_sheet_render_open, test-navigation.c::sheets_and_drawer_scrim_only_when_modal | |
| Side sheet | standard, modal | done | iui_overlay_open, IUI_OVERLAY_SIDE_SHEET | side_sheet | side_sheet_standard, side_sheet_modal | test-navigation.c::modal_side_sheet_consumes_scrim_press, test-navigation.c::sheets_and_drawer_scrim_only_when_modal | |
| Snackbar | with action | done | iui_overlay_open, IUI_OVERLAY_SNACKBAR | snackbar | snackbar | test-modal.c::snackbar_action_click, test-modal.c::snackbar_with_action | |
| Tooltip | plain | done | iui_tooltip | tooltip | tooltip_plain | test-component.c::plain_tooltip | |
| Tooltip | rich | done | iui_tooltip_rich | tooltip | tooltip_rich | test-modal.c::rich_tooltip_action_reachable | |
| Banner | (no longer in the catalog) | done | iui_banner, iui_banner_options | banner | banner | test-component.c::banner_actions, test-component.c::banner_message_with_full_clip_stack |  |
| Badge | dot, number | done | iui_badge_dot, iui_badge_number | badge_dot, badge_label | badges | test-component.c::badges | |
| Progress indicator | linear, indeterminate | done | iui_progress_linear | progress_bar | progress | test-component.c::progress_determinate_fill, test-component.c::progress_indeterminate_clock | |
| Progress indicator | circular, indeterminate | partial | iui_progress_circular | - | progress | test-component.c::progress_determinate_fill, test-component.c::progress_indeterminate_clock | permanent gap, no spec entry: the diameter is a caller argument, so there is no fixed size to require; the track stroke is 1dp and the arc stroke 2dp |
| Divider | full width, list inset | partial | iui_divider, iui_list_divider | - | divider, dividers | test-component.c::divider_full_width_and_inset, test-component.c::list_divider | permanent gap, no spec entry: a divider is a fixed 1dp line, so nothing varies to validate; the 16dp inset is checked through the list item entries and the test |
| List | one, two, three line | done | iui_list_item, iui_list_item_options | list_item_one_line, list_item_two_line, list_item_three_line | lists | test-component.c::list_item_heights_clicks_controls, test-component.c::list_item_lines_drawn | |
| Data table | header, rows (not a catalog component) | done | iui_layout_begin, iui_layout_next | data_table_header, data_table_row | data_table | test-component.c::table_layout |  |
| Top app bar | small, medium, large | done | iui_top_app_bar, iui_top_app_bar_action | appbar_small, appbar_medium, appbar_large | top_app_bars, top_app_bar_large | test-component.c::top_app_bar_layout_and_clicks | |
| Bottom app bar | actions and FAB (legacy, replaced by the toolbar in the catalog) | done | iui_nav_begin, IUI_NAV_BOTTOM_APP_BAR | bottom_app_bar | bottom_app_bar | test-component.c::bottom_app_bar_actions_and_fab |  |
| Navigation bar | | done | iui_nav_begin, IUI_NAV_BAR | nav_bar | nav_bar | test-navigation.c::nav_bar_click_detection | |
| Navigation rail | collapsed, expanded | done | iui_nav_begin, IUI_NAV_RAIL | nav_rail | nav_rail, nav_rail_expanded | test-navigation.c::nav_rail_collapsed_and_expanded_widths, test-navigation.c::nav_rail_expanded | |
| Navigation drawer | modal, standard | done | iui_nav_begin, IUI_NAV_DRAWER | nav_drawer | nav_drawer_modal, nav_drawer_standard | test-navigation.c::nav_drawer_basic, test-navigation.c::sheets_and_drawer_scrim_only_when_modal | |
| Text | UTF-8 input, editing by code point, fallback glyph | partial | iui_textfield | - | - | test-text.c::text_edits_by_code_point, test-text.c::text_fallback_glyph, test-text.c::text_vector_fallback_draws_box, test-text.c::text_bitmap_fallback_per_byte, test-text.c::text_truncated_sequences_stay_inside | no golden; see docs/text-support.md |
| Text | glyphs beyond ASCII | out-of-scope | - | - | - | - | the built-in fonts cover ASCII and a larger table does not fit the M4 images; other code points draw the fallback (docs/text-support.md) |
| Text | right-to-left, shaping | out-of-scope | - | - | - | - | needs a bidirectional and shaping engine and font data, a larger change than the library takes on; text is left to right (docs/text-support.md) |

## Counts

`make check-md3` prints the rows per state and the families with an
implementation; a family with one implemented variant counts. A family or
variant absent from the table is not implemented.
