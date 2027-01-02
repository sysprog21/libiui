# Cortex-M4 reference port

`ports/mcu-m4/` is a bare-metal firmware that renders the settings-screen
fixture (`ports/mcu-m4/fixture/settings.h`, 16 checkboxes, 4 radios, headings,
two buttons) on a 320x240 RGB565 panel. It is the artifact behind the RAM and code
size claims in [claim-status.md](claim-status.md), and `make check-mcu` is its
gate.

## How a frame is drawn

1. The UI runs once per frame with a command buffer as its renderer
   (`ports/port-cmd.h`). The frame is recorded, not drawn.
2. The recording is replayed once per band of 20 rows into a 320x20 RGB565
   buffer (`iui_cmdbuf_replay_bands()`), drawn by the shared rasterizer
   (`ports/port-sw.h`). The full frame never exists in RAM.
3. Each finished band goes to a fake display (`ports/mcu-m4/display.c`). It
   checks that bands arrive in order and counts the bytes. For the last frame it
   also writes them to a host file through semihosting, so that the test can
   assemble the frame.

Text uses the 5x7 bitmap font of `ports/port-font.h` (2x2 pixels per dot, a
14-pixel glyph height), not the vector font: see below.

## Pinned target

| | |
|---|---|
| Machine | QEMU `mps2-an386` (Arm MPS2 with the AN386 image), QEMU 8.2 |
| Core | Cortex-M4F: `-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16` |
| Clock | SYSCLK 25 MHz (the value QEMU gives this machine) |
| Toolchain | `arm-none-eabi-gcc` 15.3.1 (Arm GNU Toolchain 15.3.Rel2), `-Os`, `-std=c99`, newlib-nano, `--gc-sections` |
| Configuration | `configs/tiny_defconfig` (2 windows, 32 focusable widgets, 256-byte string buffer, 8 text cache entries, no printf) |
| Memory | code in the 512 KiB window at `0x00000000`, all RAM in the 64 KiB window at `0x20000000` (`ports/mcu-m4/link.ld`) |

The RAM window is 64 KiB, so a build whose `.data` and `.bss` do not fit fails
to link. The gate is tighter than the window: static RAM plus peak stack must
stay within 60 KiB.

## What `make check-mcu` checks

`make check-mcu` builds the firmware and the host reference
(`ports/mcu-m4/fixture/reference.c`, the same fixture drawn directly into one
full framebuffer), runs the firmware under QEMU and fails when:

- the frame the fake display received differs from the host render by more than
  the RGB565 tolerance of the visual suite in more than 0.1% of the pixels (it
  reports the count of pixels that differ at all; today that is 0);
- `.data` + `.bss` + peak stack exceeds 60 KiB (61,440 bytes);
- the context, `iui_min_memory_size()`, exceeds 8 KiB;
- the command storage (commands, clips and text bytes) exceeds 12 KiB;
- the frame overflowed a fixed table (`iui_get_status()` is not OK) or the
  display saw a band out of order;
- a size in `tests/size-budget.txt` grew;
- the formatting probe fails: one program linked with the library's formatter
  and with newlib-nano's integer and floating-point `snprintf()` (a linker
  script with a heap, `ports/mcu-m4/link-probe.ld`, for the two that need one)
  must link, hold only its own formatter's symbols and print the same lines
  (`scripts/check-format-probe.py`, figures in [capacity.md](capacity.md)).

`make size` prints the section sizes of the full image, of a framebuffer-free
image (the core and the fixture with a renderer that draws nothing, 8 KiB
context buffer) and of the replay image (below), and fails on growth over
`tests/size-budget.txt` (one file for all three images). It then prints the
size of the library (`text`, `data`, `bss`, whole archive, tiny preset with
its features) for no module, each module alone with the modules it needs, and
all of them, under the name and version of the toolchain that measured it.
`make size-cost` is the per-symbol table. `make size` needs
`arm-none-eabi-gcc` on the PATH, or in the bin directory named by
`MCU_TOOLCHAIN_BIN` (searched first); `make check-mcu` also needs
`qemu-system-arm`. `make ci-mcu` skips them on a machine that lacks a tool and fails in CI.
`make check-mcu` also prints these tables and checks every row and column of
them (`scripts/test-check-mcu.py`): flash and RAM against the section sizes,
the headroom against the limits, the toolchain version line, and one row each
for the core alone, every module and all of them.

