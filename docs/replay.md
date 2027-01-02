# Replay and parity

A replay feeds one scripted input stream through a port's own event path, draws
a fixed scene with a fixed time step, and records what each frame drew and what
each widget reported. Ports that share the rasterizer must record the same
bytes (RGB565 within a tolerance) and the same log. `make check-parity` runs
every script on every port available and compares them.

```
make check-parity                       # ports that can run here
make check-parity PARITY_REQUIRE="sdl2 wasm"   # a missing port is a failure
python3 scripts/check-parity.py --keep /tmp/parity --wasm-dir .build/wasm    # keep frames and logs
```

## Ports

| Port | Event path | Compared with headless | Status |
|------|------------|------------------------|--------|
| `headless` (ARGB8888) | `iui_headless_inject_input()`, the frame's input queued with the helpers of `ports/port.h` | reference | runs |
| `sdl2` | SDL events pushed to the queue `ports/sdl2.c` polls (dummy video driver unless `SDL_VIDEODRIVER` is set); the bytes read are the port's own framebuffer, the ones it uploads | bytes equal | runs when SDL2 is installed |
| `headless-rgb565` | as headless, into an RGB565 framebuffer | within the RGB565 tolerance of the visual suite (`RGB565_TOLERANCE` in `scripts/headless-test.py`) with at most 0.1% of the pixels outside it | runs; the Cortex-M4 firmware (`docs/mcu.md`) is not replayed, it draws one fixture frame |
| `wasm` (ARGB8888) | DOM events on the page of `tests/wasm-dom.js`, handled by `assets/web/iui-wasm.js` and the exported functions of `ports/wasm.c`; the bytes read are what the glue presented (`ImageData`) | bytes equal | runs when emcc and node are installed |
| `wasm-rgb565` | as `wasm`, with `IUI_PORT_SURFACE_FORMAT` set to RGB565 | bytes equal to `headless-rgb565` (one rounding, so no tolerance) | as `wasm` |

The action logs must be identical for every port. Browser presentation is not
part of this comparison.

## Script format

One event per line; `#` starts a comment; blank lines are ignored. Pointer
coordinates are integers in the scene's 320x360 logical pixels, because SDL
reports integer positions.

| Line | Event |
|------|-------|
| `move X Y` | move the pointer |
| `press [left\|right\|middle]` | press a button at the pointer (default left) |
| `release [left\|right\|middle]` | release a button at the pointer |
| `key NAME [ctrl] [shift] [alt]` | a key: `backspace tab enter escape delete left right up down home end` |
| `char CODEPOINT` | one typed code point: `U+00E9`, `0xE9` or decimal |
| `text STRING` | typed UTF-8 (1 to 63 bytes, no controls, no `#`); one text event |
| `wheel DX DY` | wheel steps of `IUI_PORT_WHEEL_STEP` units, as the port reports them to the library: a negative `DY` is a wheel turned down and scrolls a list toward its end; the sign is the one `iui.h` documents for `IUI_INPUT_SCROLL` |
| `step [MS]` | run one frame of MS milliseconds (default 16) |

Events take effect in the next frame, which is the next `step`. A script ends
with a `step`. The frame time is the script's: the replay passes it to the
library and ignores the delta time a port reports.

Several `key`, `char` and `text` events before one `step` are handed out one per
frame, in order, as every port does (`iui_port_key_queue`), so a script leaves
enough `step` lines for them. A left press that follows typed input waits until
the input has landed. A port's queue holds `IUI_PORT_KEY_QUEUE_SIZE` entries; an
event it drops fails the run.

## Scene

`tests/replay-scene.c` draws one pinned window at a fractional position
(3.5, 2.25) with a button `Save`, a button `Open` that opens a modal, a
checkbox, a switch, a slider, a text field (initial text `Hi`), a translucent
drawing under a fractional clip, and a scroll area of 24 list items. The modal
has `No` and `Yes` buttons, takes focus and blocks the window behind it, and a
click outside it dismisses it.

Each frame writes one line to the action log: the frame number, then the result
each widget returned that frame (`save`, `open`, `chk`, `wifi`, `changed`,
`submitted`, `ok`, `no`), the state it keeps (slider value, text with bytes
outside printable ASCII as `\xNN`, scroll offset, modal open, focused widget id)
and running counts. Floats print with three decimals.

## Output

`replay <adapter> <script> <out-dir>` (built by `scripts/check-parity.py`)
writes `frames.rgba`, the RGBA bytes of every frame in order with no header, and
`actions.log`. Exit status 0 is a pass, 1 a failure and 2 a port that cannot
open here.

## Adding a script

Put a `.rpl` file in `tests/replay/`; `check-parity` picks it up. Aim at
coordinates from the scene's picture: render the script once with `--keep`,
convert a frame to an image, and read positions off it. A port's translation of
an event should be covered by a script line that reaches it: quick clicks, a drag
released outside, the wheel, UTF-8 and modal focus are in the current scripts.

`tests/test-replay.c` runs the parser and the scene on the headless port as
part of `make check-unit`, so the scripts' assumptions (which frame reports
which result) are checked without a second port.
