#!/usr/bin/env python3
"""Run every script of tests/replay on the WebAssembly port under Node.

  check-wasm-replay.py --argb .build/wasm/replay-argb.js \
                       --rgb565 .build/wasm/replay-rgb565.js [--flood-only]

The replay programs (mk/wasm.mk) load the module, open the port, feed the
script's events through the glue of assets/web/iui-wasm.js and record the
framebuffer the glue presented after each frame, as for every other port
(docs/replay.md). This check only looks at what came out: one frame and one log
line per `step`, frames of the scene's size that are not blank, and a scene that
changes when the script acts on it. Comparing the frames with the other ports
is scripts/check-parity.py, which runs the scenes again: --flood-only leaves the
scenes to it (CI runs them once) and checks only that a full key queue fails the
run.
"""

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent


def frame_bytes():
    header = (ROOT / "tests" / "replay.h").read_text()
    w, h = (
        int(re.search(rf"#define REPLAY_{d}\s+(\d+)", header).group(1))
        for d in ("WIDTH", "HEIGHT")
    )
    return w * h * 4


def queue_size():
    header = (ROOT / "ports" / "port.h").read_text()
    return int(re.search(r"#define IUI_PORT_KEY_QUEUE_SIZE\s+(\d+)", header).group(1))


QUEUE_SIZE = queue_size()


def steps(script):
    """How many frames a script runs: its `step` lines"""
    return sum(
        1
        for line in script.read_text().splitlines()
        if line.split("#")[0].split()[:1] == ["step"]
    )


def run(module, adapter, script, out):
    done = subprocess.run(
        [
            "node",
            str(ROOT / "tests" / "replay-wasm.js"),
            module,
            adapter,
            str(script),
            str(out),
        ],
        capture_output=True,
        text=True,
    )
    return done.returncode, (done.stderr or done.stdout).strip()


def first_blank(data, size, count):
    """Index of the first of the count frames of size bytes that holds fewer
    than two distinct pixels, or None"""
    for n in range(count):
        frame = data[n * size : (n + 1) * size]
        if len({frame[i : i + 4] for i in range(0, size, 4)}) < 2:
            return n
    return None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--argb", required=True)
    parser.add_argument("--rgb565", required=True)
    parser.add_argument(
        "--flood-only",
        action="store_true",
        help="skip the scenes, which check-parity.py runs",
    )
    parser.add_argument("--scripts", default=str(ROOT / "tests" / "replay"))
    args = parser.parse_args(argv)

    scripts = sorted(Path(args.scripts).glob("*.rpl"))
    if not scripts:
        sys.exit(f"check-wasm-replay: no scripts in {args.scripts}")
    size = frame_bytes()
    failures = []
    with tempfile.TemporaryDirectory() as work:
        runs = (
            ()
            if args.flood_only
            else (("wasm", args.argb), ("wasm-rgb565", args.rgb565))
        )
        for adapter, module in runs:
            for script in scripts:
                out = Path(work) / adapter / script.stem
                out.mkdir(parents=True)
                status, message = run(module, adapter, script, out)
                name = f"{script.stem}: {adapter}"
                if status:
                    failures.append(f"{name}: exit status {status}: {message}")
                    continue
                data = (out / "frames.rgba").read_bytes()
                log = (out / "actions.log").read_text().splitlines()
                count = steps(script)
                if not count:
                    failures.append(f"{name}: the script has no step")
                elif len(data) != count * size or len(log) != count:
                    failures.append(
                        f"{name}: {len(data)} frame bytes and {len(log)} log lines "
                        f"for {count} steps"
                    )
                elif (blank := first_blank(data, size, count)) is not None:
                    failures.append(f"{name}: frame {blank} is blank")
                elif count > 1 and data[:size] * count == data:
                    failures.append(f"{name}: no frame differs from the first")
                else:
                    print(f"{name:28} ok    {count} frames")
        # The port's queue has room for IUI_PORT_KEY_QUEUE_SIZE keys: one more
        # is dropped, and the run must fail rather than lose it unseen
        flood = Path(work) / "flood.rpl"
        flood.write_text("key tab\n" * (QUEUE_SIZE + 1) + "step\n")
        (Path(work) / "flood").mkdir()
        status, message = run(args.argb, "wasm", flood, Path(work) / "flood")
        if status != 1 or "dropped" not in message:
            failures.append(
                f"a full key queue did not fail the run: {status} {message}"
            )
        else:
            print(f"{'full key queue':28} ok    the run fails")
    if failures:
        print("\ncheck-wasm-replay: FAILED", file=sys.stderr)
        for failure in failures:
            print(f"  {failure}", file=sys.stderr)
        return 1
    print("check-wasm-replay: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
