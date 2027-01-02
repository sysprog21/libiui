#!/usr/bin/env python3
"""Run the Cortex-M4 reference port in QEMU and check its budgets.

  check-mcu.py --build-dir DIR run     run the full image, compare its frame with
                                       the host render and gate the budgets
  check-mcu.py --build-dir DIR size    section sizes of the images against
                                       tests/size-budget.txt

The full image renders the settings fixture at 320x240 into RGB565 bands from a
command buffer and sends them to a fake display; the last frame is written to a
host file. ports/mcu-m4/fixture/reference.c draws the same frames directly on
the host.
The frames must match within the RGB565 rule of the visual suite; the run fails
when static RAM plus peak stack, the context or the command storage exceed
their budget, or a size in tests/size-budget.txt grows.

The board is pinned: QEMU machine mps2-an386 (Cortex-M4F, 25 MHz SYSCLK),
started with -icount shift=0 so that a SysTick tick is a fixed number of
instructions. See docs/mcu.md.
"""

import argparse
import functools
import importlib.util
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent

MACHINE = "mps2-an386"
CPU = "cortex-m4"
SYSCLK_HZ = 25_000_000
# -icount shift=0 advances virtual time one nanosecond per instruction, and
# SysTick counts SYSCLK ticks of virtual time
INSN_PER_TICK = 1_000_000_000 // SYSCLK_HZ
TIMEOUT_S = 120
RGB565_MAX_DIFF_PERCENT = 0.1


# What the firmware reports that the gates read: a missing one fails the run
REQUIRED_KEYS = (
    "frames",
    "context_bytes",
    "command_bytes",
    "cmd_peak",
    "dropped",
    "display_frames",
    "display_bad",
    "stack_peak",
    "stack_free",
    "render_ticks_p95",
)


