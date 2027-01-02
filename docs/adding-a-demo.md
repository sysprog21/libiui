# Adding a demo

The example application in `examples/` shows each widget family in its own
window. A demo is one file that exports one `const demo_t demo_<id>`
(see `examples/demo.h`). The control panel toggles, the window sizing and the
per-frame dispatch are generated from the list in `examples/demo-list.def`, so
nothing else changes when you add a demo.

## Steps

1. **Copy the template.** `cp examples/_template.c examples/mydemo.c`, then
   rename `demo_template` and the `template_*` functions. Per-demo state stays
   `static` in the file. `demo_window_begin(env, &demo_mydemo)` opens the window
   at the shared position with the title, size and flags from the descriptor;
   `demo_window_end(env)` closes it.
2. **Add a Kconfig symbol** in `configs/Kconfig` (under the Examples menu), for
   example `DEMO_MYDEMO`, with `depends on DEMO_EXAMPLE` and any modules or
   features the demo needs. Enable it in `configs/defconfig`, and add
   `CONFIG_DEMO_MYDEMO := y` to the test overrides in `mk/test.mk` so that
   `make check` builds it.
3. **Add one line to `examples/demo-list.def`**, guarded by the symbol:
   ```c
   #ifdef CONFIG_DEMO_MYDEMO
   DEMO(mydemo)
   #endif
   ```
   The order of the list is the order of the toggles.
4. **Add the file to the Makefile source list** (`libiui_example_files-...` in
   `Makefile`), guarded by the same symbol.
5. **Run `make check`.** It builds every demo, and `tests/test-examples.c` runs
   each registered demo (and the template) for a few frames on the headless
   port and fails if one draws nothing. Also run `scripts/check-demo-matrix.sh`
   to confirm the example still builds with your demo disabled.

## The descriptor

| Field | Meaning |
|-------|---------|
| `id` | stable key, for example `"clock"` |
| `title` | window title |
| `label` | toggle label in the panel; `NULL` uses `title` |
| `width`, `height` | default window size; `height` 0 matches the control panel |
| `window_flags` | `IUI_WINDOW_*` flags |
| `init` | optional, called once at start |
| `shutdown` | optional, called once at exit; free whatever `init` allocated |
| `update` | optional, called every frame for every demo, shown or not |
| `draw` | draws the window; receives the frame environment (`ui`, `port`, `dt`, `dark`) |

Keep a file under about 300 lines (400 at most); split a large demo into
`<id>.c` plus helper files, as the font editor and PixelWall do.

A context keeps at most 16 windows: the control panel and the demos already use
all of them, so a new demo has to share a window or replace one.
