#!/usr/bin/env python3
"""Check the three formatters a Cortex-M4 image can link against each other.

ports/mcu-m4/format-probe.c is linked three times (make check-mcu builds them
with ports/mcu-m4/link-probe.ld, a linker script with the heap newlib needs; the
production link.ld stays without one): with the library's formatter, with
newlib-nano's integer snprintf() and with newlib-nano's floating-point one.
This script fails unless

- the three images linked,
- each holds the formatter symbols it is meant to and none of another's, and
- the lines they print in QEMU agree: the integer, character and string lines
  among all three, the floating-point lines between the library's formatter and
  newlib's with -u _printf_float.

The sizes are printed for docs/capacity.md; they are not gated.
"""

import argparse
import importlib.util
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# image -> (symbols it links, symbols that would mean another formatter)
SYMBOLS = {
    "probe-builtin": (
        {"iui_format"},
        {"snprintf", "_svfprintf_r", "_printf_i", "_dtoa_r", "_printf_float"},
    ),
    "probe-newlib": (
        {"snprintf", "_svfprintf_r", "_printf_i"},
        {"iui_format", "_dtoa_r", "_printf_float"},
    ),
    "probe-newlib-float": (
        {"snprintf", "_svfprintf_r", "_printf_i", "_dtoa_r", "_printf_float"},
        {"iui_format"},
    ),
}

LABELS = {
    "probe-builtin": "built-in formatter",
    "probe-newlib": "newlib-nano, integers",
    "probe-newlib-float": "newlib-nano, -u _printf_float",
}


def load_check_mcu():
    """scripts/check-mcu.py (its name is not importable) for its QEMU runner"""
    spec = importlib.util.spec_from_file_location(
        "check_mcu", ROOT / "scripts" / "check-mcu.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


# Lines every probe prints once, and the `real` lines of the builds that format
# floating point
COMMON_KINDS = ("int ", "uint ", "long ", "text ")
REAL_LINES = 5


def symbols(prefix, elf):
    """The names the image defines: an undefined or weak-undefined reference
    (nm types U, w, v) is not code the link kept"""
    out = subprocess.run(
        [f"{prefix}nm", str(elf)], capture_output=True, text=True, check=True
    ).stdout
    names = set()
    for line in out.splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[1] not in ("U", "w", "v"):
            names.add(fields[2])
    return names


def printed_lines(console):
    """What the probe printed before `result=ok`: (common lines, real lines)"""
    lines = [line for line in console.splitlines() if not line.startswith("result=")]
    real = [line for line in lines if line.startswith("real ")]
    other = [line for line in lines if line.startswith(COMMON_KINDS)]
    return other, real


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--build-dir", required=True)
    ap.add_argument("--tool-prefix", default="arm-none-eabi-")
    ap.add_argument("--qemu", default="qemu-system-arm")
    args = ap.parse_args()

    mcu = load_check_mcu()
    build = Path(args.build_dir).resolve()
    failures = []
    sizes = {}
    output = {}

    with tempfile.TemporaryDirectory() as work:
        for name, (wanted, unwanted) in SYMBOLS.items():
            elf = build / f"{name}.elf"
            if not elf.exists():
                failures.append(f"{elf.name} did not link")
                continue
            have = symbols(args.tool_prefix, elf)
            for sym in sorted(wanted - have):
                failures.append(f"{name}: {sym} is missing from the image")
            for sym in sorted(unwanted & have):
                failures.append(f"{name}: {sym} belongs to another formatter")
            sizes[name] = mcu.section_sizes(f"{args.tool_prefix}size", elf)
            values, console, status = mcu.run_qemu(args.qemu, elf, work)
            if values.get("result") != "ok" or status != 0:
                failures.append(
                    f"{name} did not finish with result=ok (exit status {status})"
                )
            output[name] = printed_lines(console)

    # Every line the probe prints has to have come out, or a comparison of what
    # is left would pass with cases missing
    for name, (common, real) in output.items():
        kinds = [line.split(" ", 1)[0] + " " for line in common]
        if kinds != list(COMMON_KINDS):
            failures.append(f"{name} printed the lines {kinds}, not {COMMON_KINDS}")
        want_real = 0 if name == "probe-newlib" else REAL_LINES
        if len(real) != want_real:
            failures.append(f"{name} printed {len(real)} real lines, not {want_real}")

    builtin = output.get("probe-builtin")
    if builtin:
        for name in ("probe-newlib", "probe-newlib-float"):
            if name in output and output[name][0] != builtin[0]:
                failures.append(
                    f"{name} prints other integer or string lines than the "
                    f"built-in formatter:\n  {output[name][0]}\n  {builtin[0]}"
                )
        if not builtin[0] or not builtin[1]:
            failures.append("the built-in formatter printed no lines to compare")
        floats = output.get("probe-newlib-float")
        if floats and floats[1] != builtin[1]:
            failures.append(
                "the floating-point lines differ between the built-in formatter "
                f"and newlib:\n  {builtin[1]}\n  {floats[1]}"
            )

    if sizes:
        base = sizes.get("probe-builtin")
        print("  formatter                     text+data   vs built-in")
        for name, size in sizes.items():
            flash = size["text"] + size["data"]
            delta = (
                ""
                if base is None or size is base
                else (f"{flash - base['text'] - base['data']:+d}")
            )
            print(f"  {LABELS[name]:<28} {flash:>9}   {delta:>9}")

    for f in failures:
        print(f"check-format-probe: {f}", file=sys.stderr)
    if not failures:
        print("check-format-probe: OK")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
