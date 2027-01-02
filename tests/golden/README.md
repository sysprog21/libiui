# Golden images

Reference screenshots for the visual regression gate (`make check-visual`).
Each is a 400x300 RGBA capture (400x560 or 400x440 where noted below) of the
headless software rasterizer, taken from the last frame rendered before the 10-frame
limit, in the default (light) theme, inside a 380x280 window titled "Test"
unless noted below. The scenes are defined in `scripts/headless-test.py`.

| File            | Scene                                                        |
|-----------------|--------------------------------------------------------------|
| `button.png`    | "Click Me" button, clicked on frame 1                        |
| `checkbox.png`  | "Enable" checkbox, clicked on frame 1                        |
| `switch.png`    | "Power" switch, clicked on frame 1                           |
| `radio.png`     | Three radio options; the second is clicked                   |
| `textfield.png` | Focused text field after typing "Hi"                         |
| `slider.png`    | Slider clicked at mid-track                                  |
| `tabs.png`      | Three primary tabs; the second is selected by click          |
| `focus.png`     | Two checkboxes after two Tab key presses                     |
| `divider.png`   | Two buttons separated by a divider                           |
| `card.png`      | Elevated card containing a button                            |
| `layout.png`    | Left, center and right aligned buttons plus a second row     |
| `scroll.png`    | Scroll area with buttons, scrolled by mouse wheel            |
| `button_styles.png` | Filled, outlined, text and elevated buttons              |
| `icon_buttons.png`  | Icon buttons in four styles, plain and toggled           |
| `fab.png`       | Small, standard and large FABs, extended FABs with and without an icon |
| `segmented.png` | Segmented button with the middle segment chosen              |
| `button_group_elevated.png` | Elevated button group and split button, with shadows |
| `button_group_styles.png` | Outlined and text button groups, and an icon-only group |
| `toolbar_vibrant.png` | Docked and floating toolbars in the vibrant color scheme |
| `toolbar_labels.png` | Docked toolbar with labels and an overflow action |
| `chips.png`     | Assist, filter (off and on), input and suggestion chips      |
| `selection_controls.png` | Checkboxes, radio buttons and switches, off and on, with and without switch icons |
| `checkbox_mixed.png` | Unchecked, checked and mixed checkboxes |
| `textfields.png` | Filled, outlined, and outlined with leading and trailing icons |
| `textfield_states.png` | Password, read-only and disabled outlined fields      |
| `textfield_supporting.png` | Outlined fields with supporting text and a counter, and with error text; a filled field over its counter's maximum |
| `sliders.png`   | Slider held on its thumb with a value indicator and end labels, a custom-colored slider, a range slider |
| `progress.png`  | Linear and circular progress, determinate and indeterminate  |
| `tabs_secondary.png` | Three secondary tabs; the second is selected            |
| `search_bar.png` | Search bars with a placeholder and with a query             |
| `dropdown.png`  | A closed dropdown with helper text and an open one           |
| `dropdown_upward.png` | An open dropdown at the bottom of a scroll area, its menu above the field |
| `dividers.png`  | A full-width divider and a list-inset divider                |
| `card_styles.png` | Filled and outlined cards                                  |
| `carousel.png`  | A carousel of items wider than its viewport                  |
| `lists.png`     | One, two and three line list items with icons, meta text and dividers |
| `data_table.png` | Data table with a header and striped rows                   |
| `menu.png`      | Open menu with icons, shortcut text, a divider and a disabled item |
| `tooltip_plain.png` | Plain tooltip over a hovered button                      |
| `tooltip_rich.png` | Rich tooltip with a title and an action over a hovered button |
| `banner.png`    | Banner with an icon and two actions                          |
| `badges.png`    | Dot badge, a count badge and a capped count badge over icon buttons |
| `snackbar.png`  | Snackbar with an action                                      |
| `top_app_bars.png` | Small top app bar with actions, and a medium one          |
| `top_app_bar_large.png` | Large top app bar                                    |
| `bottom_app_bar.png` | Bottom app bar with two actions and a FAB               |
| `nav_bar.png`   | Navigation bar with the second destination selected          |
| `nav_rail.png`, `nav_rail_expanded.png` | Collapsed and expanded navigation rail, two destinations |
| `nav_drawer_modal.png`, `nav_drawer_standard.png` | Modal drawer over a scrim, and a standard drawer |
| `dialog.png`    | Basic dialog with two buttons over the scrim                 |
| `dialog_fading.png` | The scrim left over a dialog closed a few frames earlier, part way through its fade-out |
| `fullscreen_dialog.png` | Full-screen dialog with a header action              |
| `date_picker.png` | Date picker showing June 2026 with the 15th chosen        |
| `time_picker.png` | 12-hour time picker dial at 10:30                         |
| `bottom_sheet_standard.png`, `bottom_sheet_modal.png` | Standard and modal bottom sheets |
| `side_sheet_standard.png`, `side_sheet_modal.png` | Standard and modal side sheets |
| `search_view.png` | Search view with two suggestions                          |

A few scenes differ from the rest: the overlay scenes (dialogs, pickers, search
view) draw in no window, and the date and time pickers render 400x560 so the
whole picker fits; the selection controls render 400x440, as the 48dp checkbox
and radio rows need the height.

## Gate

The gate is exact: every channel of every pixel must equal the golden, and
the dimensions must match. Any rendering change, intended or not, fails it.
When a screenshot and its golden are the same bytes the gate passes without
decoding; encodings of the same pixels that differ are decoded and compared.

The encoder writes one fixed-Huffman deflate block with a 32 KiB match window,
the same bytes on every run and platform. The gate rejects a golden over 60,000
bytes, and the directory stays under 1 MiB.

## Updating

Goldens come only from `make golden-update`; never edit or hand-copy a PNG.
Regeneration is deterministic, so an unchanged renderer leaves
`git diff tests/golden` empty. After an intended rendering change, run
`make golden-update`, inspect the changed images, and commit them with the
change that caused them.

`make check-visual-tolerant` renders with the same headless rasterizer but
compares with a relaxed tolerance (see `--tolerant` in
`scripts/headless-test.py`), which helps when investigating a platform whose
floating-point results differ slightly. It is a diagnostic, not the gate.
