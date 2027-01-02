#!/usr/bin/env python3
"""Run the WebAssembly example under Node and check its linear memory against
the budget list of docs/capacity.md.

  check-wasm-memory.py --probe .build/wasm/wasm-probe.js

The list after the <!-- wasm-memory-budget --> marker has one line per device
pixel ratio: "- ratio N: framebuffer ..., used ..., budget B" (bytes, with
thousands separators). Each ratio is run by tests/wasm-memory.js and must

  - use no more than its Budget (the top of the heap: static data, stack and
    every allocation)
  - leave the linear memory at the initial size that mk/sources.mk requests
    (-sINITIAL_MEMORY), so that the 32 MiB is the size the page needs

and every Budget must be below that initial size. A budget the measurement
beats by more than a quarter asks to be lowered, so that the list stays the
size the module has.

When the memory cannot grow and a new ratio needs more than the initial size
(the framebuffer of ratio 5 is 48 MB), the allocation is refused: the page must
keep the size it had, present frames at it, stay at the initial memory and
follow a later ratio that fits.

A page whose ratio changes while it runs (a zoom, a move to another display) is
run through each sequence of CHANGES. The port frees its old framebuffer before
it allocates the new one, so after the last change the heap must be no larger
than a page that started at that ratio, and the memory must not have grown
beyond the initial size.
"""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / "docs" / "capacity.md"
MARKER = "<!-- wasm-memory-budget -->"
FRAMES = 60
WIDTH, HEIGHT = 800, 600  # the example's window
RATIOS = (1, 2, 3, 4)
REFUSED_RATIO = 5  # 4000x3000 pixels, 48 MB: more than the initial memory
SLACK = 0.25
# Ratios a page goes through, from the first: growing to the largest one is the
# case that held two framebuffers
CHANGES = ((3, 4), (4, 1, 4), (1, 2, 3, 4))
# Ratios a page goes through when memory cannot grow: the first is the size of
# the page, the second does not fit in the initial memory and is refused, the
# others fit again
REFUSED = ((1, 5), (1, 5, 2), (2, 5, 1))


def initial_memory():
    """-sINITIAL_MEMORY of mk/sources.mk"""
    text = (ROOT / "mk" / "sources.mk").read_text()
    found = re.search(r"-sINITIAL_MEMORY=(\d+)", text)
    if not found:
        sys.exit("check-wasm-memory: mk/sources.mk has no -sINITIAL_MEMORY")
    return int(found.group(1))


def check_doc_initial(text, initial):
    """The document names the initial size the link flags request"""
    if f"`-sINITIAL_MEMORY={initial}`" not in text:
        sys.exit(
            f"check-wasm-memory: {DOC.name} does not state "
            f"`-sINITIAL_MEMORY={initial}`, the size mk/sources.mk requests"
        )


def budgets(text):
    """{ratio: budget bytes} from the list after the marker"""
    if MARKER not in text:
        sys.exit(f"check-wasm-memory: {DOC.name} has no {MARKER}")
    found = re.findall(
        r"^- ratio (\d+): .*, budget ([\d,]+)$", text.split(MARKER, 1)[1], re.M
    )
    rows = {int(r): int(b.replace(",", "")) for r, b in found}
    missing = [r for r in RATIOS if r not in rows]
    if missing:
        sys.exit(f"check-wasm-memory: no budget for ratio(s) {missing}")
    return rows


