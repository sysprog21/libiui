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

The seeds above are what the tree pins. The contour itself is not: the library
builds each rounded polygon into cubic segments and morphs between neighbors by
pairing their features (corners and edges) and splitting segments until both
sides have the same count. The frames between two shapes are that pairing, not
an interpolation of the vertices above. The tree has no cubic path fill (its
renderer draws boxes, circles, lines and arcs), and a port of the pairing does
not fit the flash headroom of the Cortex-M4 images. The indicator therefore keeps
its lobed discs (`src/loading.c`) and the coverage row stays `partial`.
