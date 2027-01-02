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
   features the demo needs. Set it in the configurations that build the
   example: `CONFIG_DEMO_MYDEMO=y` in `configs/defconfig`,
   `configs/desktop_defconfig`, `configs/tiny_defconfig` and
   `configs/test_defconfig` (the test profile
   compiles every demo, so `make check` covers it), and a
   `# CONFIG_DEMO_MYDEMO is not set` line in `configs/core_defconfig`, which
   builds no example.
3. **Add one line to `examples/demo-list.def`**, guarded by the symbol:
   ```c
   #ifdef CONFIG_DEMO_MYDEMO
   DEMO(mydemo)
   #endif
   ```
   The order of the list is the order of the toggles.
4. **Add the file to the example source list** (`EXAMPLE_SRCS-...` in
   `mk/sources.mk`), guarded by the same symbol. The library modules and their
   tests come from the module table in `mk/modules.mk`; a demo is not a module
   and needs no entry there.
5. **Run `make check`.** It builds every demo, and `tests/test-examples.c` runs
   each registered demo (and the template) for a few frames on the headless
   port and fails if one draws nothing. Also run `make ci-demos` (it runs
   `scripts/check-demo-matrix.sh`) to confirm the example still builds with your demo
   disabled.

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

A context keeps at most `IUI_MAX_WINDOWS` windows (16 by default): the control
panel and the demos already use all of them, so a new demo has to share a window
or replace one.
