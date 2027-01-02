# Curve flattening

The software port (`ports/port-sw.h`) cuts each cubic Bezier into equal steps
of the parameter. `iui_path_curve_segments()` picks the count from the curve:
a polyline of `n` such steps stays within `3/4 * M / n^2` of the curve, where
`M` is the larger second difference of the control points (`|p0 - 2 p1 + p2|`
or `|p1 - 2 p2 + p3|`). So

    n = ceil(sqrt(0.75 * M / IUI_FLATTEN_TOLERANCE))

`IUI_FLATTEN_TOLERANCE` is 0.25 px. The count is at least 1 (a point-sized curve, or a straight one with evenly
spaced control points, is one segment; other straight curves take a few) and at most `IUI_FLATTEN_MAX_SEGMENTS` (64)
and the room `IUI_PORT_MAX_PATH_POINTS` has left, so a full path buffer gets a
coarser curve, not a dropped tail. A NaN control point gives 1 segment, an
infinite one the cap. The bound holds for every cubic, overshooting control
points and equal end points included, as long as neither cap binds. The last
point of a curve is its end point exactly.

## Replaced rule

The count used to be `0.15 * (length of the control polygon)`, clamped to 4..12.
It ignores the shape (a straight curve took 4 segments and, scaled up, 9)
and the clamp leaves large curves above the tolerance.

## Comparison

`tests/test-flatten.c` measures the error as the largest distance in either
direction between the polyline and the true curve, (curve points to the
segments, segment points to a 1024-step copy of the curve), not the distance to
the chord line. Pixel columns count the pixels of a 1 px stroke that differ by
more than 0.1 (26 of 255) from a 200-segment reference. `fewest` is the smallest
count that meets the tolerance. `ns` is the time to choose the count and
evaluate the points, the same evaluation for both rules, on the machine that
produced the table; the unit test asserts only the error bound and that the
port emits the points of the polyline. `IUI_FLATTEN_TABLE=1` prints the table:

```
curve      scale   fewest |   old: n   err   px   ns |   new: n   err   px   ns | halves: n   err   px   ns
arc         1x       4 |        4 0.200   28   21 |        4 0.200   28   42 |        4 0.200   28   46
arc         2x       6 |        6 0.181   54   43 |        6 0.181   54   57 |        6 0.181   54   59
arc         3x       7 |        9 0.122   78   57 |        7 0.200   82   60 |        8 0.154   73   64
s           1x       6 |        6 0.242   30   43 |        9 0.117   30   69 |       10 0.095   32   78
s           2x       9 |       12 0.129   58   72 |       12 0.129   58   86 |       12 0.129   58   89
s           3x      11 |       12 0.194   80   73 |       15 0.127   82  101 |       16 0.111   82   98
loop        1x       6 |        9 0.111   34   58 |       10 0.072   30   74 |       10 0.072   30   80
loop        2x       8 |       12 0.100   62   73 |       14 0.077   56   96 |       14 0.077   56  101
loop        3x      10 |       12 0.150   94   72 |       17 0.093   93  110 |       18 0.074   80  120
overshoot   1x       5 |        4 0.319   34   28 |        8 0.065   34   59 |        8 0.065   34   64
overshoot   2x       5 |        9 0.078   68   57 |       11 0.139   62   80 |       11 0.017   66   84
overshoot   3x       5 |       12 0.001   96   72 |       14 0.026  102   96 |       13 0.001   94   96
closed      1x       8 |        7 0.263   20   47 |       10 0.118   24   74 |       10 0.118   24   80
closed      2x      10 |       12 0.180   40   73 |       14 0.124   38   97 |       14 0.124   38   99
closed      3x      13 |       12 0.270   76   73 |       17 0.134   66  112 |       18 0.118   66  121
straight    1x       1 |        4 0.000   24   22 |        3 0.000   24   40 |        3 0.000   24   44
straight    2x       1 |        6 0.000   43   43 |        3 0.000   43   40 |        4 0.000   43   47
straight    3x       1 |        9 0.000   62   58 |        4 0.000   62   42 |        4 0.000   62   46
point       1x       1 |        4 0.000    0   22 |        1 0.000    0   23 |        2 0.000    0   37
point       2x       1 |        4 0.000    0   21 |        1 0.000    0   23 |        2 0.000    0   38
point       3x       1 |        4 0.000    0   21 |        1 0.000    0   23 |        2 0.000    0   38
tiny        1x       1 |        4 0.004    3   22 |        1 0.014    4   23 |        2 0.010    4   38
tiny        2x       1 |        4 0.007    5   22 |        1 0.028    6   25 |        2 0.020    6   39
tiny        3x       1 |        4 0.011    4   22 |        2 0.031    6   33 |        2 0.031    6   38
icon        1x      11 |       12 0.208  134   73 |       14 0.153  122   97 |       14 0.153  122   99
icon        2x      16 |       12 0.417  254   72 |       19 0.166  198  119 |       20 0.150  202  130
icon        3x      19 |       12 0.625  453   74 |       23 0.170  288  143 |       24 0.156  258  151
```

