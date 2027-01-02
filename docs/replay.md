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
| `sdl2-rgb565` | as `sdl2`, with `IUI_PORT_SURFACE_FORMAT` set to RGB565 (the port uploads an RGB565 texture) | bytes equal to `headless-rgb565` (no tolerance) | as `sdl2` |
| `headless-rgb565` | as headless, into an RGB565 framebuffer | within the RGB565 tolerance of the visual suite (`RGB565_TOLERANCE` in `scripts/headless-test.py`) with at most 0.1% of the pixels outside it | runs |
| `wasm` (ARGB8888) | DOM events on the page of `tests/wasm-dom.js`, handled by `assets/web/iui-wasm.js` and the exported functions of `ports/wasm.c`; the bytes read are what the glue presented (`ImageData`) | bytes equal | runs when emcc and node are installed |
| `wasm-rgb565` | as `wasm`, with `IUI_PORT_SURFACE_FORMAT` set to RGB565 | bytes equal to `headless-rgb565` (one rounding, so no tolerance) | as `wasm` |
| `m4` (RGB565) | the Cortex-M4 firmware in QEMU (`ports/mcu-m4/replay.c`, `docs/mcu.md`): the script packed by `replay pack`, read through semihosting and queued with the helpers of `ports/port.h`; the bytes are what the firmware's bands held, written to a host file | bytes equal to `headless-rgb565` (no tolerance) | runs when `qemu-system-arm` and `arm-none-eabi-gcc` are installed |

The action logs must be identical for every port. Browser presentation is not
part of this comparison; `make check-wasm-browser` does it (below).

## Browser

`make check-wasm-browser` runs the same scripts on the WebAssembly port in a
headless Chromium, driven by Playwright (`tests/wasm-browser.js`). The page is
the glue `assets/web/iui-wasm.js` unchanged and a replay program built for the
web (`tests/wasm-browser-page.js`); the events are real DOM events dispatched on
the page, and the frame read after each step is `getImageData` of the canvas,
so the whole presentation path is compared. The frames must equal the headless
frames byte for byte and the logs must be identical, with no tolerance: the
framebuffer is opaque, the canvas has the default sRGB color space, and at
device pixel ratio 1 it has one pixel per framebuffer pixel, so `putImageData`
and `getImageData` return the bytes they were given. (A translucent framebuffer
would come back premultiplied and rounded; the port never presents one.) The
replay program is built for both surface formats, ARGB8888 and RGB565, and the
browser runs both: the RGB565 canvas must equal `headless-rgb565` byte for byte,
as the Node run does.

