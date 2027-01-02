# Shape contract

What the renderer and the replay format promise for shapes whose corners differ,
and what is pinned about the loading indicator's contours.

## Per-corner radii

The renderer has one corner radius per shape: `draw_box` takes one radius and the
outline is built from straight boxes and four arcs of one radius. There is no
per-corner primitive, and none is planned: a port would have to implement it and
every recorded stream would need a new command.

A shape with two kinds of corners is composed instead. `group_shape()` in
`src/buttongroup.c` paints the shape once per half of its rectangle, each time
with the radius of that half, under a clip that keeps the other half out:

- The halves meet at `floorf(x + width / 2)`, a whole pixel, so the two clips
  share an edge and no pixel is painted twice or skipped.
- The clip reaches past the rectangle by the focus ring's offset and stroke plus
  2dp for the stroke's antialiased edge, so the ring and its inner stroke are not
  cut. The split is a whole dp; the port rounds the clip to device pixels, and at
  a fractional device scale a translucent fill could show a one pixel seam.
- A half whose clip cannot be pushed (the clip stack is full) is skipped, never
  painted unclipped. A half with nothing visible is painted under an empty clip
  and draws nothing.
- A button squeezed below its full diameter keeps the full radius; the renderer
  clamps it to half the button's width, so the two halves of a very narrow end
  button meet with unequal curvature.
- The same composition serves the fill, the 1dp outline, the focus ring and the
  inner focus stroke. A shape whose corners all agree is painted once, unclipped.

Contract for a port and for replay:

- The shape is recorded as `set_clip_rect`, `draw_box` and `draw_arc` calls. No
  command is added, so a replay stream recorded before this change still plays
  and the wire format (`tests/replay-wire.h`) is unchanged.
- A port must honor the clip exactly at pixel edges, as the software rasterizer
  does. A port that ignores `set_clip_rect` draws full-radius corners on both
  halves.
- A clip that is empty after intersection draws nothing.

`tests/test-buttongroup.c::group_per_corner_shapes` pins it: no shape of full
radius is visible on the inner half of an end button.

A second component that needs mixed corners should lift the half-clip part of
`group_shape()` into a shared helper.

What stays a pill: the shadow of an elevated group button (`iui_draw_shadow`
takes one radius and blurs it, so the inner corner difference is below its
blur).

## Loading indicator contours

The catalog indicator morphs through seven contours, in this order
(`LoadingIndicatorDefaults.IndeterminateIndicatorPolygons` of the Material 3
Compose library, `MaterialShapes` of the same library):

| Step | Shape | Construction in the library |
|------|-------|-----------------------------|
| 1 | Soft burst | 10 repeats of vertices (0.193, 0.277) and (0.176, 0.055), rounding 0.053 |
| 2 | 9-sided cookie | star of 9 vertices, inner radius 0.8, rounding 0.5, turned -90 degrees |
| 3 | Pentagon | vertices (0.500, -0.009) r 0.172, (1.030, 0.365) r 0.164, (0.828, 0.970) r 0.169, mirrored |
| 4 | Pill | vertices (0.961, 0.039) r 0.426, (1.001, 0.428), (1.000, 0.609) r 1.000, 2 repeats, mirrored |
| 5 | Sunny | star of 8 vertices, inner radius 0.8, rounding 0.15 |
| 6 | 4-sided cookie | 4 repeats of vertices (1.237, 1.236) r 0.258 and (0.500, 0.918) r 0.233 |
| 7 | Oval | unit circle scaled (1, 0.64), turned -45 degrees |

Coordinates are in the unit square. The library draws the active shape at 38dp
in a 48dp container (the tree's `IUI_LOADING_INDICATOR_SIZE` and
`IUI_LOADING_CONTAINER_SIZE`), scaled so that no contour of the sequence leaves
the box as it turns.

The seeds above are what the tree pins; the contour itself is built from them
by `scripts/gen-loading-contours.py`, which writes `src/loading-contours.inc`:

- Each seed list becomes a rounded polygon: a vertex of rounding `r` is cut back
  along both edges by `r * cot(angle / 2)` and replaced by one cubic arc (a vertex
  without rounding stays sharp), an edge is a straight cubic, and where the cuts
  of two neighbors do not fit on their edge each is cut down in proportion, a
  corner taking the smaller allowance of its two edges. Repeats turn the seeds
  about the middle; a mirrored list continues with its seeds reflected across the
  line through the middle half a repeat on. Shapes the library builds about the origin (the stars
  and the oval) are scaled into the unit square by their box.
- Each step of the sequence (the last shape back to the first included) pairs
  the outlines as the library does in spirit, by feature: the corners of the two
  shapes are matched in order around the middle, convex with convex and concave
  with concave, at the least total distance in angle, a corner left over costing
  a fixed amount; a shape with no corners (the oval) is carried over by a plain
  turn. Each outline is then cut at the boundaries of the other's
  cubics, carried over through the matched corners (linearly in angle between
  them), until both sides have the same number of cubics: cubic `k` of one goes
  to cubic `k` of the other. The generator's output is a table of these pairs
  in 1/4096 of the radius that holds every outline (4.7 KB of flash, see
  `docs/config.md`).
- A frame blends the control points of the pair for the current step, turns the
  result and fills it with `iui_vector_t.path_fill`. The shape is held for the
  first 40 percent of a step, then eased (smoothstep) into the next one, so every
  frame of a morph is a blend of paired cubics, not of the seed vertices.

The pairing is this tree's own: the library's feature mapper and spring timing
are not reproduced, so a frame between two shapes is not the library's frame.
The seven contours are generated from the pinned seeds. The radius that holds
them is the largest distance from the middle over sampled points of every
outline, taken as the 19dp radius, and a blend of two points inside a disc is
inside it, so the curve of a frame stays within the indicator's shape up to the
sampling (control points may lie outside it).

The renderer needs `path_fill` (the software rasterizer fills a path by winding
number with the same signed-distance edge as a stroke; the command recorder
stores it as one more command, so a stream recorded before still plays). Where
it is missing, or with `CONFIG_FEATURE_LOADING_CONTOURS` off, the indicator
keeps its lobed discs (`src/loading.c`). The symbol is on in the `tiny` preset: the
outlines cost flash only in an image that draws the indicator, and binding the
software renderer links its path fill (about 0.8 KB) in any image that does not
define `IUI_PORT_PATH_FILL` as 0 before including `port-sw.h`, as the Cortex-M4
replay image does. The measured cost is in `docs/config.md`.
