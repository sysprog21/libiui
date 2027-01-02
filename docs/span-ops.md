# Span operations

Every run of pixels the software rasterizer (`ports/port-sw.h`) writes goes
through three functions, in `iui_span_ops_t`, for each pixel format:

| Function         | Effect on `n` contiguous pixels                              |
|------------------|--------------------------------------------------------------|
| `fill_opaque`    | store the color (ARGB8888 keeps its alpha, RGB565 drops it)  |
| `fill_alpha`     | blend the color over each pixel with the given alpha         |
| `blend_coverage` | blend with alpha `alpha(color) * cov[i] / 255` (rounded down); coverage 0 leaves the pixel |

Callers: `iui_raster_hline` and so `iui_raster_fill_rect` and every box row
(`fill_opaque` or `fill_alpha`), `iui_raster_clear` (`fill_opaque`), the rounded
corners of a box and the edge of `iui_raster_circle_fill`, `iui_raster_capsule`,
the stroke of lines and vector-font paths, and `iui_raster_circle_stroke`
(`blend_coverage`, 64 pixels at a time). The pixels of an arc's edge are
blended one at a time, with the scalar blend and not through the table: it is
byte for byte what `fill_alpha` gives one pixel.

A fill is one call per run of memory: rows that follow each other (a rectangle
as wide as packed rows, the clear of packed rows) go to the table once with
all their pixels, any other rectangle once per row.

A capsule or a ring turns its coverage into 0..255 before blending. For an
opaque color that is the same pixel as blending with the float coverage; for a
translucent one an edge pixel can have an alpha one step lower.

## Contract

- Pixel `i` depends on pixel `i` of the destination and of `cov` only. A run
  can be cut anywhere and processed in any order or width.
- `dst` is aligned for one pixel, nothing more. `iui_span_head()` gives the
  pixels up to an aligned boundary for a head and tail split around a wider
  body.
- `n` may be 0; nothing is touched. Nothing is written past `n` pixels.
- The scalar functions (`iui_span_*_argb8888`, `iui_span_*_rgb565`, or
  `iui_span_ops_scalar(format)`) are the reference. A replacement must match
  them byte for byte.

## Substituting

Set `iui_raster_ctx_t.span_ops` after `iui_raster_setup*()`, which clears it.
A NULL entry uses the scalar function. The table is for the format of the
context. There is no other build-time hook and no accelerator code in the
tree.

## Checking a table

`tests/test-span.c` runs a table against the scalar one on random spans:
starts at 4 different pixel offsets, lengths 0 to 33 and 64 to 66, every alpha
for `fill_alpha` and every fifth for the color alpha of `blend_coverage`, guard
pixels on both sides. To try a port's table, call `span_mismatches()` on it in
that file; it must return 0. The same file holds tables that are wrong on
purpose (a skipped pixel, ignored coverage, a write past the run) and requires
the harness to reject them.