The peak stack is measured: the startup code paints the free RAM and the run
reads how far the paint was overwritten (a frame that reserves stack and leaves
its low end untouched would be under-counted). No interrupt is enabled (SysTick is
polled), so there is no interrupt stack to measure.

## Time

QEMU does not model cycles. The run uses `-icount shift=0`, which advances
virtual time by one nanosecond per instruction, and reads SysTick, which counts
25 MHz ticks of that time: one tick is 40 instructions. The report gives
instructions per frame (median, p95, max over 16 frames), not cycles; a Cortex-M4
takes one or more cycles per instruction, so the real frame time on a part is at
least the instruction count divided by the clock. The fixture has no input, so
every frame costs the same and the p95 equals the median to within one tick.
The display transfer is reported separately as bytes per frame (153,600) and
bands; the cost of the handoff inside the firmware is a few instructions per
band because the fake display keeps nothing.

## Command storage and text

With the vector font and a recorder without the vector-text hook the fixture
records 3,844 commands at 320x240 (36 bytes each, 138 KB), ten times the 12 KiB
cap, because every glyph stroke is a path command. A port that draws text itself
records one command per string instead: 60 commands, 2 clips and 613 bytes of
text for the same frame. The hook of `iui_cmdbuf_renderer_ext()` records vector
text the same way, but a replay then needs the library's glyph emitter and the
image grows by a little flash. The firmware keeps raster text: it
draws text with `ports/port-font.h`. The cost is the look of the text (a fixed
5x7 bitmap font, ASCII only) and the text width the layout sees; the host
reference uses the same font, so the comparison is exact.

## Replay on the firmware

`make check-parity` also runs the replay scripts of [replay.md](replay.md) on
a third image, `mcu-replay.elf` (`ports/mcu-m4/replay.c`, built by
`make mcu-replay`), and compares its frames with `headless-rgb565` byte for
byte and its action logs with headless. The image is separate from the full one,
so the budgets of the full and minimal images do not move. The differences from
`main.c`:

- **Vector text.** The replay scene is compared with headless, which draws the
  vector font, so the firmware does too. The command buffer cannot hold that
  (3,844 commands for the settings fixture, see above), and a 320x360 RGB565
  frame is 225 KiB, so neither a frame buffer nor a recording fits in 64 KiB.
- **One frame, one run per band.** For each of the 18 bands of 20 rows the
  firmware draws the scene again straight into the band buffer. Before the first
  pass it saves the context (4,920 bytes) and the scene's state
  (`replay_scene_state()`), and before every later pass it puts both back, so
  every pass sees the frame's input once and all passes end in the same state.
  The last pass's state carries into the next frame. The cost is the instruction
  count of the frame, about 7 to 12 million instructions for the scenes
  (`docs/replay.md`); the scene formats its log line once, after the last pass.
- **No printf.** The scene formats the action log with the library's own
  formatter (`iui_format`, `iui_format_float`), so this image links no `printf`
  and needs no heap, as the other images. The library is unchanged.
- **Input and output through semihosting.** The script is read from
  `script.bin`; `frames.rgba`, `actions.log` and `insns.log` are written
  beside it. The writes are not part of the instruction count.

Sizes (`tests/size-budget.txt`): with the distro `arm-none-eabi-gcc` 13.2, which
builds a bigger image than the Arm GNU Toolchain 15.3, `replay.flash` is
80,272 B of 80,400 B and `replay.ram` is 32,088 B of 32,200 B (`make check-docs`
compares these with the budget file); `scripts/check-parity.py` adds the peak
stack of the replay run and holds the total to the 60 KiB limit. The 20-row band
is 12,800 B, the context and its
saved copy are 8 KiB each.
