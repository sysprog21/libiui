#!/usr/bin/env python3
"""Compare two bench-raster CSV files.

    bench-raster --csv > a.csv
    bench-raster --csv > b.csv
    bench-compare.py a.csv b.csv [--control c.csv] [--metric SUBSTR] [--scene NAME]

Prints b / a for every numeric metric the two files share, so a value below 1
means b is smaller. Whether that is better depends on the metric: time is
better smaller, and so are callbacks and pixels written. Checksums are
compared for equality, and the exit status is 1 when any differ or when b
lacks one the baseline has. Timing is
noisy: pin both runs alike and repeat them before drawing a conclusion.

The instruction counts (raster_instr, real_instr) are gated: b is slower when
b / a - 1 exceeds --floor. With --control c.csv, a second run of the same
binary as a, the total frame time (real_median_ns) is gated too. The control's
difference from a is the noise the host adds to it, and b is slower only when
b / a - 1 exceeds the larger of --floor and --margin times that noise. The exit
status is 1 for any scene that is slower.
"""

import argparse
import sys


def load(path):
    """Return (config comment lines, {(scene, mode, metric): value})."""
    config, rows = [], {}
    with open(path, encoding="utf-8") as f:
        for lineno, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if line.startswith("#"):
                config.append(line[1:].strip())
                continue
            if not line or line == "scene,mode,metric,value":
                continue
            fields = line.split(",")
            if len(fields) != 4:
                sys.exit(f"{path}:{lineno}: expected scene,mode,metric,value")
            rows[tuple(fields[:3])] = fields[3]
    return config, rows


def ratio(a, b):
    """b / a, or None when it is undefined."""
    if a == 0:
        return 1.0 if b == 0 else None
    return b / a


# Metrics whose growth is a regression; the others are only reported. Times
# are gated against the control's noise. Instruction counts have almost none,
# so the floor gates them with or without a control.
TIMED = ("real_median_ns",)
EXACT = ("raster_instr", "real_instr")


def noise(a, c):
    """Relative difference of the control run from the baseline."""
    r = ratio(a, c)
    return 0.0 if r is None else abs(r - 1)


def slower(a, b, n, margin, floor):
    """True when b exceeds a by more than n, the noise of the metric."""
    r = ratio(a, b)
    if r is None:  # grew from zero
        return True
    # the small term keeps a change of exactly the floor from failing on
    # rounding
    return r - 1 > max(floor, margin * n) + 1e-9


def nonneg(text):
    """argparse type: a finite number that is not negative."""
    v = float(text)
    if not 0 <= v < float("inf"):
        raise argparse.ArgumentTypeError(f"{text} is not a finite, non-negative number")
    return v


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("a", help="baseline CSV")
    ap.add_argument("b", help="CSV to compare with the baseline")
    ap.add_argument("--control", help="second run of the binary that made a")
    ap.add_argument(
        "--margin", type=nonneg, default=2.0, help="times the noise allowed (2)"
    )
    ap.add_argument(
        "--floor", type=nonneg, default=0.01, help="smallest change gated (0.01)"
    )
    ap.add_argument("--metric", help="only metrics containing this text")
    ap.add_argument("--scene", help="only this scene")
    args = ap.parse_args()

    cfg_a, rows_a = load(args.a)
    cfg_b, rows_b = load(args.b)
    rows_c = load(args.control)[1] if args.control else None

    for label, ca, cb in (("a", cfg_a, cfg_b), ("b", cfg_b, cfg_a)):
        for line in ca:
            if line not in cb and not line.startswith(("peak_rss", "timer")):
                print(f"config only in {label}: {line}")

    def selected(k):
        return (not args.metric or args.metric in k[2]) and (
            not args.scene or args.scene == k[0]
        )

    keys = [k for k in rows_a if k in rows_b and selected(k)]
    if not keys:
        sys.exit("no metric in common")

    print(f"{'scene':<10} {'mode':<7} {'metric':<18} {'a':>12} {'b':>12} {'b/a':>8}")
    differing = regressions = 0
    for scene, mode, metric in keys:
        va, vb = rows_a[scene, mode, metric], rows_b[scene, mode, metric]
        if metric == "checksum":
            verdict = "same" if va == vb else "DIFF"
            differing += va != vb
            print(f"{scene:<10} {mode:<7} {metric:<18} {va:>12} {vb:>12} {verdict:>8}")
            continue
        try:
            fa, fb = float(va), float(vb)
        except ValueError:
            continue
        r = ratio(fa, fb)
        text = "n/a" if r is None else f"{r:.3f}"
        note = ""
        gated = metric in EXACT or (metric in TIMED and rows_c is not None)
        if gated:
            n = 0.0
            if metric in TIMED:
                try:
                    n = noise(fa, float(rows_c[scene, mode, metric]))
                except (KeyError, ValueError):
                    sys.exit(f"control has no usable {scene} {mode} {metric}")
            if slower(fa, fb, n, args.margin, args.floor):
                regressions += 1
                note = f"  SLOWER (noise {n:.1%})"
        print(
            f"{scene:<10} {mode:<7} {metric:<18} {fa:>12.6g} {fb:>12.6g} {text:>8}{note}"
        )

    for label, rows, other in (("a", rows_a, rows_b), ("b", rows_b, rows_a)):
        missing = sum(1 for k in rows if k not in other)
        if missing:
            print(f"{missing} metric(s) only in {label} not compared", file=sys.stderr)
    # Only the rows the filters select: a checksum or an instruction count the
    # baseline has and b lacks was not compared, which must not pass
    lost = [k for k in rows_a if k[2] in EXACT and k not in rows_b and selected(k)]
    if lost:
        print(f"{len(lost)} instruction count(s) missing from b", file=sys.stderr)
        regressions += len(lost)
    nosum = [
        k for k in rows_a if k[2] == "checksum" and k not in rows_b and selected(k)
    ]
    if nosum:
        print(f"{len(nosum)} checksum(s) missing from b", file=sys.stderr)
        differing += len(nosum)
    if differing:
        print(f"{differing} checksum(s) differ", file=sys.stderr)
    if regressions:
        print(f"{regressions} metric(s) slower than the noise", file=sys.stderr)
    if differing or regressions:
        sys.exit(1)


if __name__ == "__main__":
    main()
