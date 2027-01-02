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
| identical pixels | SDL2, WebAssembly and headless share one software rasterizer (`ports/port-sw.h`). Headless output is compared with committed golden images. A replay of scripted input compares the headless, SDL2 and RGB565 headless framebuffers before presentation (exact for SDL2, within the RGB565 tolerance for RGB565) and their action logs; WebAssembly is not replayed yet. | Replay WebAssembly and the Cortex-M4 port too. | `make check-visual`, `make check-parity` (`docs/replay.md`) |
| WebAssembly | `ports/wasm.c` and `assets/web/iui-wasm.js` exist. CI builds them with Emscripten, but no browser run is automated. The link flags request 32 MiB initial memory with growth enabled. | Run in a browser in CI. | none |
| 32 MiB | `-sINITIAL_MEMORY=33554432` in `Makefile`. | Measure the needed size. | none |
| Cortex-M4 | No Cortex-M4 build, flash or RAM figure exists. The README claims a porting target only. | A named artifact (toolchain, flags, config) and its measured `.text` and RAM. | none |
| 100KB | No measured code size. The README claims no figure. | A named artifact and its measurement. | none |
| carousel | Implemented in `src/container.c`; the demo application does not call it. | Show it in the demo. `tests/test-scroll.c`, `tests/test-spec.c` |
| side sheet | Implemented; the demo application does not call it. | Show it in the demo. `tests/test-modal.c`, `tests/test-navigation.c`, `tests/test-spec.c` |

## Ink bounds

`iui_ink_bounds_get()` reports where this frame drew. It is not a safe blit
region: pixels drawn by earlier frames and not covered now (a closed dialog, a
shorter list) stay stale on a display that is flushed by these bounds, and a
display with two pages also needs the previous frame's bounds. `bench-raster`
simulates a one- and a two-page display and counts stale pixels per flush
policy (`tests/bench-README.md`); it gates only that a full copy and the union
of this frame's and the two previous frames' bounds on two pages match a full
redraw. The bytes are modeled, not a timed transport.
