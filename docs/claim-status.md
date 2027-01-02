# Claim status

What the README says, what holds today, and the test that shows it.
`scripts/check-claim.sh` fails when a phrase listed in `scripts/claims.txt`
appears in the README without a row here.

| Claim phrase | True today | Target | Proof |
|--------------|------------|--------|-------|
| zero heap allocations | The library never calls `malloc`; the application supplies the buffer sized by `iui_min_memory_size()`. | Same. | No allocation call appears in `src/` (a grep, not a test). |
| pure immediate-mode | No widget objects or tree. Some widgets keep caller-owned state structs (sheets, carousel, menus), and the context keeps per-frame tables. | Same. | No test; follows from the API. |
| single-line vector font | Built-in stroke font, drawn through `iui_vector_t` path callbacks or the port rasterizer. | Same. | `tests/test-init.c` (vector-only init), `tests/test-clip.c` |
| MD3 type scale | `iui_text_styled()` changes text height per role (`CONFIG_FEATURE_TYPOGRAPHY`). No weights, no italics, no Roboto metrics. | Weights only if a font supports them. | No test checks the per-role height. |
| Roboto | Not claimed; the README states it. | none | none |
| four basic callbacks | `draw_box`, `draw_text`, `set_clip_rect`, `text_width`. The minimum is `draw_box` and `set_clip_rect` plus either the text pair or an `iui_vector_t`; `iui_init()` returns NULL otherwise. A supplied `iui_vector_t` needs all four path callbacks. The vector callbacks are otherwise optional. | Same. | `tests/test-init.c` |
| state layers | 8%/12%/12%/16%/38% constants are checked against values copied from the reference implementation. | Cover every component variant. | `tests/test-spec.c` |
| identical pixels | SDL2, WebAssembly and headless share one software rasterizer (`ports/port-sw.h`). Headless output is compared with committed golden images. A replay of scripted input compares the headless, SDL2 and RGB565 headless framebuffers before presentation (exact for SDL2, within the RGB565 tolerance for RGB565) and their action logs; the WebAssembly port is replayed under Node, through the unmodified browser glue, and the frame the glue presents is compared byte for byte with headless (ARGB8888, and RGB565 with `headless-rgb565`), logs identical; it runs when emcc and node are installed and CI requires it. The Cortex-M4 firmware draws one fixture frame, which `make check-mcu` compares pixel for pixel with the host render, and replays the same scripts in QEMU, its bands equal to `headless-rgb565` byte for byte (`make check-parity`; CI requires it). | Same. | `make check-visual`, `make check-parity` (`docs/replay.md`) |
| WebAssembly | `ports/wasm.c` and `assets/web/iui-wasm.js` exist. CI builds them with Emscripten (`make ci-wasm`, the `wasm` profile, warnings are errors) and runs under Node, with the glue unchanged, both the example (to measure its memory) and the replay scenes, whose frames `make check-parity` compares with headless; `make check-wasm-browser` (not part of `make check`: it needs Playwright and its Chromium, `docs/replay.md`; the `wasm-browser` CI job requires it) presents the replay scenes (ARGB8888 and RGB565) and the example in a headless Chromium. The link flags request 32 MiB initial memory with growth enabled. | Same. | `make check-wasm`, `make check-parity`, `make check-wasm-browser` |
| 32 MiB | `-sINITIAL_MEMORY=33554432` in `mk/sources.mk`. Measured with Emscripten 7.0.5 and held by a budget: the 800x600 example fits the 32 MiB up to device pixel ratio 4 (`docs/capacity.md`). | Measure in a browser. | `make check-wasm` |
| Cortex-M4 | `make check-mcu` builds `ports/mcu-m4/` (arm-none-eabi-gcc 15.3.1 `-Os`, Cortex-M4F, `configs/tiny_defconfig`) and runs it in QEMU `mps2-an386` (25 MHz SYSCLK): the settings fixture at 320x240, drawn in 20-row RGB565 bands from a command buffer with the 5x7 bitmap font. Measured with the Arm GNU Toolchain 15.3 (distro `arm-none-eabi-gcc` 13.2 in parentheses): 46,356 B flash (`.text`; 47,864 B), 88 B `.data`, 33,608 B `.bss`, 928 B peak stack (920 B), so 34,624 B (34,616 B) of 64 KiB RAM against the 60 KiB budget; context 4,920 B (budget 8 KiB); command storage 10,368 B provisioned (budget 12 KiB), 23 commands used. The frame equals the host render pixel for pixel. Instructions per frame, not cycles: 4.55 M (4.56 M), median and p95. With the vector font the same frame needs 3,844 commands (138 KB) and does not fit the cap; the font is the fix (`docs/mcu.md`). Not shown: a real board. | A real board run and cycle counts. | `make check-mcu` (`docs/mcu.md`) |
| 100KB | The full image (core modules of the tiny preset, rasterizer, command buffer, bitmap font, fixture, newlib-nano and libm) is 46,444 B of flash (47,952 B with the distro `arm-none-eabi-gcc` 13.2); the core and the fixture with a renderer that draws nothing are 37,048 B (38,532 B). Both under `-Os` with `--gc-sections`, for the fixture only: an application that calls more widgets links more. The README claims no figure. | A size per widget set. | `make size`, budget in `tests/size-budget.txt` |
| carousel | Implemented in `src/container.c`; the Extras tab of the components demo shows it. | Same. | `tests/test-examples.c`, `tests/test-scroll.c`, `tests/test-spec.c` |
| side sheet | Implemented in `src/navigation.c`; the Extras tab of the components demo opens one. | Same. | `tests/test-examples.c`, `tests/test-modal.c`, `tests/test-navigation.c`, `tests/test-spec.c` |

## Ink bounds

`iui_ink_bounds_get()` reports where this frame drew. It is not a safe blit
region: pixels drawn by earlier frames and not covered now (a closed dialog, a
shorter list) stay stale on a display that is flushed by these bounds, and a
display with two pages also needs the previous frame's bounds. `bench-raster`
simulates a one- and a two-page display and counts stale pixels per flush
policy (`tests/bench-README.md`); it gates only that a full copy and the union
of this frame's and the two previous frames' bounds on two pages match a full
redraw. The bytes are modeled, not a timed transport.
