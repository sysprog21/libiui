# Migration notes

Changes that need action when moving an existing application or port to this
version. Rebuild everything that includes `iui.h` or `ports/port.h`: several
structures changed layout.

## Colors and alpha

Colors are straight (non-premultiplied) `0xAARRGGBB`, and a framebuffer may be
translucent. `iui_blend_pixel()` now weights the destination by its alpha, so
half-transparent red over transparent black is `0x80ff0000` (it was
`0x80800000`). Opaque destinations give the same bytes as before. A custom
renderer or port that composites on its own must apply source-over with the
destination alpha; see the comment on `iui_blend_pixel()` in `ports/port-sw.h`.

## Arcs

`iui_draw_arc()` returns true without calling the renderer for a NaN or
infinite angle. The software port draws a sweep within 1e-4 rad of a full
turn as a closed ring.

## Text width cache

`iui_text_cache_enable()`, `iui_text_cache_clear()` and
`iui_text_cache_stats()` are no longer declared in `iui.h`. The cache is an
internal detail, off by default; an application that called them should drop
the calls. A renderer whose font changes needs no cache call either.

## Error reporting

Fixed-size tables that fill up and broken begin/end pairings no longer assert
or stay silent. They set a status that `iui_get_status()` and
`iui_get_status_detail()` return after `iui_end_frame()`; `iui_begin_frame()`
clears it. `docs/capacity.md` lists each limit and rule. Code that relied on a
debug assert to catch misuse should check `iui_get_status() != IUI_ERR_MISUSE`
after each frame; `test_frame_status_ok()` in `tests/common.c` does this for
the example smoke tests.

## Vector callbacks

`iui_vector_t` gained a `path_overflowed` member. The structure has no size
field, so code that builds one must be recompiled against this header, and
members it does not set must be zeroed (`= {0}` or designated initializers)
so the new hook is NULL, which never reports. A port that buffers path points
sets it to report dropped points as `IUI_DETAIL_PATH_POINTS`; with
`ports/port-sw.h`, wrap `iui_path_take_overflow()`.
