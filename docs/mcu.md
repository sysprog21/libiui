# Cortex-M4 reference port

`ports/mcu-m4/` is a bare-metal firmware that renders the settings-screen
fixture (`tests/fixture-settings.h`, 16 checkboxes, 4 radios, headings, two
buttons) on a 320x240 RGB565 panel. It is the artifact behind the RAM and code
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
(`tests/mcu-reference.c`, the same fixture drawn directly into one full
framebuffer), runs the firmware under QEMU and fails when:

- the frame the fake display received differs from the host render by more than
  the RGB565 tolerance of the visual suite in more than 0.1% of the pixels (it
  reports the count of pixels that differ at all; today that is 0);
- `.data` + `.bss` + peak stack exceeds 60 KiB (61,440 bytes);
- the context, `iui_min_memory_size()`, exceeds 8 KiB;
- the command storage (commands, clips and text bytes) exceeds 12 KiB;
- the frame overflowed a fixed table (`iui_get_status()` is not OK) or the
  display saw a band out of order;
- a size in `tests/size-budget.txt` grew.

`make size` prints the section sizes of the full image and of a framebuffer-free
image (the core and the fixture with a renderer that draws nothing, 8 KiB
context buffer) and fails on growth over `tests/size-budget.txt`. Both need
`arm-none-eabi-gcc` on the PATH, or in the bin directory named by
`MCU_TOOLCHAIN_BIN` (searched first); `make check-mcu` also needs
`qemu-system-arm`. `make ci-mcu` skips them on a machine that lacks a tool and fails in CI.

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

With the vector font the fixture records 3,844 commands at 320x240 (36 bytes
each, 138 KB), ten times the 12 KiB cap, because every glyph stroke is a path
command. A port that draws text itself records one command per string instead:
60 commands, 2 clips and 613 bytes of text for the same frame. So the firmware
draws text with `ports/port-font.h`. The cost is the look of the text (a fixed
5x7 bitmap font, ASCII only) and the text width the layout sees; the host
reference uses the same font, so the comparison is exact.