The same run loads the example page (`assets/web/index.html`) and changes the
device pixel ratio under it, 1, 2, 3, 4, 2, 1, as a zoom or a move to another
display does. At each ratio the canvas must have the physical size with its CSS
size unchanged, must show after every frame the bytes of the framebuffer the
module handed over (converted again in the test, not with the glue's code), and
the WebAssembly memory must stay at its initial size. The example is animated, so
it is compared with its own framebuffer and not with headless.

Playwright is not a dependency of the repository and nothing is downloaded by
`make`. Install it where the check looks:

```
npm install --prefix .build/browser-tools playwright
.build/browser-tools/node_modules/.bin/playwright install chromium
make check-wasm-browser
```

`IUI_BROWSER_TOOLS` names another directory that holds `node_modules/playwright`.
Without emcc, node, Playwright or its Chromium the goal prints why and succeeds;
`make check-wasm-browser BROWSER_REQUIRE=1` makes that a failure.

`PARITY_REQUIRE` makes a port that cannot run a failure: `sdl2` (both
formats), `wasm` (both formats) and `m4`. CI requires `m4` in its Cortex-M4 job.

## Cortex-M4

The firmware replays all four scripts, and every one of them is compared. The
scene is 320x360, more than the 320x240 frame of the settings fixture
(`docs/mcu.md`), but the firmware never holds a frame: it draws 18 bands of 20
rows into a 12.8 KB buffer, so the height of the scene does not limit it. No
script is left out.

The firmware has no event source of its own, so the script reaches it as data:
`replay pack SCRIPT DIR` parses the script with the same parser as every port
and writes `DIR/script.bin` (the format is in `tests/replay-wire.h`; a `text`
line becomes one code point per event, as the ports queue it). QEMU runs with
that directory as its working directory, and the firmware reads `script.bin`
and writes `frames.rgba`, `actions.log` and `insns.log` there through
semihosting. Its events go through the same queue helpers as the headless
adapter, and the frame time is the script's.

The frames equal `headless-rgb565` exactly, and the logs equal headless. A
run also fails when the firmware exits with an error, drops an event, overflows
a fixed table or the context reports a status other than OK, or static RAM plus
peak stack go over 60 KiB (`MCU_BUDGET_MEMORY`).

`insns.log` holds the instructions each frame took, for the UI and the
rasterizer (the writes of the capture and the formatting of the log line are not
counted). The count is QEMU's
`-icount shift=0` virtual time, 40 instructions per SysTick tick, so it is a
multiple of 40 and is not a cycle count. `make check-parity` prints the median,
the 95th percentile and the maximum per script. Measured with the distro
`arm-none-eabi-gcc` 13.2 (the Arm GNU Toolchain 15.3 in parentheses), in
millions of instructions:

| Script | Frames | Median | p95 | Max |
|--------|--------|--------|-----|-----|
| `clicks` | 20 | 7.30 (7.80) | 8.57 (9.06) | 8.57 (9.06) |
| `modal` | 28 | 9.94 (10.50) | 10.79 (11.38) | 10.79 (11.38) |
| `scroll` | 18 | 8.64 (9.14) | 8.86 (9.38) | 8.86 (9.38) |
| `text` | 31 | 8.00 (8.52) | 8.13 (8.64) | 8.13 (8.65) |

A frame costs more than the settings fixture (4.56 million) because it runs
the scene once per band. `docs/mcu.md` says how.

## Script format

One event per line; `#` starts a comment; blank lines are ignored. Pointer
coordinates are integers in the scene's 320x360 logical pixels, because SDL
reports integer positions. A move can name a widget instead of a position, so a
script keeps working when the layout changes (below).

| Line | Event |
|------|-------|
| `move X Y` | move the pointer |
| `move @NAME DX DY` | move the pointer to the top left corner of the row the scene laid widget NAME out in during the last frame, rounded to a whole pixel, plus DX and DY |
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

## Targets

A coordinate in a script goes stale when the layout moves: the checkbox row
grew by 21 px once, and every click below it missed until the scripts were
shifted by hand. `move @NAME DX DY` takes the position from the scene instead.
The scene records, for each name below, the rectangle of the row it laid the
widget out in (the window, for `modal`), and the move resolves it against the
frame that ran last. The offsets are from the rectangle's corner; a widget
narrower than its row (a button, the switch) is aimed at with an offset from the
left edge (`move @save 25 13` is over the button's label).

| Name | Widget |
|------|--------|
| `save`, `open` | the buttons `Save` and `Open` |
| `agree`, `wifi` | the checkbox and the switch |
| `slider`, `field` | the slider and the text field |
| `list` | the scroll area (its row is one item tall; the area runs below it) |
| `modal`, `no`, `yes` | the modal's window and its buttons, only while it is open |

A target is recorded by a frame, so a script runs one `step` before its first
`move @NAME`. A name the last frame did not draw (`yes` with the modal closed)
fails the run with "a target was not drawn in the last frame"; an unknown name
is a parse error. The move is resolved where the event is sent, by the harness
for the host ports and by the firmware for the Cortex-M4, and it travels in a
packed script as a `MOVE_TO` record (`tests/replay-wire.h`), so every port aims
at the same pixel.

`tests/test-replay.c` moves the scene's windows by a whole number of pixels and
pushes the widgets below `Open` down a row (`replay_scene_shift()`), runs every
script, and requires the log to equal the unshifted one. A new script is
covered by listing it there. Positions the scene does not name stay absolute; use
one only for a place that is meant to be empty.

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
outside printable ASCII as `\xNN`, scroll offset, modal open, and the keyboard
focus as the order in which widgets first had it: 0 for none, 1 for the first
widget that was focused, and so on; the results around it tell which widget it
was, because the widget identity itself mixes in its position and would change
with the layout) and running counts. Floats print with three decimals. The line is built once
per frame, after the last pass, by the library's formatter, not by `printf`.
`tests/replay/NAME.log` holds the expected log of `NAME.rpl`; `make
check-parity` fails when the headless log differs from it.

## Output

`replay <adapter> <script> <out-dir>` (built by `scripts/check-parity.py`)
writes `frames.rgba`, the RGBA bytes of every frame in order with no header, and
`actions.log`. Exit status 0 is a pass, 1 a failure and 2 a port that cannot
open here.

## Adding a script

Put a `.rpl` file in `tests/replay/`; `check-parity` picks it up. Its expected
action log goes next to it as `NAME.log`. Render the script once with `--keep`:
read positions off a converted frame, and check the log the run kept
(`out/NAME/headless/actions.log`) by hand before copying it. Aim at
widgets by name (`move @save 25 13`), and at coordinates from the scene's
picture only where no widget is meant. A port's translation of
an event should be covered by a script line that reaches it: quick clicks, a drag
released outside, the wheel, UTF-8 and modal focus are in the current scripts.

`replay pack` and the M4 comparison need no new script: the packer reads the
same `.rpl` files.

`tests/test-replay.c` runs the parser and the scene on the headless port as
part of `make check-unit`, so the scripts' assumptions (which frame reports
which result) are checked without a second port.
