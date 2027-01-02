# Embedding libiui

What a host program (a port, a firmware main loop, a test harness) must do for
the library, and what it may rely on. The function list is in
[api-map.md](api-map.md); the fixed limits are in [capacity.md](capacity.md).
The code below is compiled and run by the test suite (`tests/api-examples/`).

## Who owns what

| Object | Owner | Lifetime |
|---|---|---|
| Context memory | Host | Pass `iui_min_memory_size()` bytes or more, aligned as `malloc` returns them, in `iui_config_t.buffer`. The context lives inside that buffer: `iui_init()` returns a pointer to it. Keep the buffer until the last call that uses the context; the library never allocates or frees. |
| `iui_config_t` | Host | Read only during `iui_init()`. The renderer callbacks and their `user` pointer are copied; the `vector` pointer is kept, so what it points to must outlive the context. |
| Theme, accessibility callbacks | Library | `iui_set_theme()` and `iui_set_a11y_callbacks()` copy their argument. |
| Widget state (`iui_scroll_state`, `iui_edit_state`, `iui_menu_state`, ...) | Host | Keep it across frames, at a stable address. A zeroed structure is a valid start. |
| Text buffers (`iui_textfield`, `iui_search_bar`) | Host | The widget edits the buffer in place; pass its size. |
| Label and message strings | Host | Read during the call that takes them. The exceptions are the strings an overlay keeps in its state while it is open: a dialog's title, message and buttons, a snackbar's message and action, a full-screen dialog's title. Keep those alive until the overlay closes. |
| Text passed to `draw_text` | Library | Valid only during the callback; copy it to keep it. |

## One frame

1. Deliver the input events collected since the last frame with `iui_input()`,
   in the order they happened. Edges such as a press are cleared by
   `iui_end_frame()`, so events belong after it and before the next widgets.
2. `iui_begin_frame(ctx, delta_time)`. This clears the status.
3. Begin windows, draw widgets, end windows. Call an `_end` only
   for a begin that reported success and has an end: `iui_begin_window()` and
   `iui_layout_begin()` returned true, or `iui_overlay_begin()` returned 1 for a
   kind with content (modal, menu, sheets, full-screen dialog, search view; a
   dialog, snackbar or picker needs no end). A begin left open at the end of
   the frame, or a nested one the library rejects, sets `IUI_ERR_MISUSE` and
   has no effect.
