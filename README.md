# libiui

A complete [Material Design 3](https://m3.material.io/) (MD3) implementation in pure C.
Around 16K lines of C. No dependencies beyond libc, not even for fonts.

Until now, Material Design 3 existed only within the walled gardens of Android (Jetpack Compose),
iOS (via Flutter), and web browsers—platforms where megabytes of runtime overhead are acceptable.
Microcontrollers, real-time systems, and resource-constrained environments had no path to modern UI design.

libiui opens that path.
The library has no platform dependencies beyond libc, so it targets small microcontrollers,
builds to WebAssembly for browser deployment, and can sit behind a game engine's renderer.
A Cortex-M4 reference firmware, run in QEMU, draws a 320x240 settings screen in 34.6 KB of RAM and 46.4 KB of flash; see [docs/mcu.md](docs/mcu.md) and [docs/claim-status.md](docs/claim-status.md).
The bundled ports (SDL2, WebAssembly, headless) share one software rasterizer; the same logical layout gives the same pixels only at the same physical size and display scale.

What makes this possible: zero heap allocations (the application provides a fixed buffer),
no widget trees or retained state (pure immediate-mode), native vector graphics (lines, circles, arcs),
a built-in single-line vector font (no FreeType, no external font files),
and a small renderer interface (the library never touches graphics APIs; see [Renderer contract](#renderer-contract)).
The result is predictable memory usage, deterministic performance, and trivial porting.

## MD3 Dimensions and Tokens, with Configurable Features
libiui implements a large subset of Material Design 3 (see [Components](#components)).
The dimensions, color tokens, state layer opacities,
and motion curves it uses follow the guidelines published at [m3.material.io](https://m3.material.io/).
The unit and headless test suites check the values they cover against constants taken from [material-components-android](https://github.com/material-components/material-components-android);
the suites do not cover every MD3 component or variant (for example, there is no selectable font weight).

For embedded systems where every byte counts, libiui uses [Kconfig](https://github.com/sysprog21/Kconfiglib) to let you include only what you need.
Disable widget modules you do not use, or features such as the easing API, accessibility helpers, or elevation shadows, to shrink the footprint.
Enable them when targeting desktop or web where resources are plentiful.
The same codebase scales from a microcontroller to a full-featured desktop application.

| MD3 Aspect | Specification | Configurable |
|------------|---------------|--------------|
| Color system | 32 semantic tokens, light/dark themes | Always included |
| Typography | MD3 type scale (`iui_text_styled()` roles) | `CONFIG_FEATURE_TYPOGRAPHY` |
| Font | Built-in single-line vector font; follows the MD3 type scale sizes only (see [Fonts](#fonts)) | Always included |
| Motion | Duration tokens | Always included |
| Easing | 7 MD3 easing curves (`iui_ease`, `iui_motion_progress`) | `CONFIG_FEATURE_ANIMATION` |
| Elevation | Levels 0-5, dual shadows | `CONFIG_FEATURE_SHADOWS` |
| State layers | 8%/12%/12%/16%/38% opacity | Always included |
| Dimensions | Button 40dp, FAB 56dp, Chip 32dp, 48dp touch targets | Always included |
| Accessibility | WCAG 2.1 contrast ratios, screen reader hints | `CONFIG_FEATURE_ACCESSIBILITY` |
| Keyboard focus | Tab/Shift-Tab traversal, focus ring | `CONFIG_FEATURE_FOCUS` |
| Vector graphics | Lines, circles, arcs for custom drawing | Always included |

## Use Cases
Embedded systems: Runs on microcontrollers with limited RAM.
The application controls all memory through a user-provided buffer.
Kconfig lets you disable widget modules and features like easing, accessibility, or shadows to fit tighter constraints.

Game engine integration: The callback-based renderer slots directly into existing rendering pipelines.
No OpenGL, Vulkan, or DirectX assumptions.
You provide a few callbacks (see [Renderer contract](#renderer-contract)); the library handles the rest.

Lightweight desktop tools: Modern Material Design aesthetics without Qt, GTK, or Electron overhead.
Code size depends on the compiler, flags and configuration; no size has been measured or committed yet, so no figure is claimed.

Kiosk and industrial HMI: Deterministic memory usage and minimal footprint suit resource-constrained deployments.
The immediate-mode architecture guarantees consistent frame times.

## Platform Support
libiui has no platform dependencies beyond libc; only the ports listed below (plus a headless port for tests) are built in this repository.
The callback-based renderer abstracts away platform specifics:

| Platform | Backend | Description |
|----------|---------|-------------|
| Desktop (Linux/macOS/Windows) | SDL2 | Window, input and pixel presentation; pixels come from the shared software rasterizer in `ports/port-sw.h` |
| Web browsers | WebAssembly | Compile with Emscripten; the same rasterizer fills a framebuffer that the page presents on a Canvas. The build requests 32 MiB of initial linear memory (`-sINITIAL_MEMORY=33554432`) and allows growth |
| Embedded | Custom | Implement the renderer callbacks for your display driver |
| Game engines | Native | Slot into existing OpenGL/Vulkan/DirectX pipelines |

The same library drives the desktop and browser ports; the embedded row is a porting target, not a shipped port.

## Design
Immediate-mode architecture: call `iui_button()`, get a boolean, done.
No widget objects, no tree traversal, no state synchronization.
The widget exists only for the duration of the function call.

MD3 values, not "inspired by" numbers.
Button height 40dp, touch targets 48dp, state layers at 8%/12%/12%/16%/38%.
The test suite checks these values against constants taken from the specification.

## Quick Start
```shell
make                 # Build library and demo into .build/default
make check           # Run unit and headless tests
.build/default/libiui_example   # Interactive demo
make install PREFIX=/usr/local   # libiui.a, headers and libiui.pc (DESTDIR honored)
make install VERSION=1.2.3       # set the Version of libiui.pc yourself
```

The `Version` of `libiui.pc` is what `git describe` says (`scripts/git-version.sh`):
the newest tag that starts `v` and a digit, without the `v` (`v1.2` is `1.2`), with `-<n>-g<hash>` after it when
commits follow the tag. A tree with no such tag says `0.0.0-g<hash>`, and `-dirty`
is appended when tracked files have changes. A tree outside git (a source archive)
says `0.0.0-unknown`. `VERSION=` on the command line replaces all of these.

## Configuration
libiui uses [Kconfig](https://github.com/sysprog21/Kconfiglib) for build-time feature selection.
This allows embedded developers to include only the features they need, reducing code size and memory usage.

```shell
make defconfig       # SDL2 backend, all features enabled
make config          # Interactive configuration menu
```

Presets are ready-made configurations in `configs/`; `make <name>_defconfig`
writes one to `.config`, and a preset that needs something the machine lacks
(SDL2, emcc) is refused with the symbol named:

| Preset | Purpose |
|--------|---------|
| `desktop` | SDL2 with roomy capacities |
| `headless` | Memory-only rendering, no display library |
| `tiny` | Microcontroller capacities, no printf |
| `core` | Every module, no printf, no demo: for a host with its own renderer |
| `wasm` | WebAssembly build (needs emcc) |
| `no_animation`, `no_shadows` | Headless with one feature off |

`make defconfig` chooses for the machine: `wasm` when `CC` is emcc, else the
SDL2 default when SDL2 is installed, else `headless`.

Available configuration options:

| Option | Description |
|--------|-------------|
| `CONFIG_PORT_SDL2` | SDL2 backend for desktop platforms |
| `CONFIG_PORT_HEADLESS` | Headless backend for CI and testing |
| `CONFIG_PORT_WASM` | WebAssembly backend via Emscripten |
| `CONFIG_FEATURE_ACCESSIBILITY` | WCAG contrast checking, screen reader hints |
| `CONFIG_MODULE_*` | Widget modules (basic, input, container, list, navigation, overlay, selection, picker, search, action) |
| `CONFIG_FEATURE_ANIMATION` | Public MD3 easing API |
| `CONFIG_FEATURE_SHADOWS` | Elevation shadows (disabled: flat surfaces) |
| `CONFIG_FEATURE_TYPOGRAPHY` | MD3 type scale (disabled: `iui_text_styled()` draws every role at the default text size) |
| `CONFIG_FEATURE_FOCUS` | Keyboard focus traversal and focus ring |
| `CONFIG_FEATURE_DYNAMIC_COLOR` | `iui_theme_from_seed()`: a theme from one seed color (off by default; [docs/dynamic-color.md](docs/dynamic-color.md)) |

A minimal embedded configuration disables optional features, yielding a smaller binary that still provides full MD3-compliant widgets.
Use `make config` to customize for your target platform.

## Build goals and CI

`make help` prints every goal, profile and preset with one line of text. The
common ones:

```shell
make help                  # goals, profiles and presets
make O=/tmp/out all        # build in another directory
make V=1 all               # show the compiler command lines
make PROFILE=asan check    # run a goal on another profile
make PROFILE=tiny all      # the library and example with the tiny preset's capacities
```

Each profile builds in its own tree under `O` (default `.build`). Build speed
and warnings:

- `ccache` is used in front of the compiler when it is installed; `NO_CCACHE=1`
  turns it off. It is not used with Emscripten or under `scan-build`.
- Compiles use `-ffunction-sections -fdata-sections` and links `--gc-sections`
  (`-dead_strip` on macOS), except in the benchmark profile and with
  Emscripten, which removes dead code itself.
- The warning set is the single `WARN_FLAGS` in `mk/toolchain.mk`. With `CI=1`
  (or any value but `0` and `false`) warnings are errors, as in CI, Emscripten
  included.
- `scripts/build-time.sh` prints cold, no-op, one-file and header-touch build
  times of the test profile.

Each CI job is one goal, so a developer runs what CI runs: `make ci-format`,
`ci-test`, `ci-headless`, `ci-sanitize`, `ci-modules`, `ci-demos`,
`ci-preset PRESET=tiny`, `ci-build-time`, `ci-scan-build`,
`ci-scan-build-alpha`, `ci-wasm`, `ci-mcu` and `ci-fuzz`. `make wasm-install`
builds the WebAssembly example in its own profile (`wasm`, needs emcc) into
`assets/web`. A step that needs a tool the
machine lacks (emcc, the Arm toolchain, QEMU, clang) is skipped with a message
on a developer machine and fails in CI.

Contributors format with `clang-format`, `black` 26.x, `shfmt` and
[commentflow](https://github.com/sysprog21/commentflow). `make indent` runs commentflow,
`clang-format` and `black` (not `shfmt`),
`make check-comments` verifies comment reflow, and `make install-hooks` links a
pre-commit hook that checks staged files. CONTRIBUTING.md has the details.

## Combining Layout and Components
libiui combines flexible layout with MD3 components in a single immediate-mode API:

```c
#include <stdlib.h>
#include "iui.h"

/* During application initialization */
size_t size = iui_min_memory_size();
void *buffer = malloc(size);
iui_config_t cfg = {
    .buffer = buffer,
    .buffer_size = size,
    .renderer = renderer,
    .font_height = 16.0f,
};
iui_context *ctx = iui_init(&cfg);

void frame(float dt)
{
    iui_begin_frame(ctx, dt);
    if (iui_begin_window(ctx, "Settings", 100, 100, 400, 300, 0)) {
        const iui_sizing_t sizes[] = {
            {.type = IUI_SIZE_FIXED, .value = 120.f},
            {.type = IUI_SIZE_GROW, .value = 1.f},
        };
        iui_layout_begin(ctx, &(iui_layout_opts_t) {
            .child_count = 2,
            .sizes = sizes,
            .gap = 8.f,
        });

        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.label = "General", .alignment = IUI_ALIGN_LEFT});
        iui_layout_next(ctx, NULL);
        static iui_checkbox_state_t enabled = IUI_CHECKBOX_CHECKED;
        iui_checkbox(ctx, "Enable feature", &enabled);

        static float volume = 50.f;
        iui_slider(ctx, &volume, 0.f, 100.f, 1.f,
                   &(iui_slider_options) {.start_text = "Volume"});

        iui_layout_end(ctx);
        iui_end_window(ctx);
    }
    iui_end_frame(ctx);
}
```

This pattern enables responsive layouts with proper component spacing and alignment.

## Components

| Category   | Components |
|------------|------------|
| Basic      | Button, Slider, Divider, Segmented |
| Input      | TextField, Checkbox, Radio, Switch, Dropdown |
| Selection  | Chip (assist/filter/input/suggestion) |
| Container  | Card, Scroll, Bottom sheet |
| List       | One/two/three-line items |
| Navigation | Top app bar, Tabs, Navigation rail/bar/drawer |
| Action     | FAB, Icon buttons |
| Feedback   | Progress, Snackbar, Tooltip, Badge, Banner |
| Overlay    | Menu, Dialog, Date/Time picker |
| Data       | Data table with sortable columns |

The library also provides a carousel, a side sheet, a bottom app bar, a search bar and a search view; the demo application shows the carousel and the side sheet in the Extras tab of its components window.
MD3 components not named here are not implemented.

The [examples/](examples/) directory holds the demo application, one file per demo; see [docs/adding-a-demo.md](docs/adding-a-demo.md) to add one.

## Renderer contract
`iui_renderer_t` has four basic callbacks: `draw_box`, `draw_text`, `set_clip_rect` and `text_width`.
`iui_init()` requires `draw_box` and `set_clip_rect`, plus either the complete `draw_text` and `text_width` pair
or an `iui_vector_t` in `iui_config_t`; it returns NULL otherwise.
A supplied `iui_vector_t` must set all four path callbacks (`path_move`, `path_line`, `path_curve`, `path_stroke`),
even when the text pair is also present.
`path_fill` is optional: a port that sets it fills the path built by the others (`ports/port-sw.h` does).
`draw_line`, `draw_circle` and `draw_arc` are optional; without them the vector primitives return false
(see `iui_has_vector_primitives()`) and icons fall back to simpler shapes.

## Fonts
The built-in vector font is a single-line stroke font.
Styled text follows only the MD3 type scale: with `CONFIG_FEATURE_TYPOGRAPHY`, each role changes the text height.
There are no selectable weights or italics, and Roboto metrics are not claimed.
Applications that need real typography provide `draw_text` and `text_width` backed by their own font.

## Layout

```c
/* Single column */
iui_button(ctx, &(iui_button_options) {.label = "First", .alignment = IUI_ALIGN_LEFT});
iui_button(ctx, &(iui_button_options) {.label = "Second", .alignment = IUI_ALIGN_LEFT});

/* Box: one grow share, a fixed 100px slot, two grow shares */
const iui_sizing_t sizes[] = {IUI_GROW(1), IUI_FIXED(100), IUI_GROW(2)};
iui_layout_begin(ctx, &(iui_layout_opts_t) {
    .direction = IUI_DIR_ROW, .child_count = 3, .sizes = sizes, .gap = 4,
});
iui_layout_next(ctx, NULL); iui_button(ctx, &(iui_button_options) {.label = "1/3", .alignment = IUI_ALIGN_LEFT});
iui_layout_next(ctx, NULL); iui_button(ctx, &(iui_button_options) {.label = "100px", .alignment = IUI_ALIGN_LEFT});
iui_layout_next(ctx, NULL); iui_button(ctx, &(iui_button_options) {.label = "2/3", .alignment = IUI_ALIGN_LEFT});
iui_layout_end(ctx);

/* Grid: 4 cols, 60x40 cells, 4px gap */
iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID, .cols = 4, .cell_w = 60, .cell_h = 40, .pad = 4});
for (int i = 0; i < 12; i++) {
    iui_button(ctx, &(iui_button_options) {.label = labels[i], .alignment = IUI_ALIGN_CENTER});
    iui_layout_next(ctx, NULL);
}
iui_layout_end(ctx);
```

## Vector Graphics
libiui provides primitives for custom drawing.
They forward to the renderer's optional `draw_line`, `draw_circle`, and `draw_arc` callbacks
and return false when the renderer does not provide one (see `iui_has_vector_primitives()`).

```c
/* Line from (x0,y0) to (x1,y1), 2px wide */
iui_draw_line(ctx, x0, y0, x1, y1, 2.f, color);

/* Circle at (cx,cy): fill color, stroke color (0 = none), stroke width */
iui_draw_circle(ctx, cx, cy, r, fill, stroke, 1.5f);

/* Arc around (cx,cy) from start to end angle in radians, 4px wide */
iui_draw_arc(ctx, cx, cy, r, start_angle, end_angle, 4.f, color);
```

These primitives enable custom icons, charts, gauges, and decorative elements while maintaining the immediate-mode philosophy.

## Colors and Alpha

Colors are `uint32_t` in `0xAARRGGBB` with straight (non-premultiplied) alpha:
`0x80ff0000` is red at half opacity. A renderer composites source-over, and the
destination need not be opaque: half-transparent red over transparent black is
`0x80ff0000`, not a darker red. The software port (`ports/port-sw.h`) keeps a
fast path for opaque destinations and blends translucent ones with the
destination alpha; see the comment on `iui_blend_pixel()`.

## Input

```c
iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y});
iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                               .pressed = pressed_mask,
                               .released = released_mask});
iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = keycode});
iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = codepoint});
```

## API reference

[docs/api-map.md](docs/api-map.md) lists every public function with a minimal,
tested example and the canonical frame skeleton. [docs/embedding.md](docs/embedding.md)
is the host contract: buffer ownership, call order, callbacks, threads, key
delivery and partial flushes. [docs/config.md](docs/config.md) is the generated
reference of every build option and preset, and
[docs/customization.md](docs/customization.md) covers colors, type, shape and
motion with tested recipes. [docs/md3-coverage.md](docs/md3-coverage.md) lists
which Material 3 components and variants exist and which do not.

## Testing

```shell
make check                # C unit tests and headless UI tests
make check-unit           # C unit tests only
make check-unit-rgb565    # C unit tests on an RGB565 headless framebuffer
make check-headless       # Headless UI and MD3 compliance tests only
make check-api            # Public function count within tests/api-budget.txt
make check-docs           # generated docs are current, every public function and token is documented
make check-md3            # docs/md3-coverage.md agrees with the header, spec, goldens and tests
```

To run the tests under AddressSanitizer and UBSan, run
`make PROFILE=asan check`.
Each profile (`default`, `tiny`, `test`, `bench`, `asan`, `fuzz`) builds in its own tree,
`.build/<profile>`, with its own generated `iui_config.h`. The test profiles use
an all-modules configuration (`configs/test_defconfig`) and never read or modify
`.config`; `make check bench` builds both without one affecting the other.

`make fuzz` runs the libFuzzer harnesses of `tests/fuzz` (rasterizer, text
editing, frame API) for `FUZZ_TIME` seconds each, 10 by default, under
AddressSanitizer and UBSan; it needs clang with libFuzzer and is not part of
`make check`. Each harness starts from an empty corpus
and keeps what it finds under `.build/fuzz`; no seeds are checked in. A crash input is saved in
`.build/fuzz/crash`: fix the bug and add a named regression test; do not commit
the input.

```shell
make bench                # rendering benchmarks (see tests/bench-README.md)
```

```shell
python3 scripts/headless-test.py --list   # List headless tests
python3 scripts/headless-test.py -t button -s   # Run one test, save a PNG
```

## Conformance
[docs/conformance.md](docs/conformance.md) names the three layers (spec, pixel, behavioral), where each lives and the command that runs it.

## Claim status
[docs/claim-status.md](docs/claim-status.md) lists the main claims made here, what holds today and which test (if any) proves it.
`scripts/check-claim.sh` fails if a phrase from `scripts/claims.txt` appears in this README but not in that file; it does not check that the row is accurate.

## License
libiui is available under a permissive MIT-style license.
Use of this source code is governed by a MIT license that can be found in the [LICENSE](LICENSE) file.
