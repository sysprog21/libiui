# Conformance

Three layers say what "conforms" means. Each has one place where it lives and
one command that runs it; CI runs all of them (`make check`, `make check-visual`,
`make check-parity`), so a change that breaks a layer fails CI. There is no
fourth mechanism: a new kind of check goes into one of these.

| Layer | Question | Where it lives | Run by |
|---|---|---|---|
| Spec | Do dimensions, spacing, radii and colors match the MD3 numbers? | `src/md3-spec.dsl`, the validators generated from it, `tests/test-spec.c` | `make check` (`check-unit`, `check-headless`) |
| Pixel | Does a scene draw the same pixels, on every port? | `tests/golden/`, `tests/replay/` | `make check-visual`, `make check-parity` |
| Behavioral | Does the keyboard and pointer do what a user expects? | `tests/test-behavior.c` | `make check` (`check-unit`) |

## Spec

`src/md3-spec.dsl` states each component's constraints (height, touch target,
corner radius, padding, ...) in a small language. `make gen-md3` turns it into
validation code (`src/*-gen.inc`, `tests/test-md3-gen.inc`), which the library
and the headless MD3 tests call; `make check-gen` fails when the generated
files are stale. `tests/test-spec.c` covers what the DSL does not state:
duration tokens, easing, WCAG contrast of the themes, and the validation API.

## Pixel

`tests/golden/` holds one PNG per scene; `make check-visual` renders each scene
headless and compares the pixels with it exactly (`check-visual-tolerant` is
a diagnostic, not a gate); `check-visual` is not part of `make check`. `make check-parity` feeds one scripted
input stream to every port available and compares the frames and the action
logs (see [replay.md](replay.md)), so a port cannot drift from the reference
renderer. Pixel conformance is these two checks and nothing else: a new scene
adds a golden or a replay script.

## Behavioral

`tests/test-behavior.c` holds named cases, each a behavior of the widgets as
the user meets it. Keys and the pointer go in through `iui_input()` between
frames, as a port delivers them; Tab and Shift+Tab are `iui_focus_next()` and
`iui_focus_prev()`, which is what a port calls for them. The result is read from
the widget's return value or the pixels it drew.

