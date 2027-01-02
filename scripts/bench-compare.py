#!/usr/bin/env python3
"""Compare two bench-raster CSV files.

    bench-raster --csv > a.csv
    bench-raster --csv > b.csv
    bench-compare.py a.csv b.csv [--metric SUBSTR] [--scene NAME]

Prints b / a for every numeric metric the two files share, so a value below 1
means b is smaller. Whether that is better depends on the metric: time is
better smaller, and so are callbacks and pixels written. Checksums are
compared for equality, and the exit status is 1 when any differ. Timing is noisy: pin both runs alike and repeat them
before drawing a conclusion.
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


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("a", help="baseline CSV")
    ap.add_argument("b", help="CSV to compare with the baseline")
    ap.add_argument("--metric", help="only metrics containing this text")
    ap.add_argument("--scene", help="only this scene")
    args = ap.parse_args()

    cfg_a, rows_a = load(args.a)
    cfg_b, rows_b = load(args.b)

    for label, ca, cb in (("a", cfg_a, cfg_b), ("b", cfg_b, cfg_a)):
        for line in ca:
            if line not in cb and not line.startswith(("peak_rss", "timer")):
                print(f"config only in {label}: {line}")

    keys = [
        k
        for k in rows_a
        if k in rows_b
        and (not args.metric or args.metric in k[2])
        and (not args.scene or args.scene == k[0])
    ]
    if not keys:
        sys.exit("no metric in common")

    print(f"{'scene':<10} {'mode':<7} {'metric':<18} {'a':>12} {'b':>12} {'b/a':>8}")
    differing = 0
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
        print(f"{scene:<10} {mode:<7} {metric:<18} {fa:>12.6g} {fb:>12.6g} {text:>8}")

    for label, rows, other in (("a", rows_a, rows_b), ("b", rows_b, rows_a)):
        missing = sum(1 for k in rows if k not in other)
        if missing:
            print(f"{missing} metric(s) only in {label} not compared", file=sys.stderr)
    if differing:
        print(f"{differing} checksum(s) differ", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
