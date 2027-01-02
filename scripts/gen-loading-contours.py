#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""
Generate src/loading-contours.inc: the cubic outlines the loading indicator
morphs between.

Each of the seven shapes of docs/shape-contract.md is built as a rounded
polygon from its seeds: a corner of rounding r is cut back along both edges
and replaced by one cubic arc, an edge is a straight cubic, and where the
cuts of two neighboring corners do not fit on their edge they share it in
proportion. The outlines are then paired for each step of the sequence (the
last shape back to the first included): their corners are matched in order
around the middle, convex with convex and concave with concave, each outline
is cut at the boundaries of the other's cubics (positions carried over through
the matched corners), and both sides of a step end up with the same number of
cubics, each pairing one cubic of the first shape with one of the second.

Output: per step the number of cubics, then the first shape's start point and
cubics and the second shape's, as integers in units of 1/4096 of the radius
that holds every outline, the middle at the origin, each stored as the
difference from a straight-line guess from the two values before it and packed
into as few bytes as it takes (see the table). A cubic is stored as its two
control points and its end point (its start is the previous end).

Usage: gen-loading-contours.py [--check] [--outdir DIR]

The table is committed; --check fails when it differs from what the script
writes.
"""

import argparse
import math
import re
import sys
from itertools import accumulate
from pathlib import Path

UNIT = 4096  # one radius
OUTPUT = "src/loading-contours.inc"
TAU = 2 * math.pi

# What leaving a corner of one outline unmatched costs, in radians of turn
SKIP_COST = 0.3


def rot(p, a, c=(0.5, 0.5)):
    x, y = p[0] - c[0], p[1] - c[1]
    ca, sa = math.cos(a), math.sin(a)
    return (c[0] + x * ca - y * sa, c[1] + x * sa + y * ca)


def unit(v):
    n = math.hypot(*v)
    return (v[0] / n, v[1] / n)


def lerp(a, b, t):
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


def wrap(a):
    """The angle a in [-pi, pi)"""
    return (a + math.pi) % TAU - math.pi


def angle_of(p):
    return math.atan2(p[1] - 0.5, p[0] - 0.5)


def area(points):
    return sum(
        points[i][0] * points[(i + 1) % len(points)][1]
        - points[(i + 1) % len(points)][0] * points[i][1]
        for i in range(len(points))
    )


def rounded_polygon(verts):
    """The cubics of the polygon of (x, y, rounding) vertices, and its
    corners as (cubic index or None for a sharp vertex, point, convex)"""
    n = len(verts)
    pts = [(v[0], v[1]) for v in verts]
    sign = 1 if area(pts) > 0 else -1
    back, fwd, cut, cross = [], [], [], []
    for i in range(n):
        p0, p1, p2 = pts[i - 1], pts[i], pts[(i + 1) % n]
        a = unit((p0[0] - p1[0], p0[1] - p1[1]))
        b = unit((p2[0] - p1[0], p2[1] - p1[1]))
        back.append(a)
        fwd.append(b)
        cs = a[0] * b[0] + a[1] * b[1]
        sn = math.sqrt(max(0.0, 1 - cs * cs))
        cut.append(verts[i][2] * (cs + 1) / sn if sn > 1e-3 else 0.0)
        cross.append(a[0] * b[1] - a[1] * b[0])
    eff = list(cut)
    for i in range(n):
        j = (i + 1) % n
        room = math.dist(pts[i], pts[j])
        both = cut[i] + cut[j]
        if both > room > 0:
            eff[i] = min(eff[i], cut[i] * room / both)
            eff[j] = min(eff[j], cut[j] * room / both)
    enter = [
        (pts[i][0] + back[i][0] * eff[i], pts[i][1] + back[i][1] * eff[i])
        for i in range(n)
    ]
    leave = [
        (pts[i][0] + fwd[i][0] * eff[i], pts[i][1] + fwd[i][1] * eff[i])
        for i in range(n)
    ]
    cubics, corners = [], []
    for i in range(n):
        j = (i + 1) % n
        a, b = leave[i], enter[j]
        cubics.append((a, lerp(a, b, 1 / 3), lerp(a, b, 2 / 3), b))
        convex = cross[j] * sign < 0
        if eff[j] > 1e-9 and verts[j][2] > 0:
            cs = back[j][0] * fwd[j][0] + back[j][1] * fwd[j][1]
            theta = math.acos(max(-1.0, min(1.0, cs)))  # between the edges
            radius = eff[j] * math.tan(theta / 2)
            h = 4 / 3 * math.tan((math.pi - theta) / 4) * radius
            a, b = enter[j], leave[j]
            cubics.append(
                (
                    a,
                    (a[0] - back[j][0] * h, a[1] - back[j][1] * h),
                    (b[0] - fwd[j][0] * h, b[1] - fwd[j][1] * h),
                    b,
                )
            )
            corners.append((len(cubics) - 1, None, convex))
        else:
            corners.append((None, pts[j], convex))
    return cubics, corners


def bez(c, t):
    s = 1 - t
    return tuple(
        s * s * s * c[0][k]
        + 3 * s * s * t * c[1][k]
        + 3 * s * t * t * c[2][k]
        + t * t * t * c[3][k]
        for k in range(2)
    )


def split(c, t):
    a, b, d, e = c
    ab, bd, de = lerp(a, b, t), lerp(b, d, t), lerp(d, e, t)
    abd, bde = lerp(ab, bd, t), lerp(bd, de, t)
    m = lerp(abd, bde, t)
    return (a, ab, abd, m), (m, bde, de, e)


class Outline:
    """A closed outline of cubics whose polar angle about the middle grows
    along it; `angles[k]` is the unwrapped angle at the start of cubic k
    (`angles[-1]`, one turn on, at the end of the last)"""

    def __init__(self, cubics, corners):
        if area([c[0] for c in cubics]) < 0:
            n = len(cubics)
            cubics = [(c[3], c[2], c[1], c[0]) for c in reversed(cubics)]
            corners = [
                (None if ci is None else n - 1 - ci, pt, cv) for ci, pt, cv in corners
            ]
        self.cubics = cubics
        self.angles = [angle_of(cubics[0][0])]
        for c in cubics:
            self.angles.append(self.angles[-1] + wrap(angle_of(c[3]) - angle_of(c[0])))
        if abs(self.angles[-1] - self.angles[0] - TAU) > 1e-6:
            raise RuntimeError("an outline is not star-shaped about its middle")
        # The corners at the middle of their cubic, in order of angle
        self.features = sorted(
            (angle_of(bez(cubics[ci], 0.5) if ci is not None else pt), convex)
            for ci, pt, convex in corners
        )

    def angle_at(self, index, t):
        c = self.cubics[index]
        return self.angles[index] + wrap(angle_of(bez(c, t)) - angle_of(c[0]))

    def param_at(self, index, angle):
        """The parameter of cubic `index` where the unwrapped angle is
        `angle`: the angle grows along a cubic of such an outline"""
        lo, hi = 0.0, 1.0
        for _ in range(48):
            mid = (lo + hi) / 2
            if self.angle_at(index, mid) < angle:
                lo = mid
            else:
                hi = mid
        return (lo + hi) / 2

    def carve(self, angles):
        """The cubics between consecutive `angles` (unwrapped, increasing, at
        most one turn from the first, each inside one cubic)"""
        cubics = self.cubics * 2
        bounds = self.angles + [a + TAU for a in self.angles[1:]]
        idx = 0
        while bounds[idx + 1] <= angles[0] + 1e-12:
            idx += 1
        out = []
        for lo, hi in zip(angles, angles[1:]):
            while bounds[idx + 1] <= (lo + hi) / 2:
                idx += 1
            k = idx % len(self.cubics)
            shift = TAU if idx >= len(self.cubics) else 0.0
            t0 = self.param_at(k, lo - shift)
            t1 = self.param_at(k, hi - shift)
            piece = cubics[idx]
            if t1 < 1:
                piece, _ = split(piece, t1)
            if t0 > 0:
                _, piece = split(piece, t0 / t1)
            out.append(piece)
        return out


def match_corners(fa, fb):
    """Index pairs (i, j) of corners of the two feature lists that go
    together: in order around the middle (cyclic), convex with convex and
    concave with concave, the wanted pairs close in angle and a skipped corner
    costing SKIP_COST"""
    na, nb = len(fa), len(fb)
    if not na or not nb:
        return []
    inf = math.inf
    best = (SKIP_COST * (na + nb), [])  # no corner matched
    for i0 in range(na):
        for j0 in range(nb):
            if fa[i0][1] != fb[j0][1]:
                continue
            ra = [(i0 + k) % na for k in range(na)]
            rb = [(j0 + k) % nb for k in range(nb)]
            cost = [[inf] * nb for _ in range(na)]
            prev = [[None] * nb for _ in range(na)]
            cost[0][0] = abs(wrap(fa[ra[0]][0] - fb[rb[0]][0]))
            for i in range(na):
                for k in range(nb):
                    if (i, k) == (0, 0) or fa[ra[i]][1] != fb[rb[k]][1]:
                        continue
                    here = abs(wrap(fa[ra[i]][0] - fb[rb[k]][0]))
                    for p in range(i):
                        for q in range(k):
                            if cost[p][q] == inf:
                                continue
                            c = cost[p][q] + here + SKIP_COST * (i - p - 1 + k - q - 1)
                            if c < cost[i][k]:
                                cost[i][k], prev[i][k] = c, (p, q)
            for i in range(na):
                for k in range(nb):
                    if cost[i][k] == inf:
                        continue
                    total = cost[i][k] + SKIP_COST * (na - 1 - i + nb - 1 - k)
                    if total < best[0] - 1e-12:
                        pairs, cur = [], (i, k)
                        while cur:
                            pairs.append((ra[cur[0]], rb[cur[1]]))
                            cur = prev[cur[0]][cur[1]]
                        best = (total, pairs[::-1])
    return best[1]


def carry_over(fa, fb, pairs):
    """The map from an angle of the first outline to the one of the second, and
    back: linear between matched corners, a plain turn with one matched corner
    or none"""
    if not pairs:
        return (lambda a: a), (lambda b: b)
    base_a, base_b = fa[pairs[0][0]][0], fb[pairs[0][1]][0]
    knots = [
        (
            base_a + (fa[i][0] - base_a) % TAU,
            base_b + (fb[j][0] - base_b) % TAU,
        )
        for i, j in pairs
    ]
    knots.append((knots[0][0] + TAU, knots[0][1] + TAU))
    for k in range(1, len(knots)):
        if not (knots[k][0] > knots[k - 1][0] and knots[k][1] > knots[k - 1][1]):
            raise RuntimeError("matched corners are out of order")

    def carry(a, side):
        a = knots[0][side] + (a - knots[0][side]) % TAU
        for k in range(len(knots) - 1):
            x0, x1 = knots[k][side], knots[k + 1][side]
            if a <= x1:
                y0, y1 = knots[k][1 - side], knots[k + 1][1 - side]
                return y0 + (y1 - y0) * (a - x0) / (x1 - x0)
        raise RuntimeError("angle outside the turn")

    return (lambda a: carry(a, 0)), (lambda b: carry(b, 1))


def pair_outlines(a, b):
    """The cubics of `a` and of `b` cut so that cubic k of one pairs with
    cubic k of the other"""
    pairs = match_corners(a.features, b.features)
    to_b, to_a = carry_over(a.features, b.features, pairs)
    a0 = a.angles[0]
    cuts = [x - a0 for x in a.angles[:-1]]
    cuts += [(to_a(x) - a0) % TAU for x in b.angles[:-1]]
    kept = []
    for x in sorted(cuts):
        if not kept or x - kept[-1] > 1e-6:
            kept.append(x)
    if kept[-1] > TAU - 1e-6:
        kept.pop()
    kept.append(TAU)
    a_angles = [a0 + x for x in kept]
    b_angles = [to_b(x) for x in a_angles]
    # a run of angles one turn long; the end is the start again
    b_angles[-1] = b_angles[0] + TAU
    for k in range(1, len(b_angles)):
        if b_angles[k] <= b_angles[k - 1]:
            b_angles[k] += TAU
    # the run begins in the first turn of b, where its cubics are numbered
    lap = math.floor((b_angles[0] - b.angles[0]) / TAU + 1e-9) * TAU
    b_angles = [x - lap for x in b_angles]
    left, right = a.carve(a_angles), b.carve(b_angles)
    if len(left) != len(right):
        raise RuntimeError("the two sides differ in their cubic count")
    for side in (left, right):
        for c, d in zip(side, side[1:] + side[:1]):
            if math.dist(c[3], d[0]) > 1e-6:
                raise RuntimeError("a cut outline is not closed")
    return left, right


def custom(seeds, reps, mirror):
    """The vertices of a polygon of `seeds` (x, y, rounding) in the unit
    square, repeated `reps` times around the middle; mirrored, each repeat is
    followed by the seeds reflected across the line through the middle half a
    repeat on from the first seed"""
    out = []
    axis = angle_of(seeds[0][:2]) + math.pi / reps
    ca, sa = math.cos(2 * axis), math.sin(2 * axis)
    for r in range(reps):
        turn = TAU * r / reps
        seq = [(*rot(s[:2], turn), s[2]) for s in seeds]
        if mirror:
            for s in reversed(seeds):
                x, y = s[0] - 0.5, s[1] - 0.5
                m = (0.5 + x * ca + y * sa, 0.5 + x * sa - y * ca)
                seq.append((*rot(m, turn), s[2]))
        out.extend(seq)
    dedup = []
    for v in out:  # a seed on the axis is its own reflection
        if not dedup or math.dist(dedup[-1][:2], v[:2]) >= 1e-3:
            dedup.append(v)
    if math.dist(dedup[0][:2], dedup[-1][:2]) < 1e-3:
        dedup.pop()
    return dedup


def star(points, inner, rounding, turn):
    v = []
    for i in range(points):
        for k, rad in ((0, 1.0), (1, inner)):
            ang = math.pi / points * (2 * i + k)
            v.append(
                (
                    *rot((math.cos(ang) * rad, math.sin(ang) * rad), turn, (0, 0)),
                    rounding,
                )
            )
    return v


def fitted(cubics, corners):
    """The shape scaled and moved into the unit square, as a library shape
    built about the origin is"""
    pts = [p for c in cubics for p in c]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    size = max(max(xs) - min(xs), max(ys) - min(ys))
    cx, cy = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2

    def fit(p):
        return ((p[0] - cx) / size + 0.5, (p[1] - cy) / size + 0.5)

    return (
        [tuple(fit(p) for p in c) for c in cubics],
        [(ci, None if pt is None else fit(pt), cv) for ci, pt, cv in corners],
    )


def oval():
    k = 0.5522847498
    base = [
        ((1, 0), (1, k), (k, 1), (0, 1)),
        ((0, 1), (-k, 1), (-1, k), (-1, 0)),
        ((-1, 0), (-1, -k), (-k, -1), (0, -1)),
        ((0, -1), (k, -1), (1, -k), (1, 0)),
    ]
    return [
        tuple(rot((p[0], p[1] * 0.64), -math.pi / 4, (0, 0)) for p in c) for c in base
    ], []


def shapes():
    """The seven outlines in the order of the sequence"""
    return [
        Outline(
            *rounded_polygon(
                custom([(0.193, 0.277, 0.053), (0.176, 0.055, 0.053)], 10, False)
            )
        ),
        Outline(*fitted(*rounded_polygon(star(9, 0.8, 0.5, -math.pi / 2)))),
        Outline(
            *rounded_polygon(
                custom(
                    [(0.5, -0.009, 0.172), (1.03, 0.365, 0.164), (0.828, 0.97, 0.169)],
                    1,
                    True,
                )
            )
        ),
        Outline(
            *rounded_polygon(
                custom(
                    [(0.961, 0.039, 0.426), (1.001, 0.428, 0.0), (1.0, 0.609, 1.0)],
                    2,
                    True,
                )
            )
        ),
        Outline(*fitted(*rounded_polygon(star(8, 0.8, 0.15, 0.0)))),
        Outline(
            *rounded_polygon(
                custom([(1.237, 1.236, 0.258), (0.5, 0.918, 0.233)], 4, False)
            )
        ),
        Outline(*fitted(*oval())),
    ]


def reach(outline):
    """The farthest point of the outline from the middle"""
    return max(
        math.dist(bez(c, k / 32), (0.5, 0.5)) for c in outline.cubics for k in range(33)
    )


def generate():
    outlines = shapes()
    steps = [
        pair_outlines(outlines[i], outlines[(i + 1) % len(outlines)])
        for i in range(len(outlines))
    ]
    radius = max(reach(o) for o in outlines)

    def q(p):
        return [
            round((p[0] - 0.5) / radius * UNIT),
            round((p[1] - 0.5) / radius * UNIT),
        ]

    counts, data = [], []
    for left, right in steps:
        counts.append(len(left))
        for side in (left, right):
            data.append([q(side[0][0])] + [q(c[1]) + q(c[2]) + q(c[3]) for c in side])
    return counts, data


def zigzag(v):
    return (v << 1) ^ (v >> 63)


def encode(values):
    """The bytes of one outline's values, in the order of the table: each is
    sent as its difference from a straight-line guess from the two before it
    (twice the previous one less the one before, both 0 at the start), zigzag
    coded, 7 bits a byte with the high bit set on all but the last"""
    out, p1, p2 = bytearray(), [0, 0], [0, 0]
    for i in range(0, len(values), 2):
        for k in range(2):
            u = zigzag(values[i + k] - (2 * p1[k] - p2[k]))
            while u >= 0x80:
                out.append(0x80 | (u & 0x7F))
                u >>= 7
            out.append(u)
            p2[k], p1[k] = p1[k], values[i + k]
    return bytes(out)


def decode(data, start, count):
    """The `count` values of the outline at `start`"""
    vals, p1, p2, at = [], [0, 0], [0, 0], start
    for i in range(count):
        k, u, shift = i % 2, 0, 0
        while True:
            byte = data[at]
            at += 1
            u |= (byte & 0x7F) << shift
            shift += 7
            if not byte & 0x80:
                break
        v = 2 * p1[k] - p2[k] + ((u >> 1) ^ -(u & 1))
        vals.append(v)
        p2[k], p1[k] = p1[k], v
    return vals


def render(counts, outlines):
    """The text of the table from the cubic counts and, per outline, its
    values (the start point, then per cubic the two control points and the
    end, x before y)"""
    blobs = [encode(o) for o in outlines]
    starts = list(accumulate(map(len, blobs), initial=0))[:-1]
    if sum(map(len, blobs)) > 0xFFFF:
        raise RuntimeError("the table is too long for 16 bit offsets")
    lines = [
        "/* Generated by scripts/gen-loading-contours.py; do not edit.",
        " *",
        " * Cubic outlines of the loading indicator's seven shapes, paired for each",
        " * step of the sequence (see docs/shape-contract.md). Lengths are in 1/%d"
        % UNIT,
        " * of the radius that holds every outline.",
        " */",
        "#define LOADING_STEPS %d" % len(counts),
        "#define LOADING_UNIT %d" % UNIT,
        "",
        "/* Cubics of each step, the same on both sides */",
        "static const uint8_t loading_cubics[LOADING_STEPS] = {%s};"
        % ", ".join(str(c) for c in counts),
        "",
        "/* Where the outline of each step's first shape, then of its second, begins",
        " * in loading_bytes",
        " */",
        "static const uint16_t loading_starts[2 * LOADING_STEPS] = {%s};"
        % ", ".join(str(x) for x in starts),
        "",
        "/* Per outline the x and y of the start, then per cubic the x and y of its",
        " * two control points and of its end. A value is stored as its difference",
        " * from twice the same coordinate of the point before less the one before",
        " * that (both 0 at the start), folded to an unsigned number (0, -1, 1, -2,",
        " * ... as 0, 1, 2, 3, ...) and sent 7 bits at a time, low bits first, with",
        " * the high bit set on every byte but the last",
        " */",
        "static const uint8_t loading_bytes[] = {",
    ]
    for i, blob in enumerate(blobs):
        lines.append("    /* step %d, side %d */" % (i // 2, i % 2))
        for j in range(0, len(blob), 16):
            lines.append("    " + ", ".join(str(x) for x in blob[j : j + 16]) + ",")
    lines.append("};")
    return "\n".join(lines) + "\n"


def parse(text):
    """The counts and outlines the text of a table holds, None if it is not
    one of ours"""
    try:
        counts = [
            int(x)
            for x in re.search(r"loading_cubics\[LOADING_STEPS\] = \{([^}]*)\}", text)
            .group(1)
            .split(",")
        ]
        starts = [
            int(x)
            for x in re.search(r"loading_starts\[[^\]]*\] = \{([^}]*)\}", text)
            .group(1)
            .split(",")
        ]
        body = re.sub(
            r"/\*.*?\*/", "", text.split("loading_bytes[] = {")[1], flags=re.S
        )
        data = bytes(int(x) for x in re.findall(r"\d+", body))
        outlines = []
        for i, at in enumerate(starts):
            outlines.append(decode(data, at, 2 + 6 * counts[i // 2]))
        return counts, outlines
    except (AttributeError, IndexError, ValueError):
        return None


def same(have, counts, outlines):
    """Whether the text is the table: its values within 1 of ours (the last
    bit of a libm function may round a value the other way) and nothing in it
    but the encoding of them"""
    got = parse(have)
    if got is None or got[0] != counts or len(got[1]) != len(outlines):
        return False
    if any(
        len(a) != len(b) or any(abs(x - y) > 1 for x, y in zip(a, b))
        for a, b in zip(got[1], outlines)
    ):
        return False
    return have == render(*got)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="fail if the file is stale")
    ap.add_argument("--outdir", help="write under this directory")
    args = ap.parse_args()
    counts, data = generate()
    outlines = [[v for row in rows for v in row] for rows in data]
    root = Path(__file__).resolve().parent.parent
    target = Path(args.outdir or root) / OUTPUT
    if args.check:
        if not target.exists() or not same(target.read_text(), counts, outlines):
            print(
                "%s is stale; run scripts/gen-loading-contours.py" % OUTPUT,
                file=sys.stderr,
            )
            return 1
        return 0
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(render(counts, outlines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
