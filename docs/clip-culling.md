# Clip culling

Immediate mode builds every widget every frame, and layout still runs for all
of them. What is saved is what reaches the renderer: a box, text run, line,
circle or arc that lies wholly outside the current clip writes no pixel, so the
library does not call the renderer for it. The test is the one the ink bounds
already make (`iui_ink_bounds_extend()`): the rectangle of the primitive, grown
by what it strokes outside it (half the pen plus a pixel for vector text, the
stroke width for lines and arcs), against the clip rectangle in whole pixels
that was last given to `set_clip_rect`, with `IUI_CULL_MARGIN` (4 logical pixels)
to spare for the rounding of the renderer, strokes raised to a pixel, edge
coverage, raster text taller than the font height and a HiDPI scale of up to 3.
A clip with no area culls everything.

- Text of unknown width is judged by its left edge, top and bottom only.
- A rectangle with a NaN or a negative size is not judged; the renderer decides.
- Culled primitives still count for `iui_ink_bounds_get()` (they add nothing to
  it, as before) and for the grid's "did this cell draw" test.
- A renderer that counts or records its calls sees fewer of them than before
  for content scrolled out of view.

`tests/test-cull.c` counts the callbacks of a scrolling list of 100 and of 4096
rows that shows about 10: 12 callbacks each (also scrolled to the middle and
the end), against 105 and 4101 without culling. It also checks clips that hide everything (inside the window, beside
the drawing, empty) and that a frame drawn with culling equals, byte for byte,
the frame drawn without it at two odd sizes. The switch for the second is
`no_clip_cull` in the context, compiled in by `-DIUI_TEST_HOOKS` (the test and
asan profiles).
