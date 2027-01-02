# Benchmarks

`make bench` builds and runs two benchmarks on the same scenes
(`bench-scenes.c`, 480x800): a deterministic set of screens with no input, no
clock and no randomness.

| Program        | Backend                                   | Measures                                  |
|----------------|-------------------------------------------|-------------------------------------------|
| `bench-render` | simulated, with per-call costs            | ink bounds and text cache, modelled saves |
| `bench-raster` | `ports/port-sw.h` into a real framebuffer | UI time, raster time, ops, pixels         |

Scenes: `settings`, `dashboard`, `form`, `dialog`, `mixed`, `table`, `live`
(a dashboard where a scripted subset of widgets changes every frame) and
`vector` (60 arcs and 60 circles; `bench-raster` only).

## bench-raster

```shell
.build/bench/bench-raster                   # tables
.build/bench/bench-raster --csv > run.csv   # scene,mode,metric,value
.build/bench/bench-raster --scene live      # one scene, plus idle/one/full
.build/bench/bench-raster --frames 5000     # at least 200, default 1000
```

Each scene is timed one frame at a time, 1000 frames after 200 warmup frames,
in a fresh context. It is run three times and the run with the median time is
reported, so its p95 belongs to its median.

- **ui**: the same run with a no-op renderer. It sets the same callbacks and
  counts the same calls, but draws nothing. The library measures text with its
  own vector font, so both runs lay out identical frames; the table flags any
  difference in callback counts. **raster** is the real time minus the ui time.
- **Clear**: the framebuffer clear is neither timed nor counted in the pixels
  written.
- **Callbacks** per frame by kind. A `stroke` is one vector-font path stroke,
  and text is made of them. Pixels written are attributed to the callback that
  wrote them; the port's own `pixels_drawn` counter gives the total.
- **Rasterizer calls** per frame: `pixel` (clipped single-pixel calls), `span`
  (horizontal lines, including each row of a fill that is drawn), `fill` (rectangle fills),
  from counters in the raster context. Line strokes write their pixels
  directly, so they count in the pixel total only.
- **chg px%**, `damage_px`: pixels that differ from the previous frame,
  measured by comparing framebuffers, and `bbox_px`, the bounding box of those
  pixels. Neither is assumed.
- **Modes** (live scene): `idle` changes nothing, `one` moves one progress bar,
  `subset` moves two bars and a slider (the `live` row in the scene tables),
  `full` changes every progress bar, slider and switch. `cpu_ns_iter` is the
  median real time per frame. `setup_us` is `iui_init` plus the first frame in a
  fresh context (the fastest of the repeats), apart from steady state.
- **Checksum**: FNV-1a over every measured framebuffer. It is identical
  between runs of the same binary and `--frames`; it may change with the
  compiler or flags.
- **Memory**: the context is `iui_min_memory_size()` bytes and the framebuffer
  480 x 800 x 4 bytes. The process peak RSS (`ru_maxrss`, normalized to KiB;
  it is bytes on macOS) covers everything the process ran. For one scene, run
  `--scene NAME` in a fresh process.
- **Time** is wall time from `CLOCK_MONOTONIC` on whatever core the process
  runs on, so `cpu_ns_iter` and `setup_us` include any time the process is
  descheduled; pin the run (below). The real run also does the pixel
  attribution counts, and it touches the framebuffer, so `raster = real - ui`
  is an estimate, not a profile. The library redraws the whole scene every
  frame, so `idle`, `one` and `full` cost about the same: the modes differ in
  the damage they leave, not in the work.

Every result starts with the build configuration: compiler, flags, whether it
is optimized, the target SIMD ISA (the rasterizer has no SIMD code of its own)
and the timer overhead, which is inside every frame sample.

## Flush simulation

After the timed runs, `bench-raster` feeds each scene's frames to a simulated
display and compares flush policies. The display holds one or two pages of
pixels and counts the bytes copied to it. Each frame the framebuffer is
cleared and the scene is drawn, as in the timed runs. Every policy then copies
a region to the page it is given, and the page that is shown is compared with
the framebuffer: the pixels that differ are stale.

- `full`: the whole frame (the reference; it must never be stale).
- `ink`: this frame's `iui_ink_bounds_get()` rectangle, rounded outward.
- `ink+prev`: the ink bounds of this frame and the previous one, one page.
- `2pg ink+prev` and `2pg ink+2prev`: the same on a two-page display, where a
  page holds what was drawn two frames earlier. The second is the union the
  embedding guide describes; the run exits non-zero if it (or `full`) leaves
  a stale pixel in any scene.
- `damage` and `2pg damage`: the rectangles of the library's damage list
  (`iui_damage_add()`, `iui_damage_get()`), marked as an application that knows
  what it changed would: the 16x16 tiles whose pixels differ from the previous
  frame, and on two pages also those of the frame before. Only these rectangles
  are copied, and the page that is shown must equal the frame byte for byte, or
  the run exits non-zero.

`closing` (a dialog that appears and closes) and `shrinking` (a list that loses
a row per frame) exist only for this simulation; `--scene` takes them, and
they have no timed rows (a run of only these still prints the timed-run
header). Each scene runs 48 frames after 2 full-copy frames
that fill every page, so a policy is judged on its steady behavior.

The transfer is reported as bytes only (plus the stale pixels). Nothing here
times a transport, so any transfer time
derived from the byte counts would be modeled, not measured. In the CSV the
rows have mode `flush` and metrics `bytes POLICY`, `stale_px POLICY` (per
frame) and `stale_frames POLICY`.

## Comparing two runs

```shell
python3 scripts/bench-compare.py before.csv after.csv
python3 scripts/bench-compare.py before.csv after.csv --metric median --scene live
```

It prints `after / before` for each metric, and whether the checksums match.
Timing is not gated by CI.

## Getting stable numbers

- Build optimized (the default configuration is) and do not run under a
  sanitizer.
- Pin the process to one core: `taskset -c 2 .build/bench/bench-raster`.
- Where it is allowed, run it with a real-time priority:
  `sudo chrt -f 50 taskset -c 2 .build/bench/bench-raster`.
- Use the `performance` CPU governor, and leave the machine otherwise idle.
- Repeat a run several times and compare the spread before drawing a
  conclusion, more so for the cases that take a few microseconds. Two CSV files
  from the same binary and the same pinning show how much noise to expect.
- Compare runs from the same machine, the same compiler and the same flags.
