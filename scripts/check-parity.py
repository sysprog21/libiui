#!/usr/bin/env python3
"""Replay every script in tests/replay on each available port and compare.

Each port runs the same scripted input through its own event path and writes
the RGBA bytes of every frame it rendered (before presenting) and one action
log line per frame. The headless ARGB8888 port is the reference:

  sdl2             frames byte-equal, logs identical
  headless-rgb565  logs identical, frames within the RGB565 rule (the
                   tolerance of the visual suite, in at most 0.1% of pixels);
                   the same rule compares the Cortex-M4 firmware's frame
                   (scripts/check-mcu.py)
  wasm             the WebAssembly port under Node (tests/replay-wasm.js): what
                   the browser glue presented, frames byte-equal, logs identical
  wasm-rgb565      the same with an RGB565 framebuffer, frames byte-equal to
                   headless-rgb565 (the rounding is the one rule, so no
                   tolerance), logs identical to headless

A port that cannot run here (no SDL2 development files, no emcc or node for
WebAssembly) is reported as skipped; --require turns that into a failure, so CI
can insist on the ports it has ("wasm" stands for both WebAssembly formats).

Usage: scripts/check-parity.py --build-dir .build/test --cflags "..."
"""

import argparse
import importlib.util
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent


def scene_size():
    """REPLAY_WIDTH and REPLAY_HEIGHT of tests/replay.h"""
    header = (ROOT / "tests" / "replay.h").read_text()
    return tuple(
        int(re.search(rf"#define REPLAY_{d}\s+(\d+)", header).group(1))
        for d in ("WIDTH", "HEIGHT")
    )


SCENE_W, SCENE_H = scene_size()
FRAME_BYTES = SCENE_W * SCENE_H * 4
ROW_BYTES = SCENE_W * 4
# A port the run could not open: replay-main.c exits with this status
UNAVAILABLE = 2
# The share of pixels that may differ by more than the RGB565 tolerance; the
# default of the tolerant visual comparison
RGB565_MAX_DIFF_PERCENT = 0.1

REPLAY_SOURCES = [
    "tests/replay.c",
    "tests/replay-scene.c",
    "tests/replay-main.c",
    "tests/common.c",
]

# name, the port whose frames it is compared with (the logs are always those of
# headless), frames byte-equal to it?
PORTS = [
    ("headless", None, True),
    ("sdl2", "headless", True),
    ("headless-rgb565", "headless", False),
    ("wasm", "headless", True),
    ("wasm-rgb565", "headless-rgb565", True),
]
# A required port that stands for several
REQUIRE_ALSO = {"wasm": ["wasm-rgb565"]}
# The replay programs of mk/wasm.mk (make wasm-replay), by port
WASM_PROGRAMS = {"wasm": "replay-argb.js", "wasm-rgb565": "replay-rgb565.js"}


