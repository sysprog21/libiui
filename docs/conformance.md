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
| `behavior_disabled_slider_ignores_pointer` | a disabled slider keeps its value under the drag that moves an enabled one |
| `behavior_disabled_textfield_ignores_typing` | a disabled text field takes no characters |
| `behavior_modal_traps_focus_and_keys` | with a dialog open, Enter and Tab reach nothing behind it |
| `behavior_escape_is_left_to_the_application` | Escape does not close a dialog; the application closes it with `iui_overlay_close()` and the widgets behind it work again |
| `behavior_focus_indicator_on_every_widget` | focusing a button, switch, checkbox or radio changes the pixels inside the widget's own bounds (its focus state layer), not only the ring around it |

### What is not covered

These are gaps of the library, stated here so a test is not mistaken for a
promise:

- Only Enter activates a focused widget; Space does not.
- Sliders, range sliders and text fields take the pointer, not Tab: they have no
  slot in the focus order, so the keyboard cannot reach them (a text field
  clicked with the pointer shows its own focus border).
- Escape is never handled by the library (see the focus notes in `iui.h`).
- Focus moves along the order the widgets were drawn; there is no directional
  (D-pad) navigation.
- The focus ring has the MD3 width and color only; there is no high-contrast
  variant.