def rgb565_tolerance():
    """The per-channel tolerance of the RGB565 visual gate, read from
    headless-test.py so that the two never disagree"""
    spec = importlib.util.spec_from_file_location(
        "headless_test", ROOT / "scripts" / "headless-test.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.RGB565_TOLERANCE


@functools.lru_cache(maxsize=None)
def header_text():
    return (ROOT / "ports" / "mcu-m4" / "frame.h").read_text()


def header_value(name):
    """A number #defined in ports/mcu-m4/frame.h"""
    text = header_text()
    return int(re.search(rf"#define {name}\s+(\d+)", text).group(1))


def section_sizes(size_tool, elf):
    """(text, data, bss) of an image: the Berkeley output of the size tool.
    Flash holds text and the initial values of data; RAM holds data and bss."""
    out = subprocess.run(
        [size_tool, str(elf)], capture_output=True, text=True, check=True
    ).stdout.splitlines()
    text, data, bss = (int(v) for v in out[1].split()[:3])
    return {"text": text, "data": data, "bss": bss}


def read_budget():
    """{"image.metric": limit} from tests/size-budget.txt"""
    budget = {}
    for line in (ROOT / "tests" / "size-budget.txt").read_text().splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            key, limit = line.split()
            budget[key] = int(limit)
    return budget


def run_qemu(qemu, elf, workdir):
    """Run the image; returns (key=value dict, console text, exit status)"""
    cmd = [
        qemu,
        "-machine",
        MACHINE,
        "-cpu",
        CPU,
        "-nographic",
        "-monitor",
        "none",
        "-serial",
        "none",
        "-icount",
        "shift=0",
        "-semihosting-config",
        "enable=on,target=native",
        "-kernel",
        str(elf),
    ]
    try:
        proc = subprocess.run(
            cmd, cwd=workdir, capture_output=True, text=True, timeout=TIMEOUT_S
        )
    except subprocess.TimeoutExpired:
        sys.exit(f"check-mcu: {elf.name} did not finish in {TIMEOUT_S} s")
    # Semihosting console output comes out on stderr
    console = proc.stdout + proc.stderr
    values = {}
    for line in console.splitlines():
        if "=" in line:
            key, _, value = line.partition("=")
            values[key.strip()] = value.strip()
    return values, console, proc.returncode


def decode565(pixel):
    """The 8-bit channels of an RGB565 pixel (bit replication)"""
    r, g, b = pixel >> 11 & 31, pixel >> 5 & 63, pixel & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def compare_frames(got, ref, tolerance):
    """(pixels that differ, pixels over the tolerance, total pixels)"""
    differ = over = 0
    n = len(ref) // 2
    if got == ref:
        return 0, 0, n
    pixels = struct.unpack(f"<{n}H", got), struct.unpack(f"<{n}H", ref)
    for a, b in zip(*pixels):
        if a == b:
            continue
        differ += 1
        if any(abs(x - y) > tolerance for x, y in zip(decode565(a), decode565(b))):
            over += 1
    return differ, over, n


def size_rows(sizes, budget):
    """Table rows and failures of the size gate: image, metric, value, limit"""
    rows, failures = [], []
    for image, s in sizes.items():
        for metric, value in (
            ("flash", s["text"] + s["data"]),
            ("ram", s["data"] + s["bss"]),
        ):
            key = f"{image}.{metric}"
            limit = budget.get(key)
            rows.append((image, metric, value, limit))
            if limit is None:
                failures.append(f"{key} has no line in tests/size-budget.txt")
            elif value > limit:
                failures.append(f"{key} is {value} B, over its budget of {limit} B")
    return rows, failures


def print_size_table(sizes, rows):
    print(
        "Sizes from the arm-none-eabi toolchain (-Os, Cortex-M4F, tiny preset), "
        "bytes:"
    )
    print(f"  {'image':8} {'.text':>8} {'.data':>7} {'.bss':>7}   flash = text + data")
    for image, s in sizes.items():
        print(
            f"  {image:8} {s['text']:8d} {s['data']:7d} {s['bss']:7d}   "
            f"{s['text'] + s['data']}"
        )
    print("Against tests/size-budget.txt:")
    for image, metric, value, limit in rows:
        if limit is None:
            print(f"  {image}.{metric:5} {value:8d}  (no budget)")
        else:
            print(
                f"  {image}.{metric:5} {value:8d} of {limit:8d}  "
                f"(headroom {limit - value})"
            )


def measure_images(args):
    build = Path(args.build_dir).resolve()
    return {
        "minimal": section_sizes(args.size_tool, build / "mcu-minimal.elf"),
        "full": section_sizes(args.size_tool, build / "mcu-m4.elf"),
        "replay": section_sizes(args.size_tool, build / "mcu-replay.elf"),
    }


def cmd_size(args):
    sizes = measure_images(args)
    rows, failures = size_rows(sizes, read_budget())
    print_size_table(sizes, rows)
    for f in failures:
        print(f"check-mcu: {f}", file=sys.stderr)
    return 1 if failures else 0


def cmd_run(args):
    build = Path(args.build_dir).resolve()
    sizes = measure_images(args)
    full = sizes["full"]
    failures = []

    with tempfile.TemporaryDirectory() as work:
        values, console, status = run_qemu(args.qemu, build / "mcu-m4.elf", work)
        if values.get("result") != "ok" or status != 0:
            print(console, file=sys.stderr)
            failures.append(
                f"the firmware did not finish with result=ok (exit status {status})"
            )
        missing = [k for k in REQUIRED_KEYS if k not in values]
        if missing:
            failures.append(f"the firmware did not report {', '.join(missing)}")
        _, _, min_status = run_qemu(args.qemu, build / "mcu-minimal.elf", work)
        if min_status != 0:
            failures.append(f"the minimal image exited with status {min_status}")
        capture = Path(work) / "mcu-frame.rgb565"
        ref = Path(work) / "reference.rgb565"
        made = subprocess.run([str(build / "mcu-reference"), str(ref)])
        if made.returncode != 0:
            failures.append(f"mcu-reference exited with status {made.returncode}")
        got = capture.read_bytes() if capture.exists() else b""
        want = ref.read_bytes() if ref.exists() else b""

    n = lambda key: int(values.get(key, 0))
    width, height = header_value("MCU_SCREEN_W"), header_value("MCU_SCREEN_H")
    static = full["data"] + full["bss"]
    peak = n("stack_peak")
    total = static + peak

    # The frame
    if len(got) != len(want) or len(want) != width * height * 2:
        failures.append(
            f"the display received {len(got)} B of the frame, the reference "
            f"{len(want)} B, expected {width * height * 2} B"
        )
        differ = over = 0
        pixels = width * height
    else:
        tolerance = rgb565_tolerance()
        differ, over, pixels = compare_frames(got, want, tolerance)
        if over > pixels * RGB565_MAX_DIFF_PERCENT / 100:
            failures.append(
                f"{over} pixels differ from the headless render by more than "
                f"{tolerance} per channel (limit {RGB565_MAX_DIFF_PERCENT}%)"
            )

    # The budgets
    memory_budget = header_value("MCU_BUDGET_MEMORY")
    if total > memory_budget:
        failures.append(
            f"static RAM {static} B + peak stack {peak} B = {total} B "
            f"exceeds {memory_budget} B"
        )
    context_budget = header_value("MCU_BUDGET_CONTEXT")
    command_budget = header_value("MCU_BUDGET_COMMANDS")
    if not n("context_bytes") or n("context_bytes") > context_budget:
        failures.append(
            f"context {n('context_bytes')} B is not within {context_budget} B"
        )
    if not n("command_bytes") or n("command_bytes") > command_budget:
        failures.append(
            f"command storage {n('command_bytes')} B is not within {command_budget} B"
        )
    if n("dropped") or n("status"):
        failures.append(
            f"the frame overflowed a fixed table (status {n('status')}, "
            f"detail {n('status_detail')}, {n('dropped')} commands dropped)"
        )
    if n("display_bad") or n("display_frames") != n("frames"):
        failures.append(
            f"the display got {n('display_frames')} of {n('frames')} frames, "
            f"{n('display_bad')} bad bands"
        )
    if peak >= n("stack_free"):
        failures.append("the stack used all the RAM left after .bss")

    size_rows_, size_failures = size_rows(sizes, read_budget())
    failures += size_failures

    print(f"Board: QEMU {MACHINE}, {CPU}, SYSCLK {SYSCLK_HZ // 1_000_000} MHz")
    print(f"Frame: {width}x{height} RGB565 in {n('band_rows')}-row bands")
    print(
        f"  compared with the headless render: {differ} of {pixels} pixels differ, "
        f"{over} beyond the RGB565 tolerance"
    )
    print_size_table(sizes, size_rows_)
    print("Memory, bytes:")
    print(
        f"  static RAM    {static:6d}  (.data {full['data']} + .bss {full['bss']}; "
        f"band {n('band_bytes')}, context buffer {n('context_budget')}, "
        f"command storage {n('command_bytes')})"
    )
    print(
        f"  peak stack    {peak:6d}  (of {n('stack_free')} free; interrupts: none "
        f"enabled, {n('irq_stack')})"
    )
    print(f"  total         {total:6d}  (budget {memory_budget})")
    print(f"  context       {n('context_bytes'):6d}  (budget {context_budget})")
    print(
        f"  command store {n('command_bytes'):6d}  (budget {command_budget}; "
        f"peak {n('cmd_peak')} of {n('cmd_capacity')} commands, "
        f"{n('clip_peak')} of {n('clip_capacity')} clips, "
        f"{n('text_peak')} of {n('text_capacity')} text bytes)"
    )
    frames = n("frames")
    print(f"Time per frame over {frames} frames (instruction count, not cycles):")
    for label, key in (
        ("median", "render_ticks_median"),
        ("p95", "render_ticks_p95"),
        ("max", "render_ticks_max"),
    ):
        print(
            f"  render {label:6} {n(key) * INSN_PER_TICK:>10d} instructions "
            f"({n(key)} SysTick ticks)"
        )
    print(
        f"  display handoff {n('display_ticks_median') * INSN_PER_TICK:>10d} "
        f"instructions (median); {n('display_bytes_per_frame')} B per frame, "
        f"{n('display_bands')} bands over {n('display_frames')} frames"
    )

    for f in failures:
        print(f"check-mcu: {f}", file=sys.stderr)
    if not failures:
        print("check-mcu: OK")
    return 1 if failures else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("command", choices=("run", "size"))
    ap.add_argument("--build-dir", required=True)
    ap.add_argument("--size-tool", default="arm-none-eabi-size")
    ap.add_argument("--qemu", default="qemu-system-arm")
    args = ap.parse_args()
    return {"run": cmd_run, "size": cmd_size}[args.command](args)


if __name__ == "__main__":
    sys.exit(main())