def rgb565_tolerance():
    """The per-channel tolerance of the RGB565 visual gate, read from
    headless-test.py so that the two never disagree"""
    spec = importlib.util.spec_from_file_location(
        "headless_test", ROOT / "scripts" / "headless-test.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.RGB565_TOLERANCE


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def sdl2_flags():
    """(cflags, libs) of SDL2, or None when it is not installed"""
    for tool in (["sdl2-config"], ["pkg-config", "sdl2"]):
        if shutil.which(tool[0]) is None:
            continue
        flags = [run(tool + [opt]) for opt in ("--cflags", "--libs")]
        if all(f.returncode == 0 for f in flags):
            return shlex.split(flags[0].stdout), shlex.split(flags[1].stdout)
    return None


def wasm_programs(args):
    """{port: path} of the WebAssembly replay programs, or the reason, as a
    string, that they cannot run here"""
    missing = [tool for tool in ("emcc", "node") if shutil.which(tool) is None]
    if missing:
        return {name: f"{' and '.join(missing)} not found" for name in WASM_PROGRAMS}
    if not args.wasm_dir:
        return {name: "no --wasm-dir given" for name in WASM_PROGRAMS}
    found = {}
    for name, program in WASM_PROGRAMS.items():
        path = Path(args.wasm_dir) / program
        if not path.exists():
            sys.exit(f"check-parity: {path} not built (make wasm-replay)")
        found[name] = path
    return found


def build(args, work):
    """Build the replay programs into work/<name>/replay. Returns {port: path}
    with the reason, as a string, for a port that cannot be built here."""
    build_dir = Path(args.build_dir).resolve()
    lib = build_dir / "libiui.a"
    cc = shlex.split(args.cc)
    flags = shlex.split(args.cflags) + [
        f"-I{ROOT / 'include'}",
        f"-I{build_dir}",
        f"-I{ROOT / 'src'}",
        f"-I{ROOT / 'ports'}",
        f"-I{ROOT / 'tests'}",
    ]
    sources = [str(ROOT / s) for s in REPLAY_SOURCES]

    def compile(name, cmd):
        exe = work / name / "replay"
        exe.parent.mkdir(parents=True, exist_ok=True)
        built = run(cc + flags + cmd + ["-lm", "-o", str(exe)])
        if built.returncode:
            sys.exit(f"check-parity: building {name} failed:\n{built.stderr}")
        return exe

    # One program holds both headless formats
    headless = compile(
        "headless", sources + [str(ROOT / "tests/replay-headless.c"), str(lib)]
    )
    exes = {"headless": headless, "headless-rgb565": headless}
    exes.update(wasm_programs(args))

    sdl = sdl2_flags()
    if sdl is None:
        exes["sdl2"] = "SDL2 development files not found"
        return exes
    # The library holds the headless port; SDL brings its own
    objects = work / "objects"
    objects.mkdir(exist_ok=True)
    members = run(["ar", "t", str(lib)]).stdout.split()
    if len(members) != len(set(members)):
        sys.exit("check-parity: two archive members share a name")
    if run(["ar", "x", str(lib)], cwd=objects).returncode:
        sys.exit(f"check-parity: cannot read {lib}")
    (objects / "headless.o").unlink(missing_ok=True)
    exes["sdl2"] = compile(
        "sdl2",
        sdl[0]
        + ["-DREPLAY_SDL2"]
        + sources
        + [str(ROOT / "tests/replay-sdl2.c")]
        + sorted(str(p) for p in objects.glob("*.o"))
        + sdl[1],
    )
    return exes


def replay(exe, port, script, out_dir):
    """Run one script; returns (status, message)"""
    out_dir.mkdir(parents=True, exist_ok=True)
    command = [str(exe), port, str(script), str(out_dir)]
    if exe.suffix == ".js":  # a WebAssembly program, run under node
        command = ["node", str(ROOT / "tests" / "replay-wasm.js")] + command
    done = run(command)
    return done.returncode, (done.stderr or done.stdout).strip()


def compare_frames(ref, got, exact, tolerance):
    """None if the frame files match under the rule, else what differs"""
    for data in (ref, got):
        if not data or len(data) % FRAME_BYTES:
            return f"a frame file holds {len(data)} bytes, not whole frames"
    if len(ref) != len(got):
        return f"{len(ref) // FRAME_BYTES} frames against {len(got) // FRAME_BYTES}"
    if ref == got:
        return None
    if exact:
        at = next(i for i in range(len(ref)) if ref[i] != got[i])
        frame, off = divmod(at, FRAME_BYTES)
        return (
            f"frame {frame} differs at pixel "
            f"({off % ROW_BYTES // 4}, {off // ROW_BYTES}), first of more"
        )
    limit = SCENE_W * SCENE_H * RGB565_MAX_DIFF_PERCENT / 100.0
    for frame in range(len(ref) // FRAME_BYTES):
        base = frame * FRAME_BYTES
        over = 0
        for row in range(SCENE_H):
            a = ref[base + row * ROW_BYTES : base + (row + 1) * ROW_BYTES]
            b = got[base + row * ROW_BYTES : base + (row + 1) * ROW_BYTES]
            if a == b:
                continue
            for x in range(0, ROW_BYTES, 4):
                if a[x : x + 4] != b[x : x + 4] and any(
                    abs(a[x + c] - b[x + c]) > tolerance for c in range(4)
                ):
                    over += 1
        if over > limit:
            return (
                f"frame {frame}: {over} pixels differ by more than {tolerance} "
                f"(limit {limit:.0f})"
            )
    return None


def compare_logs(ref, got):
    """None if the action logs are identical, else the first difference"""
    a, b = ref.splitlines(), got.splitlines()
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return f"log line {i} differs:\n    {x}\n    {y}"
    if len(a) != len(b):
        return f"{len(a)} log lines against {len(b)}"
    if ref != got:
        return "the logs differ in their line endings"
    return None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--build-dir", default=".build/test")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--cflags", default="-std=c99 -O2 -DIUI_MD3_RUNTIME_VALIDATION")
    parser.add_argument("--scripts", default=str(ROOT / "tests" / "replay"))
    parser.add_argument(
        "--require",
        default="",
        help="ports that must run, separated by spaces or commas",
    )
    parser.add_argument(
        "--wasm-dir", help="where make wasm-replay put the WebAssembly programs"
    )
    parser.add_argument("--keep", help="leave the recorded frames and logs here")
    args = parser.parse_args(argv)

    scripts = sorted(Path(args.scripts).glob("*.rpl"))
    if not scripts:
        sys.exit(f"check-parity: no scripts in {args.scripts}")
    if not (Path(args.build_dir) / "libiui.a").exists():
        sys.exit(f"check-parity: {args.build_dir}/libiui.a not found")
    required = set(args.require.replace(",", " ").split())
    for name in sorted(required):
        required.update(REQUIRE_ALSO.get(name, []))
    unknown = required - {name for name, _, _ in PORTS}
    if unknown:
        sys.exit(f"check-parity: unknown port(s) to require: {sorted(unknown)}")

    tolerance = rgb565_tolerance()
    work = Path(args.keep).resolve() if args.keep else Path(tempfile.mkdtemp())
    work.mkdir(exist_ok=True)
    failures = []
    try:
        exes = build(args, work)
        skipped = {n: r for n, r in exes.items() if isinstance(r, str)}
        for name in sorted(required & set(skipped)):
            failures.append(f"{name} is required but was not run: {skipped[name]}")

        for script in scripts:
            ref_dir = work / "out" / script.stem / "headless"
            status, msg = replay(exes["headless"], "headless", script, ref_dir)
            if status:
                failures.append(f"{script.stem}: headless failed: {msg}")
                print(f"{script.stem:10} headless         FAIL  {msg}")
                continue
            recorded = {"headless": (ref_dir / "frames.rgba").read_bytes()}
            ref_log = (ref_dir / "actions.log").read_bytes().decode()
            print(
                f"{script.stem:10} headless         ref   {len(ref_log.splitlines())} frames"
            )
            for name, against, exact in PORTS[1:]:
                exe = exes[name]
                if isinstance(exe, str):
                    continue
                out_dir = work / "out" / script.stem / name
                status, msg = replay(exe, name, script, out_dir)
                if status == UNAVAILABLE:
                    if name in required and name not in skipped:
                        failures.append(f"{script.stem}: {name} unavailable: {msg}")
                    skipped[name] = msg
                    continue
                problem = (msg or f"exit status {status}") if status else None
                if not problem and against not in recorded:
                    problem = f"no {against} frames to compare with"
                if not problem:
                    recorded[name] = (out_dir / "frames.rgba").read_bytes()
                    problem = compare_logs(
                        ref_log, (out_dir / "actions.log").read_bytes().decode()
                    ) or compare_frames(
                        recorded[against], recorded[name], exact, tolerance
                    )
                rule = "exact" if exact else f"within {tolerance}"
                if against != "headless":
                    rule += f" to {against}"
                if problem:
                    failures.append(f"{script.stem}: {name}: {problem}")
                    print(f"{script.stem:10} {name:16} FAIL  {problem}")
                else:
                    print(f"{script.stem:10} {name:16} ok    {rule}, logs identical")
        for name, reason in sorted(skipped.items()):
            print(f"{'-':10} {name:16} skipped: {reason}")
    finally:
        if not args.keep:
            shutil.rmtree(work, ignore_errors=True)

    if failures:
        print("\ncheck-parity: FAILED", file=sys.stderr)
        for f in failures:
            print(f"  {f}", file=sys.stderr)
        return 1
    print("\ncheck-parity: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
