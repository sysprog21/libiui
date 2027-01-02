# Porting an accelerator

No GPU backend ships with libiui, and none is planned in the tree. The library
has three seams a port can use to take drawing over from the software
rasterizer; this page says what each one guarantees and how they combine. A
port that uses them is checked by `tests/test-mock-accel.c`, which is a mock
accelerator with no GPU code.

| Seam                    | Header                          | What it replaces                              | Test                        |
|-------------------------|---------------------------------|-----------------------------------------------|-----------------------------|
| Span operations         | `ports/port-sw.h`               | the loops that write runs of pixels           | `tests/test-span.c`         |
| Command buffer          | `ports/port-cmd.h`              | immediate drawing, by a recorded frame        | `tests/test-port.c`         |
| Renderer capabilities   | `include/iui.h`                 | what the core infers from the callbacks       | `tests/test-port.c`         |

## Span operations

`iui_raster_ctx_t.span_ops` replaces the three functions every run of pixels
goes through (`fill_opaque`, `fill_alpha`, `blend_coverage`). The contract is
in [span-ops.md](span-ops.md): a replacement matches the scalar functions byte
for byte, and a run can be cut anywhere. This seam moves the inner loops only;
geometry, coverage and clipping stay in the rasterizer. It suits SIMD or a
blitter that fills memory.

## Command buffer

`iui_cmdbuf_t` records the callbacks of one frame (boxes, text, clips, lines,
circles, arcs and the operations of vector paths) and replays them into any
renderer. The guarantees:

- Commands replay in the order the core issued them, with the same arguments.
  Order is the only ordering there is: a later command draws over an earlier
  one, and a clip command applies to every draw after it until the next clip.
- If a table fills up, the command is dropped and `iui_end_frame()` reports
  `IUI_ERR_CAPACITY` with `IUI_DETAIL_COMMAND_BUFFER` (unless an earlier error
  of the frame was kept). The frame is then incomplete, and a port should not
  present it; a path is kept whole or not at all, so a replay never draws half
  a glyph.
- A replay does not change the buffer and can be repeated. A frame can be
  replayed in bands (`iui_cmdbuf_replay_bands()`); the target intersects the
  recorded clips with its band. A port may also hand a consecutive range of
  commands to its target separately, as the mock does, provided the ranges
  are in order and a path (its points and its stroke) stays in one range.
  The header has no range entry point; the mock replays a view of the
  buffer.
- Text is either a recorded string (raster text) or the path operations of
  the glyphs (vector text), so a replay target needs no font for the latter.

A GPU port would batch what its hardware treats as state. The three it can
see in the stream are:

- **Clip.** The clip table holds each distinct rectangle once and a clip
  command points into it. A run of draws under one clip is one scissor.
- **Blend state.** A box with an alpha of 255 and a radius of 0 needs no
  blending (a rounded box blends its edge pixels), so a run of them can be
  drawn together without reading the destination. Reordering across
  translucent or overlapping draws changes pixels, so it is the port's job to
  prove it is safe; the mock never reorders, and the batching it checks is
  runs of adjacent boxes only.
- **Color.** Color is per primitive, not state: boxes of different colors
  under one clip and one blend state share a call.

## Renderer capabilities

`iui_set_renderer_ext()` takes an `iui_renderer_ext_t`. By default the core
infers what a renderer can do from the callbacks it has; `caps` overrides the
inference (`IUI_RENDERER_CAP_VECTOR_TEXT` for glyph paths even when raster text
exists) and `overflowed` is how a buffering renderer reports dropped commands.
`iui_cmdbuf_renderer_ext()` fills in the second for a command buffer.
`draw_line`, `draw_circle` and `draw_arc` are optional: a port that leaves them NULL gets
box fallbacks for the shapes the widgets draw, coarser than the primitive (see the renderer
contract in `include/iui.h`).

## Putting them together

The mock accelerator in `tests/test-mock-accel.c` does the following, with
no other hook:

1. The context draws into a command buffer wrapped around the port's renderer
   (`iui_cmdbuf_wrap()`), and the context gets `iui_cmdbuf_renderer_ext()`.
2. After `iui_end_frame()` the accelerator walks the commands in order. Runs
   of boxes that share a clip and a blend state are one call; every other
   primitive is one call; a clip that repeats the one in force is not a state
   change. It counts calls and state changes.
3. Each call is replayed through the scalar reference renderer, whose
   rasterizer has a counting span table installed, so the pixels are written
   through the span seam.

For every benchmark scene, in ARGB8888 and RGB565, over several frames, the
framebuffer equals the one drawn directly, and the accelerator makes fewer
box calls than there are boxes. The test is the place to start for a port: swap
the submit function for the hardware and keep the comparison.

A port that shares the rasterizer can also be added to `make check-parity`,
which compares the frames of the ports it can run.