| Case | What it pins down |
|---|---|
| `behavior_focus_order_is_draw_order` | Tab visits button, switch, checkbox and radio in the order they were drawn, and wraps past the last |
| `behavior_focus_prev_reverses_order` | Shift+Tab from nothing lands on the last widget, steps back, and wraps the other way |
| `behavior_enter_activates_button` | Enter activates the focused button and no other |
| `behavior_enter_toggles_switch_checkbox_radio` | Enter toggles the focused switch and checkbox and selects the focused radio |
| `behavior_enter_without_focus_activates_nothing` | Enter with no focus changes nothing |
| `behavior_space_activates_like_enter` | Space (the character U+0020, as a port delivers it) activates the focused button, switch, checkbox and radio; another character, or Space with no focus, does nothing |
| `behavior_disabled_slider_ignores_pointer` | a disabled slider keeps its value under the drag that moves an enabled one |
| `behavior_disabled_textfield_ignores_typing` | a disabled text field takes no characters |
| `behavior_modal_traps_focus_and_keys` | with a dialog open, Enter and Tab reach nothing behind it |
| `behavior_escape_closes_topmost_dialog` | Escape closes an open dialog, choosing no button, and the widgets behind it work again; another key does not close it |
| `behavior_escape_closes_fullscreen_dialog` | Escape closes a full-screen dialog |
| `behavior_escape_closes_each_overlay` | Escape closes a menu, search view, date picker, time picker and a modal or standard bottom sheet, side sheet and navigation drawer, and consumes the key; another key does not; the modal is released once it has animated out |
| `behavior_escape_closes_only_the_topmost_overlay` | with a menu open over a dialog, the first Escape closes the menu and the second the dialog |
| `behavior_escape_leaves_a_standard_sheet_under_a_modal` | a standard sheet ignores Escape while a dialog is open over it, and takes the next one |
| `behavior_escape_goes_to_a_surface_drawn_before_a_new_modal` | a standard sheet drawn before a dialog that opens in the same frame takes the Escape and the dialog stays open; drawn after the dialog, the sheet is left alone and the dialog closes |
| `behavior_escape_ends_editing_before_closing_a_sheet` | Escape in a text field being edited ends the editing and is consumed; a second Escape closes a standard sheet drawn after it |
| `behavior_escape_without_dialog_does_nothing` | Escape with no dialog open changes neither a widget nor the focus |
| `behavior_range_slider_has_two_tab_stops` | Tab visits a range slider's low thumb, then its high thumb, then the next widget, and Shift+Tab walks back; each thumb keeps its identity across frames, and a disabled one is skipped |
| `behavior_arrow_keys_move_focused_range_thumb` | the arrow keys, Home and End move the focused thumb by a step, one committed change per key, and never past the other thumb; an unfocused or disabled range slider ignores them |
| `behavior_tab_reaches_slider_and_textfield` | Tab visits a slider and a text field in draw order with the other widgets, and skips a disabled slider |
| `behavior_arrow_keys_move_focused_slider` | the arrow keys, Home and End move the focused slider by a step, one committed change per key, and stop at the ends; an unfocused or disabled slider ignores them |
| `behavior_tab_starts_and_ends_text_editing` | Tab onto a text field starts editing it (Space types a space), Tab away ends it |
| `behavior_hidden_field_stops_editing` | a text field focused by name or Tab stops taking keys in the frame it is not drawn (`focused_edit` is cleared), and edits again when drawn, since the keyboard focus is its name |
| `behavior_closed_search_view_stops_editing` | a search view closed by Escape leaves no editing focus behind |
| `behavior_click_in_textfield_sets_the_tab_start` | a click into a text field makes it the focus, so Tab and Shift+Tab go on from it |
| `behavior_clear_focus_ends_text_editing` | `iui_clear_focus()` ends the editing of a text field focused by Tab |
| `behavior_slider_end_holds_on_an_uneven_step` | End on a slider whose range is not a whole number of steps goes to the last step, and the slider stays there when idle |
| `behavior_focus_moves_by_direction_in_grid` | `iui_focus_move()` goes to the neighbor in each direction of a 3 by 3 grid, from nothing to the first widget, and ignores an invalid direction |
| `behavior_focus_move_wraps_in_its_row_or_column` | past the edge of a grid focus wraps to the other end of the same row or column |
| `behavior_focus_moves_along_a_list` | `iui_focus_move()` steps down and up a list of buttons of unequal widths, and wraps at both ends |
| `behavior_focus_reveals_scrolled_out_widget` | a widget in a scroll region that focus moves to (by direction, or by Shift+Tab) is scrolled into view, and a region the user scrolled away is not pulled back |
| `behavior_focus_indicator_on_every_widget` | focusing a button, switch, checkbox or radio changes the pixels inside the widget's own bounds (its focus state layer), not only the ring around it |
| `behavior_high_contrast_ring_is_opt_in` | the built-in themes leave `focus_ring` at 0 and draw no such outline; with it set, a focused button, switch, checkbox, radio or text field gets an outline of that color, a few pixels wide, and nothing focused gets none |
| `behavior_high_contrast_ring_color_contrasts_surface` | `on_surface`, a candidate for `focus_ring`, has at least 3:1 contrast (WCAG non-text) against the surface and containers in the light and dark themes (not against a primary fill, which is why the field is the theme's to choose) |
| `behavior_focus_indicator_keeps_contrast` | the MD3 ring (primary) has 3:1 against the surface and the containers it is drawn on; `on_surface`, the outline candidate, has 3:1 against every container fill in both themes, and against a primary fill it does not (1.3:1 dark, 2.7:1 light) while `on_primary` does |

The bound for the indicator is 3:1 (WCAG 1.4.11) for each part against what it
lies on, not one color against every fill: the ring lies on the surface behind
the widget, the outline on the widget's own fill, and no single color of the
built-in themes has 3:1 on both a primary fill and a container. A primary-filled
widget (filled button, switch track on, slider) therefore relies on the outer
ring.

### What is not covered

These are gaps of the library, stated here so a test is not mistaken for a
promise:

- Other widgets (chips, list items, tabs, menu items and so on) are reached by
  the pointer only, or have their own handling, and no case above covers them.
- Escape closes the topmost modal overlay and a standard sheet or drawer with
  no modal open; a user modal (`IUI_OVERLAY_MODAL`) and a snackbar are left to
  the application. Several open standard surfaces all see the same key, and the
  first one drawn takes it. Escape in a text field being edited ends the
  editing and goes no further; begin overlays in their stacking
  order, the one above the others last, or a standard surface drawn before a
  modal that opened this frame takes the key first.
- Space activates a button, switch, checkbox or radio that has focus; it does
  not activate any other widget.
- Directional navigation goes by the centers of the widgets drawn in the same
  window; it knows nothing of rows or columns beyond that, so a layout whose
  widgets are not aligned can send focus somewhere unexpected. The focus table
  holds `IUI_MAX_FOCUSABLE_WIDGETS` entries, and a widget past it cannot be
  reached.
- A text field being edited and a focused slider use the arrow keys, so the
  application decides whether to send one to `iui_input()` or to
  `iui_focus_move()`, not both. Unscoped widgets are known by their position,
  which a scroll changes; a scroll region with several unnamed sliders can
  lose the focus on one (give them an `iui_push_id()` scope).
- The high-contrast outline is drawn for the button, switch, checkbox, radio,
  slider and text field. It is part of the theme: no scene of `tests/golden/`
  sets it, so the goldens pin the MD3 ring only.