4. `iui_end_frame(ctx)`, then read `iui_get_status()`.
5. Present what the callbacks drew (see [Flushing](#flushing-part-of-the-display)).

`docs/api-map.md` starts with this sequence as compilable code.

## Callbacks

The renderer callbacks (`draw_box`, `draw_text`, `set_clip_rect`, `text_width`
and the optional vector primitives) and the accessibility callbacks run inside
library calls, on the calling thread. They must not call back into the same
context: no `iui_*` function, and no change to the structures the library is
reading. `text_width` is called for every text the library measures;
keep it cheap. Draw into your framebuffer directly from
`draw_box` and `draw_text`: the order of the calls is the paint order.

## The renderer contract

`iui_init()` accepts a renderer that can draw the library's output and refuses
the others: it returns NULL and `iui_init_result()` is `IUI_INIT_ERR_RENDERER`
(a bad buffer or font height is `IUI_INIT_ERR_CONFIG`).

| Renderer | Result |
|---|---|
| `draw_box` + `set_clip_rect` + `draw_text` + `text_width` | accepted: the minimum with raster text |
| `draw_box` + `set_clip_rect` + `iui_vector_t` (four path callbacks) | accepted: the built-in vector font draws the text |
| both of the above | accepted: the raster pair draws the text unless `iui_set_renderer_ext()` asks for the vector font |
| a raster pair next to a vector with one callback missing | refused (the vector is incomplete) |
| raster pair with only one of `draw_text`, `text_width`, and no vector | refused: no way to draw text |
| one of the two alone next to a complete vector | accepted: the half pair is dropped, the vector font draws |
| `draw_box` or `set_clip_rect` missing | refused |

`draw_line`, `draw_circle` and `draw_arc` are optional: a shape whose primitive
is missing is drawn from boxes (one rounded box for a disc, a run of small
squares for a ring, an arc or a diagonal), coarser than the primitive and
never used next to it. `iui.h` lists the widgets. `examples/engine/host.c` runs
with none of the three.
Text and colors follow the contract in `iui.h`.

## Threads

One thread uses a context at a time. Nothing inside the library locks, so
share a context between threads only with your own mutual exclusion around a
whole frame. Separate contexts (each with its own buffer) do not interact.
`iui_init_result()` reports the latest `iui_init()` of the calling thread where
the build has thread-local storage, and the latest of any thread otherwise (for
instance on Cortex-M targets).

## Sending keys and characters

A key press and the text it types reach a host as two events. Send each once:

- Navigation and editing keys (Enter, Backspace, Delete, Escape, the arrows,
  Home, End) as `IUI_INPUT_KEY`. Tab moves focus: call `iui_focus_next()` or
  `iui_focus_prev()` (Shift+Tab) yourself.
- Printable text, the space bar included, as `IUI_INPUT_CHAR`, once, from the
  host's text-input event. Do not also send a printable key as a key: the
  editor ignores it, but other widgets see it as a key press.
- Enter is a key only. A character below 32 (carriage return, newline, tab) is
  ignored by text fields.

Only one key and one character count per frame; a second event in the same
frame replaces the first. With fast typing, queue the events and deliver the
oldest each frame (`ports/port.h` has `iui_port_key_queue` for this).

<!-- example: embed-keys -->
```c
/* Keys the host forwards as key events; everything else is text */
static bool host_is_navigation_key(int key)
{
    switch (key) {
    case IUI_KEY_ENTER:
    case IUI_KEY_BACKSPACE:
    case IUI_KEY_DELETE:
    case IUI_KEY_ESCAPE:
    case IUI_KEY_LEFT:
    case IUI_KEY_RIGHT:
    case IUI_KEY_UP:
    case IUI_KEY_DOWN:
    case IUI_KEY_HOME:
    case IUI_KEY_END:
        return true;
    default:
        return false;
    }
}

/* A key press and the text it types come from different host events; send each
 * one once. Enter, Backspace and the arrows are key events; printable text,
 * the space bar included, is a character event. A printable key sent as a key
 * is ignored by text fields, and Enter sent as a character is ignored too.
 */
static void host_on_key_down(iui_context *ctx, int key, bool shift)
{
    if (key == IUI_KEY_TAB) {
        if (shift)
            iui_focus_prev(ctx);
        else
            iui_focus_next(ctx);
    } else if (host_is_navigation_key(key)) {
        iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = key});
    } /* a printable key waits for its text event */
}

static void host_on_text(iui_context *ctx, uint32_t codepoint)
{
    /* One code point lands per frame: queue fast typing (ports/port.h has
     * iui_port_key_queue) and deliver the oldest each frame.
     */
    if (codepoint >= 32)
        iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = (int) codepoint});
}
```

`ports/port.h` does all of this in `iui_port_apply_input()`.

## Flushing part of the display

`iui_ink_bounds_enable()` makes the library track the rectangle that each
frame drew into, and `iui_ink_bounds_get()` returns it after the frame. That
rectangle is a hint, not a safe region: pixels that an earlier frame drew and
this one no longer covers (a closed dialog, a shorter list) are outside it.

A display that keeps `N` framebuffers (pages) shows, when a page is updated,
what was drawn `N` frames before. Flush the union of this frame's rectangle and
those of the previous `N` frames, which covers both the frame this page still
shows and the one drawn just before. When exactness matters, flush the full
frame.

`bench-raster` simulates one- and two-page displays and reports the bytes and
stale pixels of each policy (`tests/bench-README.md`).

### Damage rectangles

An application that knows what it changed can say so. Built with
`CONFIG_FEATURE_DAMAGE` and given `screen_w` and `screen_h` in `iui_config_t`,
the context keeps a list of up to `IUI_MAX_DAMAGE_RECTS` rectangles:

- `iui_damage_add(ctx, rect)` marks a region. It is rounded outward to whole
  pixels and clipped to the screen. Nothing is detected for you: a widget that
  moves or goes away needs both its old and its new extent, shadow included,
  because the library cannot know where it drew before.
- `iui_damage_get(ctx, out, max)` returns the number of rectangles and copies up
  to `max` of them; when all were copied the list is empty again. A short buffer
  returns the true count and keeps the list for a larger one.
- The list starts as the whole screen, so the first frame is a full flush. When
  it is full, a new rectangle joins the stored one that grows least, so the list
  always covers everything added, at the cost of repainting more; with a table
  of 1 it is one bounding box.
- With two pages, flush the damage of this frame and of the two before it, as
  for the ink bounds above.

Where the rectangles come from, in the order of what they cost:

- The application's own `iui_damage_add()` calls. No extra RAM; the application
  must know every old and new extent.
- The difference of two recorded frames, for a port that records with
  `ports/port-cmd.h` (see [Recording a frame](#recording-a-frame)):
  `iui_cmdbuf_diff(prev, cur, rects, max)` compares the frame on the display
  with the new one command by command and returns the pixels of every command
  that is not the same call at the same place (its old and its new area, a path
  as a whole, a text as its whole clip), merged by the table's policy above.
  Nothing is marked by hand, and `iui_cmdbuf_equal(prev, cur)` says a frame is
  identical to the last, so the port skips rasterizing and flushing it. It is
  exact for a target that honors the clips and draws no miters, and it needs the
  library built with `CONFIG_FEATURE_DAMAGE`. The cost is a second command
  buffer for the frame on the display (36 bytes a command, 4 more with row
  extents), swapped with the recorder by `iui_cmdbuf_swap_frames()` after each
  frame; a frame of the benchmark scenes is 160 to 3,800 commands.
  Commands are compared by position, but a draw call inserted in the frame or
  deleted from it (a row that appears in a list) is found again within the next
  eight commands, when only boxes, lines, circles, arcs and texts (vector texts too) lie between:
  only those are damage. A clip call or a path in the way, or a shift of more
  than eight, makes everything after it differ and the damage grows toward that
  whole region; a frame with the same layout and changed values is exact and
  small.
  On a display of two pages, flush the rectangles of this frame and of the one
  before it.

`bench-raster` copies only these rectangles to the simulated display, checks the
display against a full redraw byte for byte, and reports the bytes saved, for
the application's tiles (`damage`) and for the command diff (`cmd diff`).
`test_cmdbuf_diff_scenes` does the same for every scene, in both pixel formats,
one and two pages, and requires an idle frame to flush 0 bytes.

<!-- example: embed-flush -->
```c
/* A display with @pages framebuffers (1 or 2) shows, when a page is updated,
 * what was drawn @pages frames before. Flush the union of this frame's ink
 * bounds and those of the previous @pages frames, or pixels a shorter list no
 * longer covers stay on the screen.
 */
#define DISPLAY_PAGES 2

static iui_rect_t rect_union(iui_rect_t a, iui_rect_t b)
{
    if (a.width <= 0.f || a.height <= 0.f)
        return b;
    if (b.width <= 0.f || b.height <= 0.f)
        return a;
    float x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
    float x1 = a.x + a.width > b.x + b.width ? a.x + a.width : b.x + b.width;
    float y1 = a.y + a.height > b.y + b.height ? a.y + a.height : b.y + b.height;
    return (iui_rect_t) {x0, y0, x1 - x0, y1 - y0};
}

/* @history starts zeroed; @frame counts the frames flushed so far */
static iui_rect_t flush_region(iui_context *ctx,
                               iui_rect_t history[DISPLAY_PAGES],
                               unsigned *frame)
{
    iui_rect_t drawn = {0};
    iui_ink_bounds_get(ctx, &drawn); /* false: nothing visible was drawn */
    iui_rect_t region = drawn;
    for (int i = 0; i < DISPLAY_PAGES; i++)
        region = rect_union(region, history[i]);
    history[(*frame)++ % DISPLAY_PAGES] = drawn;
    return region; /* copy this rectangle to the display */
}
```

## Recording a frame

A port that draws in bands, or hands a frame to another thread, records the
frame instead of drawing it (`ports/port-cmd.h`, capacities in
`docs/capacity.md`) and replays it afterwards:

- `iui_cmdbuf_reset()`, run the frame, then check `iui_get_status()`: with
  `iui_cmdbuf_renderer_ext()` registered, a frame that did not fit is
  `IUI_ERR_CAPACITY` with `IUI_DETAIL_COMMAND_BUFFER` (an earlier error of the
  same frame can mask it), and what was dropped is missing from every replay.
- `iui_cmdbuf_replay()`, `iui_cmdbuf_replay_range()` and
  `iui_cmdbuf_replay_bands()` return a bool. Check it: false means the target
  dropped path points (its path buffer was full), a band was refused, or the
  band size was not positive, so the display would show an incomplete frame.
  `iui_cmdbuf_replay_bands()` still calls `done` for a band with dropped points,
  so a `done` that sends the band to the display sends it as drawn; keep the
  result and present the frame only when it is true.

## A host with no port: the engine example

`examples/engine/host.c` is a complete host that links the core, the C library
and the math library and nothing else: no window library and no `ports/` code. It has what
an engine brings itself:

| Part | In the example |
|---|---|
| Frame loop | `main()`: drain the input queue, `iui_begin_frame()`, draw, `iui_end_frame()`, check the status |
| Context storage | a static union, sized and aligned like `malloc`'s result |
| Render target | the four renderer callbacks, writing a command stream (a real engine queues its own draw calls) |
| Input queue | a small ring of `iui_input_t`, filled by the engine's events |
| Time source | the engine's tick counter, turned into the `delta_time` of the frame |

It does not use vector primitives, so the widgets that need them (check marks,
arcs) draw from boxes; the text callbacks are `draw_text` and `text_width`,
which must measure what `draw_text` draws. A host without either gives the
library `iui_vector_t` instead (see the renderer contract in the API map).

The screen is `examples/engine/scene.h`: one settings form whose state the host
owns, drawn as a compact form, a desktop panel and a modal overlay, swapped
while the user types. The body is drawn under one `iui_push_id()` scope in every
view. The host checks that an edit in progress and the focus of the field
survive each swap, and that each click fires its action once.

`make check-host` builds it with the `core` preset (`configs/core_defconfig`:
every module, no printf, no demo) in its own tree, and checks that

- the shared libraries of the link are the C and math libraries, and it has no
  window or graphics symbol,
- the program runs to the end with allocator entry points that abort
  (`examples/engine/trap-alloc.c`: `malloc`, `calloc`, `realloc`,
  `posix_memalign`, `aligned_alloc` and `mmap`, and `memalign`, `valloc` and
  `mmap64` where the C library links them; not a call made inside the C
  library), and a probe, built with the host's compiler and flags, aborts on
  each of them,
- the command stream it writes, drawn with the shared software rasterizer
  (`tests/host-compare.c`), gives the same pixels after every frame as a direct
  render of the same script through that rasterizer, and
- the comparison fails when the color of the first box of the stream is
  changed.

The pixels are those of the shared rasterizer, the one the headless port uses,
not of a port's framebuffer: the host is compared with the rasterizer, and the
rasterizer with the ports that can run on the machine by `make check-parity`.
The command stream carries no text over 255 bytes (the host fails if it meets one).

## Limits

Every fixed table (windows, boxes, clip and ID stacks, modals, focusable
widgets, strings) has a capacity, and most are set by a Kconfig symbol or a
macro defined before `iui.h` (the modal depth is fixed). Exceeding one never corrupts state: the call does nothing or
stores less, the context keeps working, and the first such event of the frame
is recorded; a full text-width cache only measures without caching, which is
normal and not reported. Read it with `iui_get_status()` and `iui_get_status_detail()` after
`iui_end_frame()`; `iui_begin_frame()` clears it. `IUI_ERR_CAPACITY` means work
was dropped because a table was full, `IUI_ERR_MISUSE` means the call order
broke a rule. [capacity.md](capacity.md) lists each limit, what happens at it
and the test that checks it. A client built with other capacities than the
library fails in `iui_init()` with `IUI_INIT_ERR_MISMATCH`.
