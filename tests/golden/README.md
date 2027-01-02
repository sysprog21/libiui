# Golden images

Reference screenshots for the visual regression gate (`make check-visual`).
Each is a 400x300 RGBA capture of the headless software rasterizer, taken
from the last frame rendered before the 10-frame limit, in the default (light)
theme, inside a 380x280 window titled "Test". The scenes are defined in
`scripts/headless-test.py`.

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

## Gate

The gate is exact: every channel of every pixel must equal the golden, and
the dimensions must match. Any rendering change, intended or not, fails it.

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