Findings:

- The old rule, counted on the scaled control points as the port did, misses
  0.25 px in 5 of 27 cases (up to 0.63 px, the icon at 3x, where it is capped at
  12); the new rule never does (largest 0.20).
- The new rule is not cheaper on this set. Summed over the nine curves, it
  emits 60, 81 and 100 segments at 1x, 2x and 3x against 54, 77 and 86 for the
  old rule (the fewest that meet the tolerance: 43, 57 and 68). It uses more on
  curved shapes (S-curve 9 against 6 at 1x) and fewer on straight and
  point-sized curves (1 to 4 against 4 to 9), and over-segments, by up to 2.8x
  (the overshoot curve at 3x) because the bound is a worst case. Its error is bounded
  where the old one was not; that is what the extra 5 to 16% buys.
- The benchmark (user cycles, best of six, same machine, before and after):
  table 11.10G to 11.01G, settings 12.84G to 12.21G, live 37.9G to 37.3G. Glyph
  curves at 1x are small, so the new rule more often emits fewer segments than
  the old minimum of 4 than more.
- The guarantee holds while no cap binds. With a curve large enough to need more
  than `IUI_FLATTEN_MAX_SEGMENTS` (or than the room left in the path buffer)
  the polyline is coarser, and no overflow is reported unless no room is left
  at all (the point is then dropped and reported as before).

### Bound per half

One candidate computes the bound separately on each half of the cubic after one
de Casteljau split. The halves have second differences `a/4` and `(a + b)/8`
(left) and `(a + b)/8` and `b/4` (right), with `a = p0 - 2 p1 + p2` and
`b = p1 - 2 p2 + p3`; each half is cut into `ceil(sqrt(0.75 * M / tolerance))`
equal steps of its own parameter, at least 1. The `halves` columns of the table
show it: its error stays within the tolerance in all 27 cases (the test asserts
it; each half is capped at half of `IUI_FLATTEN_MAX_SEGMENTS`, so the bound
holds only while the cap does not bind, as for the rule in use). It errs less
on the overshoot curve (0.017 against 0.139 at 2x) and takes one step fewer at
3x (13 against 14). Over the 27 cases it takes more segments than the rule in
use and more time, because each half rounds up on its own and a point-sized
curve needs two:

```
over the 27 cases   segments  largest error  median ns
fewest                   168
old                      217          0.625         57
current                  241          0.200         69
halves                   253          0.200         78
```

(`ns` is the median of the per-case times above; the spread from run to run is
about 10% on the machine that produced the table.) The rule in use stays: the
candidate reduces neither the segments nor the time.

The flatness rule is the default: the error is bounded at every scale, and the
cost measured by the benchmark did not grow. Restoring the old counts means
replacing the body of `iui_path_curve_segments()`. Rendered text changed (the
largest channel difference 79 of 255 in the golden images, 2004
pixels over the twelve images).
