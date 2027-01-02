# Capacity limits and error reporting

Every fixed table in libiui has a limit. Hitting one never corrupts state: the
call does nothing (or stores less) and the context records the first such event
of the frame. The application reads it with:

```c
iui_status iui_get_status(const iui_context *ctx);
iui_status_detail_t iui_get_status_detail(const iui_context *ctx);
```

- The status is cleared by `iui_begin_frame()` and stays readable after
  `iui_end_frame()`, so read it between the two calls.
- First error wins: later errors of the same frame are dropped.
- `IUI_ERR_CAPACITY`: a fixed capacity was full and work was dropped. The detail
  names which one (`IUI_DETAIL_*`).
- `IUI_ERR_MISUSE`: the call sequence broke a rule (nesting, pairing, size). The
  call had no effect. The same early-out happens in debug and release builds.
- Cache eviction is normal operation and is never reported.
- `IUI_ASSERT` was deleted (no caller was left) and the library no longer uses
  `assert()`; no caller action can abort it.

All reports go through one internal function, `iui_status_report()`
(`src/core.c`). Raise a limit by defining the macro before including `iui.h`
(or with `-D`), or by setting its Kconfig symbol (see
[Presets](#presets-and-kconfig-capacities)).

## Capacity table

Kind: **error** means work is dropped, so it is reported; **eviction** means a
cache replaces an entry, which is normal and not reported. "Test" names a
function in `tests/test-overflow.c` that checks the exact limit (no status), one
past (status set, no out-of-bounds access) and recovery in the next frame.

| Limit macro | Location | Behavior today | New behavior | Kind | Test |
|-------------|----------|----------------|--------------|------|------|
| `IUI_MAX_WINDOWS` | `src/layout.c` `iui_begin_window` | returns false for a new window | also `IUI_ERR_CAPACITY` / `IUI_DETAIL_WINDOWS` | error | `test_capacity_windows` |
| `IUI_MAX_LAYOUT_DEPTH` | `src/layout.c` `iui_layout_begin` | returns false | also `IUI_DETAIL_LAYOUT_DEPTH` | error | `test_capacity_box` |
| `IUI_MAX_LAYOUT_CHILDREN` | `src/layout.c` `iui_layout_begin` | returns false for more children | also `IUI_DETAIL_LAYOUT_CHILDREN` (a count below 1 is a bad argument, not reported) | error | `test_capacity_box` |
| `IUI_MAX_TABLE_COLS` | `src/layout.c` `iui_layout_begin` | returns false, no table begun | also `IUI_DETAIL_TABLE_COLS` | error | `test_capacity_table_cols` |
| `IUI_MAX_INPUT_LAYERS` | `src/core.c` `iui_push_layer` | returns false | also `IUI_DETAIL_INPUT_LAYERS` | error | `test_capacity_input_layers` |
| `IUI_MAX_BLOCKING_REGIONS` | `src/core.c` `iui_register_region` | returns false, region not stored | also `IUI_DETAIL_BLOCKING_REGIONS` | error | `test_capacity_blocking_regions` |
| `IUI_MAX_FOCUSABLE_WIDGETS` | `src/core.c` `register_focusable` | widget skipped by Tab navigation | also `IUI_DETAIL_FOCUSABLE_WIDGETS` (not when a modal blocks input: nothing is stored then by design) | error | `test_capacity_focus_and_frame_ids` |
| `IUI_FRAME_ID_SLOTS` (default `2 * IUI_MAX_FOCUSABLE_WIDGETS`, kept 3/4 full) | `src/core.c` `frame_id_claim` | IDs past the limit are not stored, so a repeated one is not told apart | also `IUI_DETAIL_FRAME_IDS` | error | `test_capacity_focus_and_frame_ids` |
| `IUI_CLIP_STACK_SIZE` | `src/draw.c` `iui_push_clip_unbounded` | returns false | also `IUI_DETAIL_CLIP_STACK` | error | `test_capacity_clip_and_id_stacks` |
| `IUI_ID_STACK_SIZE` | `src/core.c` `iui_push_id` | returns false | also `IUI_DETAIL_ID_STACK` | error | `test_capacity_clip_and_id_stacks` |
| `IUI_MODAL_STACK_DEPTH` | `src/modal.c` `modal_renew` | modal not opened | also `IUI_DETAIL_MODAL_DEPTH` | error | `test_capacity_modal_depth` |
| `IUI_STRING_BUFFER_SIZE` | `src/draw.c` `text_vformat`, `src/basic.c`, `src/container.c` | formatted text truncated | also `IUI_DETAIL_STRING_BUFFER` | error | `test_capacity_string_buffer` |
| `IUI_PORT_MAX_PATH_POINTS` | `ports/port-sw.h` path state (port callbacks) | points dropped, path drawn short | the port reports through `iui_vector_t.path_overflowed` (see below): `IUI_DETAIL_PATH_POINTS` | error | `test_capacity_path_points` |
| `IUI_APPBAR_MAX_ACTIONS` | `src/appbar.c` `iui_top_app_bar_action` | returns false, action not drawn | also `IUI_DETAIL_APPBAR_ACTIONS` | error | `test_capacity_appbar_actions` |
| `IUI_FULLSCREEN_DIALOG_MAX_ACTIONS` | `src/dialog.c` `ov_fullscreen_item` | returns false, action not drawn | also `IUI_DETAIL_DIALOG_ACTIONS` | error | `test_capacity_dialog_actions` |
| `IUI_SEGMENTED_MAX_SEGMENTS` | `src/basic.c` `iui_segmented` | control not drawn (fewer than `IUI_SEGMENTED_MIN_SEGMENTS` is a bad argument, not reported) | also `IUI_DETAIL_SEGMENTS` | error | `test_capacity_segments` |
| 64-byte dialog button label (`char btn_text[64]`, no macro) | `src/dialog.c` `dialog_next_label` | label cut to 63 bytes | also `IUI_DETAIL_DIALOG_LABEL` | error | `test_capacity_dialog_label` |
| `IUI_MAX_DAMAGE_RECTS` (default 8, `CONFIG_FEATURE_DAMAGE` builds only) | `src/damage.c` `iui_damage_add` | a new rectangle merges into the stored one that grows least | unchanged: the list still covers every rectangle added, at the cost of repainting more | eviction | `test_damage_property` |
| `IUI_TEXT_CACHE_SIZE` (and the derived `IUI_TEXT_CACHE_INDEX_SIZE`; 0 compiles the cache out) | `src/draw.c` text width cache | an entry not used this frame is replaced; when every entry was used this frame the text is measured and not cached | unchanged: no work is lost | eviction | `test_text_cache_capacity`, `test_text_cache_eviction_is_not_an_error` |
| `IUI_TEXT_CACHE_KEY_SIZE` | `src/draw.c` text width cache | a longer text is measured, not cached | unchanged | eviction | `test_text_cache_eviction_is_not_an_error` |
| `DIALOG_CACHED_WIDTHS` | `src/dialog.c` `ov_dialog_begin` | labels past the eighth are measured again | unchanged | eviction | `test_capacity_dialog_label` |
| `IUI_SEARCH_QUERY_SIZE` | `iui_search_view_state.query` | typing stops at the buffer end | unchanged: a user input limit, not an application error | eviction | `test_search_query_limit_is_not_an_error` |
| `IUI_MD3_MAX_TRACKED` | `src/internal.h` MD3 runtime validation (`IUI_MD3_RUNTIME_VALIDATION` builds only) | past it a component is still checked and counted, but its record is not kept | unchanged: a diagnostic table, no UI work is lost | eviction | `test_md3_tracking_limit_is_not_an_error` |
| `IUI_CMD_BUF_COMMANDS` (default 1024, a port-side size) | `ports/port-cmd.h` command table | the call is dropped, later calls still record | the port reports through `iui_renderer_ext_t.overflowed` (see below): `IUI_DETAIL_COMMAND_BUFFER` | error | `test_cmdbuf_overflow_reaches_status` |
| `IUI_CMD_BUF_CLIPS` (default 32) | `ports/port-cmd.h` clip table (distinct rectangles) | a new rectangle is dropped with its clip call | same | error | `test_cmdbuf_table_limits` |
| `IUI_CMD_BUF_TEXT_BYTES` (default 4096) | `ports/port-cmd.h` text table | a text that does not fit is dropped | same | error | `test_cmdbuf_table_limits` |
| `IUI_PORT_KEY_QUEUE_SIZE` | `ports/port.h` key queue (port side, no context) | `iui_port_key_queue_push()` returns false, the key is dropped | unchanged: the port sees the return value; the core has no hook for it | error | `test_port_key_queue` |

## Presets and Kconfig capacities

These capacities are Kconfig symbols in `configs/Kconfig` (`CONFIG_IUI_*`):
`IUI_MAX_WINDOWS`, `IUI_MAX_FOCUSABLE_WIDGETS`, `IUI_FRAME_ID_SLOTS`,
`IUI_STRING_BUFFER_SIZE`, `IUI_SEARCH_QUERY_SIZE`, `IUI_MAX_BLOCKING_REGIONS`,
`IUI_MAX_INPUT_LAYERS`, `IUI_TEXT_CACHE_SIZE` and `IUI_TEXT_CACHE_KEY_SIZE`.
`include/iui.h` takes the value from the generated `iui_config.h` when the macro
is not defined yet, so include `iui_config.h` before `iui.h` (or pass the same
`-D` values). `make check-capacity` fails when a symbol is not read by the
header, is missing from a preset that sets capacities, or a macro has no row.

Presets are `configs/*_defconfig` files. The context size is measured for the
shipped layout (`sizeof(iui_context)`, runtime validation off):

- `defconfig` (default): 16 windows, 256 focusable widgets, 2048-byte string
  buffer, 64 cache entries with 32-byte keys: 16112 bytes (budget 16 KiB).
- `tiny_defconfig`: 2 windows, 32 focusable widgets, 64 ID slots, 256-byte string
  buffer, 8 cache entries: 5160 bytes (budget 8 KiB).
- `desktop_defconfig`: 32 windows, 512 focusable widgets, 4096-byte string
  buffer, 128 cache entries with 64-byte keys: 32688 bytes (no budget).

`tests/test-memory.c` asserts the budget for the default and tiny capacities.
Load a preset with
`python3 tools/kconfig/defconfig.py --kconfig configs/Kconfig configs/tiny_defconfig`
followed by `tools/kconfig/genconfig.py`, and run the unit suite against one
with `scripts/check-preset.sh tiny`. `make check` runs it on `tiny` and on
`desktop` (`make check-presets`; `CHECK_PRESETS=` names others) besides the
default test profile; only the unit suite, since the headless and visual suites
build clients with the default capacities. `make check` also runs
`scripts/check-claim.sh` and `scripts/check-syms.sh`.

Savings against the previous layout, in bytes of the default context:

- Text cache key 64 to 32 bytes: each entry 80 to 48 bytes, 2048 in total.
- `focus_windows` kept as a 16-bit tag (the window's slot in the windows table
  plus one) instead of the 32-bit ID: 2 bytes per focusable widget, 512 in
  total. The tag is exact for windows; the full-screen surface, which is not in
  the table, has one shared tag.
- `IUI_TEXT_CACHE_SIZE` of 0 removes the cache (3344 bytes by default) and the
  hooks turn into no-ops.

The text cache hooks (`iui_text_cache_enable`, `_clear`, `_stats`, `_frame_end`)
are `static inline` in `src/internal.h`, so `libiui.a` exports no text cache
symbol.

## Memory statistics

Every byte of `iui_context` belongs to exactly one category, and the categories
sum to `iui_min_memory_size()`:

- text cache: the width cache (0 when `IUI_TEXT_CACHE_SIZE` is 0)
- focus tables: focus order, focus keys, focus window tags, focus centers, the
  frame ID set
- layer stacks: clip, ID, box, input layer and modal stacks
- windows: the window table and the full-screen surface
- other: string buffer, field tracking, the mark counters, and the MD3 validation state in test builds
- core: everything else: rendering, input, layout and widget state, padding

The list is `IUI_CONTEXT_ACCOUNTED` in `src/internal.h`; `core` is the
remainder, so a new context member is core until it is listed.
`test_memory_categories_sum` checks that the listed members do not overlap and
that the sum equals the context size.

```c
iui_memory_stats_t stats;
iui_get_memory_stats(ctx, &stats, false);
printf("focus %u of %u\n", (unsigned) stats.focus_widgets.peak,
       (unsigned) stats.focus_widgets.capacity);
```

`iui_get_memory_stats()` also reports the high-water mark (`peak`) and the
capacity of the windows, box depth, focusable widgets, frame ID set, clip stack,
ID stack, input layers, blocking regions, modal depth and text cache entries.
A mark is raised where the entry is stored, so a full table reads exactly its
capacity (the refused entry is in the status, not in the mark). The frame ID
capacity is the number of IDs the set stores (three quarters of its slots). Marks cover
every frame since the context was created; pass `reset` to restart them from
zero between frames. The window table and the text cache only grow, so their
marks are their fill and a reset leaves them. `test_memory_high_water_marks`
pushes a known workload and checks the exact marks.

### Per-entry and per-state cost

Bytes at the default capacities on a 64-bit target (run from the repository root). The test `test_memory_cost_table_matches_doc`
compares these numbers with `sizeof`, so the table cannot drift. The caller
owns the `_state` structures (static or stack), not the context.

<!-- cost-table -->
- `iui_window`: 36
- `focusable widget`: 14
- `frame ID slot`: 4
- `clip stack entry`: 16
- `ID stack entry`: 4
- `box stack entry`: 160
- `modal stack entry`: 32
- `iui_edit_state`: 56
- `iui_range_slider_state`: 8
- `iui_snackbar_state`: 32
- `iui_scroll_state`: 16
- `iui_menu_state`: 24
- `iui_dialog_state`: 40
- `iui_date_picker_state`: 28
- `iui_time_picker_state`: 20
- `iui_fullscreen_dialog_state`: 24
- `iui_search_view_state`: 280
- `iui_table_state`: 92
- `iui_nav_rail_state`: 28
- `iui_nav_bar_state`: 28
- `iui_nav_drawer_state`: 36
- `iui_side_sheet_state`: 48
- `iui_carousel_state`: 28
- `iui_bottom_sheet_state`: 36
- `iui_bottom_app_bar_state`: 20
<!-- /cost-table -->

## Freestanding core

The core needs no `printf` and no double arithmetic when `FEATURE_PRINTF` is
off (`tiny_defconfig` turns it off):

- `iui_text()`, table cells (`iui_layout_next()`), slider value text, date and time picker
  labels, badge counts and the accessibility value text are formatted by the
  built-in formatter (`src/format.inc`), which does integers, strings,
  characters and fixed-point `%f` with integer arithmetic. A double argument is
  read as bits. `%e`, `%g`, `%a` and `%p` are not supported and print as
  written; `%f` prints `inf` from 2^128 up and is exact below, with the rounding
  of glibc.
  With `FEATURE_PRINTF` on, `iui_text()`, table cells (`iui_layout_next()`) and slider values
  use the C library's `vsnprintf()`, so every conversion works.
- The indeterminate progress clock is a 64-bit count of 2^-32 s ticks, and the
  phase is computed with integers, so there is no `fmod` and no `double` in the
  context.
- `scripts/check-syms.sh [preset]` compiles every core source for Cortex-M4
  (soft float) with `-Werror=double-promotion` and fails when an object needs
  `fmod`, the printf family, `__aeabi_f2d` or any `__aeabi_d*` routine. Without
  `arm-none-eabi-gcc` it checks the printf family and `fmod` with the host
  compiler.
- Tests: `test_format_integers_match_printf`, `test_format_reals_match_printf`,
  `test_format_strings_and_chars`, `test_format_truncation`,
  `test_widget_strings`, `test_format_slider_and_a11y_values` and
  `test_progress_clock_phase` compare the formatter with `snprintf()` and pin
  every string the widgets format.

### Cost of `FEATURE_PRINTF` at link time

The per-symbol table in [config.md](config.md) counts only the library's own
objects, so `FEATURE_PRINTF` shows 12 bytes. The real cost is the C library code
it links in.

`make check-mcu` measures it with a probe (`ports/mcu-m4/format-probe.c`,
checked by `scripts/check-format-probe.py`). One program prints integers,
characters, strings and `%f` in QEMU and is linked three times for the tiny
preset and the flags of [mcu.md](mcu.md) (newlib-nano, `--gc-sections`): with the
library's formatter, with newlib-nano's `snprintf()`, and with it and
`-u _printf_float`. The C library versions need a heap, which the production
`ports/mcu-m4/link.ld` does not define (`mcu-m4.elf` and `mcu-minimal.elf` link
no C library formatter: newlib's `_sbrk` would find no `end`), so the probes use
`ports/mcu-m4/link-probe.ld`, the same map with a heap after `.bss`. The check
fails unless all three link, each holds the symbols of its own formatter and
none of another's (`iui_format`; `snprintf`, `_svfprintf_r`, `_printf_i`;
`_dtoa_r`, `_printf_float`), and they print the same lines: the integer,
character and string lines among all three, the `%f` lines between the library's
and the floating-point one. The sizes are not gated. Text plus data, with the
distro arm-none-eabi-gcc 13.2.1 that CI installs (the Arm GNU Toolchain 15.3,
whose newlib differs, in parentheses):

- 5,564 B (5,296 B) with the library's built-in formatter (`FEATURE_PRINTF`
  off);
- 4,580 B (3,244 B) with newlib-nano's `snprintf()`, 984 B (2,052 B) smaller,
  which prints nothing for `%f`, so this is not a like-for-like trade;
- 21,892 B (16,196 B) with `snprintf()` and `-u _printf_float`, the same
  conversions as the built-in formatter: 16,328 B (10,900 B) more.

Keep the default on: on a hosted build the C library's formatter is already
there and every conversion and any double works. A target that counts flash
selects a Cortex-M4 preset (`tiny`, `core`), which turns it off (the matrix in
[config.md](config.md)).

## Configuration signature

The capacities change struct layout, so a client built with other values than
the library is a bug that would be silent. `IUI_CONFIG_SIGNATURE` in `iui.h`
folds the windows, string buffer, layout depth and children, table columns,
search query, ID and clip stacks, input layers, blocking regions, focusable widgets,
frame ID slots, text cache entries and key size, and the sizes of
`iui_config_t` and of every caller-owned struct (`IUI_STATE_SIGNATURE`: each `iui_*_state`, `iui_memory_stats_t`, `iui_theme_t`) into
32 bits.
`iui_init(config)` is a macro over `iui_init_checked(config, IUI_CONFIG_SIGNATURE)`:
when the client's value differs from the one compiled into the library it
returns NULL without touching the buffer, and `iui_init_result()` returns
`IUI_INIT_ERR_MISMATCH` (`IUI_INIT_ERR_CONFIG` for a bad buffer or font height,
`IUI_INIT_ERR_RENDERER` for a renderer that cannot draw,
`IUI_INIT_OK` after a success). The result is kept per thread where the compiler has thread-local storage
(define `IUI_NO_THREAD_LOCAL` when the target has none). The
signature is a 32-bit hash, so it catches mistakes, not deliberate collisions;
every translation unit must also see the same capacities (include `iui_config.h`
before `iui.h`, or pass the same `-D` values).
The exported `iui_init` function still works and does no check: call it as
`(iui_init)(config)`. Tests: `test_signature_covers_every_capacity`,
`test_signature_covers_every_state_struct` and
`test_init_refuses_signature_mismatch`.

`make check-capacity` (part of `make check`) runs `scripts/check-signature.sh`.
It fails when an `iui_*_state` struct of `iui.h`, `iui_memory_stats_t` or
`iui_theme_t` is missing from `IUI_STATE_SIGNATURE`, and it builds a client
against the library archive: with the library's capacities `iui_init()` must
succeed, and with one of four other capacities (windows, string buffer, search
query, input layers) it must return `IUI_INIT_ERR_MISMATCH`.

## Caller errors

These were `assert()` / `IUI_ASSERT` (debug builds aborted, release builds
misbehaved or differed). They now report `IUI_ERR_MISUSE`, do nothing, and
behave the same in both builds.

| Rule | Detail | Early-out | Test |
|------|--------|-----------|------|
| No `iui_scroll_begin()` inside a scroll region | `IUI_DETAIL_NESTED_SCROLL` | returns false, outer region untouched | `test_misuse_scroll_and_grid` |
| Scroll `view_w` must fit the layout width (NaN does not) | `IUI_DETAIL_SCROLL_WIDTH` | returns false, no region begun | `test_misuse_scroll_and_grid` |
| The clip stack has room for the scroll region's clip (`IUI_ERR_CAPACITY`) | `IUI_DETAIL_CLIP_STACK` | returns false, scroll state, wheel input and layout untouched | `test_scroll_clip_stack_full` |
| No grid or table inside an open grid or table | `IUI_DETAIL_NESTED_LAYOUT` | `iui_layout_begin` returns false, the open layout stays open | `test_misuse_nested_grid_and_table` |
| Grid must fit the window (windows with `IUI_WINDOW_AUTO_WIDTH` or `IUI_WINDOW_AUTO_HEIGHT` grow instead and are not checked) | `IUI_DETAIL_GRID_WIDTH` | `iui_layout_begin` returns false, no grid begun | `test_misuse_scroll_and_grid` |
| No open scroll region at `iui_end_window()` | `IUI_DETAIL_UNBALANCED_SCROLL` | region dropped | `test_misuse_unbalanced_at_window_and_frame_end` |
| Clip pushes and pops balance at window end and frame end | `IUI_DETAIL_UNBALANCED_CLIP` | stack reset to the window (or to empty) | `test_misuse_unbalanced_at_window_and_frame_end` |
| Clip pushes and pops balance at the end of a full-screen dialog | `IUI_DETAIL_UNBALANCED_CLIP` | leaked clips dropped, stack back to what it was at the surface begin | `test_misuse_surface_leaked_clip` |
| Input layers pushed are removed by window end and frame end | `IUI_DETAIL_UNBALANCED_LAYER` | window end drops the window's layer and any leaked above it; frame end empties the stack | `test_misuse_unbalanced_at_window_and_frame_end` |

`iui_scroll_begin()` returns false, and writes an empty rect, when it is
rejected. Skip the matching `iui_scroll_end()`: a different state is ignored,
but the same state as the open outer region ends that region.

## Port path overflow

Path points are buffered in the port (`iui_path_state_t`, sized by
`IUI_PORT_MAX_PATH_POINTS`), and the core only sees `iui_vector_t` callbacks and
an opaque `user` pointer. A port reports an overflow through the optional
`iui_vector_t.path_overflowed(void *user)`: it returns true, and clears its
flag, if a point was dropped since the last call. The core calls it after every
`path_stroke` and records `IUI_ERR_CAPACITY` / `IUI_DETAIL_PATH_POINTS`. A NULL
hook never reports (the previous behavior). `iui_vector_t` has no size field,
so code that builds one must be recompiled against this header.

The software port (`ports/port-sw.h`, used by `headless.c`, `sdl2.c` and
`wasm.c`) implements it:

1. `iui_path_state_t` has a `bool overflowed` member, set by every path of
   `iui_path_move_to()`, `iui_path_line_to()` and the curve tessellation
   (plain and scaled) that skips a point because the buffer is full.
2. `iui_path_reset()` leaves it alone: the stroke resets the path before the
   core polls. Only `iui_path_take_overflow()` returns and clears it.
3. `iui_sw_surface_bind()` (sdl2, wasm) and the headless port set
   `iui_vector_t.path_overflowed` to wrappers around it.

Tests: `test_path_overflow_flag` (the flag), `test_sw_surface_path_overflow`
(the surface callbacks) and `test_path_overflow_reaches_status` (the headless
port through the core to `IUI_DETAIL_PATH_POINTS`).

## Command buffer

`ports/port-cmd.h` is a port-side recorder: it stands in for the renderer and
the vector font callbacks while a frame is built, and replays the recorded
calls later into the real ones, as often as needed (once per band, for
example). The replay draws what direct rendering would have drawn, byte for
byte; `test_cmdbuf_raster_equality` compares the framebuffers of every benchmark
scene and `test_cmdbuf_call_stream_equality` the calls of a renderer with raster
text.

The caller provides the storage and it is not part of the context, so it is
not in `iui_get_memory_stats()`. `iui_cmdbuf_get_memory_stats()` reports both
in one call: the context's categories as that function gives them, the marks of
the three tables and the bytes at capacity and at peak (`iui_cmdbuf_bytes()` and
`iui_cmdbuf_peak_bytes()` give the same figures alone), and `total_bytes`, the
context plus the storage, which includes the row extent table (4 bytes a
command) when the buffer has one. There are three capacities, each with its
own behavior when full (the call is dropped, recording goes on, and nothing is
flushed early, so every replay sees every kept command):

- `IUI_CMD_BUF_COMMANDS` (default 1024), 36 bytes each. A context given
  `iui_cmdbuf_renderer_ext()` records vector text as strings, one command per
  text. Measured at 480x800 with `make bench` (`bench-raster`), a frame needs 13
  to 112 commands (dialog 13, dashboard 112, table 42), against 614, 2,280 and
  2,345 when the recorder has no vector-text hook and records every glyph point.
  Without the hook give a vector-text port more than the default.
- `IUI_CMD_BUF_CLIPS` (default 32): distinct clip rectangles; a repeated one
  costs a command but no entry. Dropping a clip call leaves the earlier clip in
  force for the calls after it.
- `IUI_CMD_BUF_TEXT_BYTES` (default 4096): copies of text strings with their
  terminator, raster text and vector text recorded as strings (dialog 101 bytes,
  dashboard 360, table 371). Vector text recorded as glyph paths does not use
  it.

A port registers the drop report with `iui_set_renderer_ext()` (version 2 of
`iui_renderer_ext_t`, field `overflowed`, ready made by
`iui_cmdbuf_renderer_ext()`). The core calls it at the end of every frame and
records `IUI_ERR_CAPACITY` / `IUI_DETAIL_COMMAND_BUFFER`; without it the
buffer is the port's own business and nothing is reported. The flag is taken by
the report, so the next frame starts clean.

Limits of the row extents (`iui_cmdbuf_set_extents()`), each pinned by
`test_cmdbuf_extent_limits`:

- A stroked path reaches its points' rows widened by the stroke width and a
  pixel. The software rasterizer draws no miter past that, so the tip of a
  sharp corner stays inside; a target that does draw miters must not use
  extents (or must widen the stroke it records).
- A text reaches every row of the clip it was recorded under, whatever it says
  and wherever it starts: the recorder does not know its size, so it is never
  culled on its own extent. The extents assume the target cuts a text wider
  than its clip with the recorded clip, as every renderer does.

`iui_cmdbuf_merge_boxes()` folds two consecutive square boxes that touch edge
to edge, in one opaque color, with whole-number coordinates. The benchmark scenes of widgets have none
(`settings`, `dashboard`, `form`, `dialog`, `table`, `live` and `vector` merge
0 commands); the `tiles` scene, a background of 8 boxes to a row, goes from 163
commands to 51 (`test_cmdbuf_merge_scenes` shows the counts with `-v` and checks
the pixels are unchanged; `bench-raster` prints the same figure in its
`merged` column). The caller of `iui_cmdbuf_replay()` must check the result:
false means the target dropped path points, and the frame is not complete.

## Band rendering

A port with too little RAM for a framebuffer draws the screen in horizontal
bands: the frame is built once into the command buffer, then replayed once per
band into a buffer that holds one band. Do not run the UI once per band:
`iui_begin_frame()` advances animations and consumes input, so a second pass
would change pixels and lose events.

```c
iui_sw_surface_t s = {0};
iui_sw_surface_resize_band_format(&s, 480, 800, 20, 1.f, IUI_PIXEL_RGB565);
iui_sw_surface_bind(&s, &render_ops, &vector_ops);  // draws into the band
// record the frame into a command buffer wrapped around render_ops/vector_ops
iui_cmdbuf_replay_bands(&buf, &render_ops, &vector_ops, 800, 20,
                        begin, done, &sink);
// begin: iui_sw_surface_set_band() + iui_raster_clear(); done: send the rows
```

Geometry and clips stay in screen coordinates. `iui_raster_ctx_set_band(ctx,
y0, rows)` selects the screen rows `[y0, y0 + rows)`; only the address of a
pixel changes (`y - y0`). Every clip, recorded or not, is intersected with the
band inside `iui_raster_set_clip()` and `iui_raster_reset_clip()`, so a
replayed clip can never draw outside its band. The last band is cut to the
screen. `iui_raster_clear()` clears the current band only.

`test_band_raster_equality` compares, for every benchmark scene in ARGB8888 and
RGB565, the frame assembled from bands of 1, 7, 20, 64, 333, 799 and 800 rows
(a one-row band, short last bands and a single band) with the frame drawn into
a full framebuffer: the bytes are equal. `test_raster_band_api` covers the
band addressing and refusal of bad bands.

RAM at 480x800 (row stride 4-byte aligned; the command buffer is extra):

- Full framebuffer: 1,536,000 B (1,500 KiB) in ARGB8888, 768,000 B (750 KiB)
  in RGB565.
- Band of 8 rows: 15,360 B (15 KiB) and 7,680 B (7.5 KiB).
- Band of 20 rows: 38,400 B (37.5 KiB) and 19,200 B (18.75 KiB).
- Band of 40 rows: 76,800 B (75 KiB) and 38,400 B (37.5 KiB).
- Band of 64 rows: 122,880 B (120 KiB) and 61,440 B (60 KiB).

The band buffer shrinks the framebuffer by `800 / rows`, but the command buffer
is the price of recording the frame once. Commands and bytes of one frame
(the peak of a benchmark run, `iui_cmdbuf_peak_bytes()`, 480x800), recorded as
glyph points, as a recorder without the hook does, and as strings with the hook
of `iui_cmdbuf_renderer_ext()`:

- dialog: 614 commands, 21.6 KiB as paths; 13 commands, 0.6 KiB as strings.
- dashboard: 2,280 commands, 80.2 KiB as paths; 112 commands, 4.3 KiB as
  strings.
- table: 2,345 commands, 82.5 KiB as paths; 42 commands, 1.9 KiB as strings.

The largest benchmark scene (settings, 3,844 commands, 135.2 KiB as paths) and a
20-row RGB565 band (18.75 KiB) are about 154 KiB together, against 750 KiB for
the framebuffer; as strings the scene is 60 commands, 2.7 KiB. Replay cost grows with the band count: each
band walks the whole command list, and what lies outside it draws nothing.

## Presenting ports: framebuffer memory

`sdl2.c` and `wasm.c` draw into one framebuffer, an `iui_sw_surface_t` in
physical pixels, and upload it as it is. Its size is

    pitch * height_px,  pitch = width_px * bytes per pixel, rounded up to
                        IUI_PORT_ROW_ALIGN (4 bytes by default)

with `width_px = width * scale` (the HiDPI factor or, in a browser, the device
pixel ratio). A 4-byte pixel is ARGB8888; building with
`-DIUI_PORT_SURFACE_FORMAT=IUI_PIXEL_RGB565` makes it 2 bytes, which halves the
framebuffer. The uploads use the pitch and the format of the surface, not its
width: SDL2 passes the pitch to `SDL_UpdateTexture` for a texture of the same
format, and the browser glue (`IuiCanvas.present`) reads only the `width`
pixels of each padded row.

For the 800x600 example window the framebuffer is 1.83 MiB at scale 1, 7.32 MiB
at scale 2 and 16.48 MiB at scale 3 in ARGB8888, and half of that in RGB565.

The browser holds a second copy, the `ImageData` the glue converts into
(always 4 bytes per pixel, outside WebAssembly memory).

### WebAssembly linear memory

The example is linked with `-sINITIAL_MEMORY=33554432` (32 MiB) and memory
growth. `make check-wasm` runs the example under Node in the page of
`tests/wasm-dom.js` (the glue `assets/web/iui-wasm.js` unchanged, an 800x600
window) at four device pixel ratios, for 60 frames each, and reads the top of
the heap through `sbrk(0)`: everything the module has claimed from linear
memory, its static data, its stack and what it allocated. Without the
framebuffer that is 0.46 MiB at every ratio (the context, the example's state
and the stack), so the figure grows with the framebuffer alone.

Measured with Emscripten 7.0.5 (`-Oz`, the `wasm` preset), ARGB8888, in bytes:

<!-- wasm-memory-budget -->

- ratio 1: framebuffer 1.83 MiB, used 2,412,544, budget 2,500,000
- ratio 2: framebuffer 7.32 MiB, used 8,171,520, budget 8,400,000
- ratio 3: framebuffer 16.48 MiB, used 17,772,544, budget 18,200,000
- ratio 4: framebuffer 29.30 MiB, used 31,211,520, budget 32,000,000

The list is the budget: `scripts/check-wasm-memory.py` (part of
`make check-wasm`) fails when a ratio uses more than its budget or when the
linear memory has grown beyond the initial 32 MiB, and when the initial size in
`mk/sources.mk` is not the one stated here. Each budget is the measurement plus
about 2-4%, so that another Emscripten release, which may lay out the stack and
the allocator differently, does not trip it; the 4 ratio is held under the
initial size, which is the point of it: up to that ratio the 32 MiB request is
enough and the module never has to grow its memory. A larger ratio grows the
memory (it is enabled) if the browser allows that much. A page that changes
its ratio while it runs (a zoom, a move to another display) stays within the
same size: the port frees the old framebuffer before it allocates the new one,
so the heap never holds both. That works when the framebuffer is the last block
of the heap, which the example arranges by allocating everything else before it
opens the port (`examples/main.c`); a program that allocates after the port
opens leaves a hole the size of the old framebuffer below those blocks, and a
growing ratio then costs the old and the new framebuffer together (for ratio 3
to 4 that is 46 MiB, so memory grows past the initial 32 MiB). `make check-wasm`
runs the example through the ratio sequences 3 to 4, 4 to 1 to 4 and 1 to 2 to 3
to 4 (`CHANGES` in `scripts/check-wasm-memory.py`), and each must end within the
budget of its last ratio without growing the memory; `make check-wasm-browser`
does the same in Chromium with the ratio emulated.

When the WebAssembly framebuffer cannot be allocated (a larger ratio, a zoom),
the previous framebuffer and canvas are kept and the allocation is tried again
on the next frame. `make check-wasm` refuses every request for memory (the ratio
sequences 1 to 5, 1 to 5 to 2 and 2 to 5 to 1, `REFUSED` in
`scripts/check-wasm-memory.py`): the ratio 5 framebuffer is 48 MB, more than the
initial memory, so the page keeps its size and its 32 MiB, and a ratio that fits
is followed again. SDL2 instead draws nothing until `begin_frame` has made the
framebuffer and texture again, which it tries on every frame; the same holds
when an upload or copy fails.
