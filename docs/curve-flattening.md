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
curve      scale   fewest |   old: n   err   px   ns |   new: n   err   px   ns
arc         1x       4 |        4 0.200   28   22 |        4 0.200   28   41
arc         2x       6 |        6 0.181   54   44 |        6 0.181   54   55
arc         3x       7 |        9 0.122   78   62 |        7 0.200   82   61
s           1x       6 |        6 0.242   30   45 |        9 0.117   30   74
s           2x       9 |       12 0.129   58   81 |       12 0.129   58   92
s           3x      11 |       12 0.194   80   83 |       15 0.127   82  112
loop        1x       6 |        9 0.111   34   66 |       10 0.072   30   83
loop        2x       8 |       12 0.100   62   84 |       14 0.077   56  108
loop        3x      10 |       12 0.150   94   85 |       17 0.093   93  127
overshoot   1x       5 |        4 0.319   34   33 |        8 0.065   34   67
overshoot   2x       5 |        9 0.078   68   68 |       11 0.139   62   92
overshoot   3x       5 |       12 0.001   96   84 |       14 0.026  102  108
closed      1x       8 |        7 0.263   20   54 |       10 0.118   24   84
closed      2x      10 |       12 0.180   40   86 |       14 0.124   38  109
closed      3x      13 |       12 0.270   76   86 |       17 0.134   66  129
straight    1x       1 |        4 0.000   24   25 |        3 0.000   24   43
straight    2x       1 |        6 0.000   43   50 |        3 0.000   43   44
straight    3x       1 |        9 0.000   62   68 |        4 0.000   62   46
point       1x       1 |        4 0.000    0   25 |        1 0.000    0   28
point       2x       1 |        4 0.000    0   24 |        1 0.000    0   27
point       3x       1 |        4 0.000    0   25 |        1 0.000    0   27
tiny        1x       1 |        4 0.004    3   24 |        1 0.014    4   25
tiny        2x       1 |        4 0.007    5   24 |        1 0.028    6   24
tiny        3x       1 |        4 0.011    4   24 |        2 0.031    6   34
icon        1x      11 |       12 0.208  134   84 |       14 0.153  122  108
icon        2x      16 |       12 0.417  254   84 |       19 0.166  198  137
icon        3x      19 |       12 0.625  453   85 |       23 0.170  288  163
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

The flatness rule is the default: the error is bounded at every scale, and the
cost measured by the benchmark did not grow. Restoring the old counts means
replacing the body of `iui_path_curve_segments()`. Rendered text changed (the
largest channel difference 79 of 255 in the golden images, 2004
pixels over the twelve images).