def measure(probe, ratio, refuse=False):
    """(result, None), or (None, what went wrong); @ratio is a number or a
    sequence of them; @refuse keeps the memory from growing"""
    ratios = ",".join(str(r) for r in ratio) if isinstance(ratio, tuple) else ratio
    done = subprocess.run(
        [
            "node",
            str(ROOT / "tests" / "wasm-memory.js"),
            probe,
            str(FRAMES),
            str(ratios),
        ]
        + (["refuse"] if refuse else []),
        capture_output=True,
        text=True,
    )
    if done.returncode:
        return None, f"ratio {ratio} failed:\n{done.stderr}"
    return json.loads(done.stdout.strip().splitlines()[-1]), None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--probe", required=True, help="the probe module (mk/wasm.mk)")
    args = parser.parse_args(argv)

    initial = initial_memory()
    text = DOC.read_text()
    check_doc_initial(text, initial)
    failures = []
    rows = budgets(text)
    for ratio, budget in sorted(rows.items()):
        if budget >= initial:
            failures.append(f"ratio {ratio}: budget {budget} is not below {initial}")
        got, error = measure(args.probe, ratio)
        if error:
            failures.append(error)
            continue
        used = got["used"]
        print(
            f"ratio {ratio}: used {used:,} of {budget:,} "
            f"({got['width']}x{got['height']}), memory {got['total']:,}"
        )
        if used > budget:
            failures.append(f"ratio {ratio}: uses {used:,}, budget {budget:,}")
        elif used < budget * (1 - SLACK):
            failures.append(
                f"ratio {ratio}: uses {used:,}, far under its budget {budget:,}: "
                "lower the budget in docs/capacity.md"
            )
        if (got["width"], got["height"]) != (WIDTH * ratio, HEIGHT * ratio):
            failures.append(
                f"ratio {ratio}: the framebuffer is {got['width']}x{got['height']}, "
                f"not {WIDTH * ratio}x{HEIGHT * ratio}"
            )
        if got["total"] != initial:
            failures.append(
                f"ratio {ratio}: memory is {got['total']:,}, not the initial {initial:,}"
            )
    for change in CHANGES:
        name = " -> ".join(str(r) for r in change)
        got, error = measure(args.probe, change)
        if error:
            failures.append(error)
            continue
        last = change[-1]
        used = got["used"]
        print(f"ratio {name}: used {used:,}, memory {got['total']:,}")
        if used > rows[last]:
            failures.append(
                f"ratio {name}: uses {used:,}, over the budget {rows[last]:,} of "
                f"ratio {last}: the old framebuffer is still held"
            )
        if got["total"] != initial:
            failures.append(
                f"ratio {name}: memory is {got['total']:,}, not the initial {initial:,}"
            )
        if got["clipped"]:
            failures.append(
                f"ratio {name}: {got['clipped']} frames were not the size of the canvas"
            )
        want = [f"{WIDTH * r}x{HEIGHT * r}" for r in change]
        seen = got["sizes"]
        if seen != want:
            failures.append(
                f"ratio {name}: the frames had the sizes {seen}, not {want}"
            )
    for change in REFUSED:
        name = " -> ".join(str(r) for r in change) + " (memory cannot grow)"
        got, error = measure(args.probe, change, refuse=True)
        if error:
            failures.append(error)
            continue
        print(f"ratio {name}: memory {got['total']:,}, {got['refused']} refused")
        if got["refused"] < FRAMES:
            # One try per frame while the ratio stays: the port tries again
            failures.append(
                f"ratio {name}: {got['refused']} requests were refused, "
                f"fewer than the {FRAMES} frames spent at the ratio"
            )
        if got["total"] != initial:
            failures.append(
                f"ratio {name}: memory is {got['total']:,}, not the initial {initial:,}"
            )
        if got["clipped"]:
            failures.append(
                f"ratio {name}: {got['clipped']} frames were not the size of the canvas"
            )
        # A refused ratio leaves the size of the page as it was
        want = []
        for r in change:
            size = f"{WIDTH * r}x{HEIGHT * r}"
            if r == REFUSED_RATIO:
                continue
            if not want or want[-1] != size:
                want.append(size)
        if got["sizes"] != want:
            failures.append(
                f"ratio {name}: the frames had the sizes {got['sizes']}, not {want}"
            )
    if failures:
        print("\ncheck-wasm-memory: FAILED", file=sys.stderr)
        for failure in failures:
            print(f"  {failure}", file=sys.stderr)
        return 1
    print(f"check-wasm-memory: ok (initial memory {initial:,})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
