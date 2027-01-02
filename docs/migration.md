# Migration notes

Changes that need action when moving an existing application or port to this
version. Rebuild everything that includes `iui.h` or `ports/port.h`: several
structures changed layout.

## Checkbox state

`iui_checkbox()` binds an `iui_checkbox_state_t` instead of a `bool`:
`IUI_CHECKBOX_UNCHECKED` (the zero value), `IUI_CHECKBOX_CHECKED` or
`IUI_CHECKBOX_MIXED`. Change the type of each variable passed to it (a `bool`
that was false is `IUI_CHECKBOX_UNCHECKED`, and true is `IUI_CHECKBOX_CHECKED`)
and read `== IUI_CHECKBOX_CHECKED` where the bool was tested. A mixed box is
drawn filled with a dash, for a parent of partly checked children, which the
caller sets from its children on each frame; a click or Enter moves it to
checked, and reports the change. `scripts/migrate-api.py` does not convert this,
because the variable types are outside the call. The checkbox row is also 48dp
high (it was one text row), so a column of checkboxes is taller than before.

## Toolbar actions

`iui_toolbar_state` gained an internal `bar` rectangle (16 bytes), so rebuild
code that embeds it. A toolbar action is now cut off only by the bar's own
rectangle: an enclosing scroll viewport that hides it no longer takes it out of
the focus order (it is still neither drawn nor clickable where the viewport
clips it).

## Dialog and picker scrim

`iui_dialog_state`, `iui_date_picker_state` and `iui_time_picker_state` each
gained an internal `scrim` member (the date picker state grows by 4 bytes on
LP64, and so does the time picker state), so rebuild code that embeds them. The
scrim of a dialog or picker now fades in over the first frames after
`iui_overlay_open()`; it is fade-in only. Every scrim, also that of a modal
drawer, bottom sheet or side sheet, now follows the alpha of
`iui_theme_t.scrim`: the default themes are opaque there and give the same
strength as before, a theme with a lower alpha gets a lighter scrim, and one
with alpha 0 none. A frame with a zero delta time does not advance the fade.

## Colors and alpha

Colors are straight (non-premultiplied) `0xAARRGGBB`, and a framebuffer may be
translucent. `iui_blend_pixel()` now weights the destination by its alpha, so
half-transparent red over transparent black is `0x80ff0000` (it was
`0x80800000`). Opaque destinations give the same bytes as before. A custom
renderer or port that composites on its own must apply source-over with the
destination alpha; see the comment on `iui_blend_pixel()` in `ports/port-sw.h`.

## Curve flattening

`IUI_BEZIER_SEGMENTS` is gone. The segment count of a cubic Bezier comes from
`iui_path_curve_segments()`, which keeps the polyline within
`IUI_FLATTEN_TOLERANCE` (0.25 px) of the curve; `IUI_FLATTEN_MAX_SEGMENTS` caps
it. Curves can have more or fewer segments than before, so rendered text
differs slightly. See `docs/curve-flattening.md`.

## Arcs

`iui_draw_arc()` returns true without calling the renderer for a NaN or
infinite angle. The software port draws a sweep within 1e-4 rad of a full
turn as a closed ring.

## Renderer extension

`iui_config_t` stays as it is. Properties a renderer declares beyond its
callbacks go through `iui_set_renderer_ext()` and `iui_renderer_ext_t` (size,
version, capability bits). Nothing needs to change in existing code: without an
extension every capability is inferred from the callbacks, as before.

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

`iui_vector_t` also has an optional `path_fill` member, which fills the path
built by `path_move`, `path_line` and `path_curve`. Left NULL it changes
nothing; the command recorder of `ports/port-cmd.h` records it as
`IUI_CMD_PATH_FILL`, a kind added after the existing ones, so a stream recorded
before still plays.

## One function per family

Functions that differed only in the widget they drew now share one lifecycle
and take a small options structure, so the public API is about two thirds the
size. Each old function is deleted: there is no compatibility header and no
`_ex` variant. `scripts/api-count.sh --check` holds the function count in
`include/iui.h` to the budget in `tests/api-budget.txt`.

`scripts/migrate-api.py FILE...` rewrites calls to the old names into the new
forms in place (review its diff: a call it cannot parse is left alone).

### Input

One function delivers every event; set `type` and the members it names. Events
apply in call order, as before.

| Old | New | Note |
|---|---|---|
| `iui_update_mouse_pos(ctx, x, y)` | `iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y})` | |
| `iui_update_mouse_buttons(ctx, p, r)` | `iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS, .pressed = p, .released = r})` | |
| `iui_update_key(ctx, key)` | `iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = key})` | |
| `iui_update_char(ctx, cp)` | `iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = cp})` | |
| `iui_update_modifiers(ctx, m)` | `iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MODIFIERS, .modifiers = m})` | |
| `iui_update_scroll(ctx, dx, dy)` | `iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_SCROLL, .x = dx, .y = dy})` | |

### Overlays

Every overlay is driven by `iui_overlay_open`, `_begin`, `_item`, `_end` and
`_close` with an `iui_overlay_opts_t` that names the kind and the state
structure (the state types are unchanged). `iui_overlay_begin()` returns an
`int`: 1 or 0 for a kind with content, the clicked button index or -1 for a
dialog, and 1 on the action or confirmation for a snackbar and the pickers
(see the comment above `iui_overlay_opts_t`). `iui_menu_item` is now
`iui_overlay_item_t`.

| Old | New | Note |
|---|---|---|
| `iui_begin_modal(ctx, id)` | `iui_overlay_begin(ctx, &o)` | `o.kind = IUI_OVERLAY_MODAL`, `o.id = id` |
| `iui_end_modal(ctx)` | `iui_overlay_end(ctx, &o)` | |
| `iui_close_modal(ctx)` | `iui_overlay_close(ctx, &o)` | |
| `iui_is_modal_active(ctx)` | `iui_overlay_is_open(ctx, &o)` | MODAL with a NULL `state` |
| `iui_modal_should_close(ctx)` | `iui_overlay_dismissed(ctx)` | |
| `iui_menu_open(&m, x, y)` | `iui_overlay_open(ctx, &o)` | `IUI_OVERLAY_MENU`, `o.x`, `o.y` |
| `iui_menu_close(&m)` | `iui_overlay_close(ctx, &o)` | |
| `iui_menu_begin(ctx, &m, opts)` | `iui_overlay_begin(ctx, &o)` | `o.menu = opts` |
| `iui_menu_add_item(ctx, &m, &item)` | `iui_overlay_item(ctx, &o, &item)` | |
| `iui_menu_end(ctx, &m)` | `iui_overlay_end(ctx, &o)` | |
| `iui_dialog_show(&d, title, msg, buttons)` | `iui_overlay_open(ctx, &o)` | `IUI_OVERLAY_DIALOG`, `o.title`, `o.message`, `o.buttons` |
| `iui_dialog_close(&d)` | `iui_overlay_close(ctx, &o)` | |
| `iui_dialog(ctx, &d, w, h)` | `iui_overlay_begin(ctx, &o)` | `o.screen_w`, `o.screen_h`; needs no end |
| `iui_snackbar_show(&s, msg, secs, action)` | `iui_overlay_open(ctx, &o)` | `IUI_OVERLAY_SNACKBAR`, `o.message`, `o.duration`, `o.buttons` is the action label |
| `iui_snackbar_close(&s)` | `iui_overlay_close(ctx, &o)` | |
| `iui_snackbar(ctx, &s, w, h)` | `iui_overlay_begin(ctx, &o)` | 1 when the action was clicked |
| `iui_bottom_sheet_open/close(&s)` | `iui_overlay_open/close(ctx, &o)` | `IUI_OVERLAY_BOTTOM_SHEET` |
| `iui_bottom_sheet_begin(ctx, &s, w, h)` | `iui_overlay_begin(ctx, &o)` | |
| `iui_bottom_sheet_end(ctx, &s)` | `iui_overlay_end(ctx, &o)` | |
| `iui_side_sheet_open/close(&s)` | `iui_overlay_open/close(ctx, &o)` | `IUI_OVERLAY_SIDE_SHEET` |
| `iui_side_sheet_begin(ctx, &s, w, h)` | `iui_overlay_begin(ctx, &o)` | |
| `iui_side_sheet_end(ctx, &s)` | `iui_overlay_end(ctx, &o)` | |
| `iui_nav_drawer_open/close(&s)` | `iui_overlay_open/close(ctx, &o)` | `IUI_OVERLAY_NAV_DRAWER` |
| `iui_fullscreen_dialog_open(&d, title)` | `iui_overlay_open(ctx, &o)` | `IUI_OVERLAY_FULLSCREEN_DIALOG`, `o.title` |
| `iui_fullscreen_dialog_close(&d)` | `iui_overlay_close(ctx, &o)` | |
| `iui_fullscreen_dialog_begin(ctx, &d, w, h)` | `iui_overlay_begin(ctx, &o)` | |
| `iui_fullscreen_dialog_action(ctx, &d, label)` | `iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = label})` | |
| `iui_fullscreen_dialog_end(ctx, &d)` | `iui_overlay_end(ctx, &o)` | |
| `iui_search_view_open/close(&s)` | `iui_overlay_open/close(ctx, &o)` | `IUI_OVERLAY_SEARCH_VIEW` |
| `iui_search_view_begin(ctx, &s, w, h, ph)` | `iui_overlay_begin(ctx, &o)` | `o.placeholder = ph` |
| `iui_search_view_suggestion(ctx, &s, icon, text)` | `iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.leading_icon = icon, .text = text})` | |
| `iui_search_view_end(ctx, &s)` | `iui_overlay_end(ctx, &o)` | |
| `iui_date_picker_show(&p, y, m, d)` | `iui_overlay_open(ctx, &o)` | `IUI_OVERLAY_DATE_PICKER`, `o.year`, `o.month`, `o.day` |
| `iui_date_picker_close(&p)` | `iui_overlay_close(ctx, &o)` | |
| `iui_date_picker(ctx, &p, w, h)` | `iui_overlay_begin(ctx, &o)` | 1 on confirm |
| `iui_time_picker_show(&p, h, m, use_24h)` | `iui_overlay_open(ctx, &o)` | `IUI_OVERLAY_TIME_PICKER`, `o.hour`, `o.minute`, `o.use_24h` |
| `iui_time_picker_close(&p)` | `iui_overlay_close(ctx, &o)` | |
| `iui_time_picker(ctx, &p, w, h)` | `iui_overlay_begin(ctx, &o)` | 1 on confirm |

`iui_overlay_open()` and `iui_overlay_close()` read `ctx` only to close a
modal, so a caller without a context may pass NULL for every other kind.

### Navigation

| Old | New | Note |
|---|---|---|
| `iui_nav_rail_begin(ctx, &r, x, y, h)` | `iui_nav_begin(ctx, &n)` | `IUI_NAV_RAIL`, `n.size = h` |
| `iui_nav_rail_fab(ctx, &r, icon)` | `iui_nav_item(ctx, &n, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = icon})` | |
| `iui_nav_rail_item(ctx, &r, icon, label, i)` | `iui_nav_item(ctx, &n, &(iui_nav_item_t) {.icon = icon, .label = label, .index = i})` | |
| `iui_nav_rail_end(ctx, &r)` | `iui_nav_end(ctx, &n)` | |
| `iui_nav_bar_begin(ctx, &b, x, y, w, total)` | `iui_nav_begin(ctx, &n)` | `IUI_NAV_BAR`, `n.size = w`, `n.total_items = total` |
| `iui_nav_bar_item(ctx, &b, icon, label, i)` | `iui_nav_item(ctx, &n, &item)` | |
| `iui_nav_bar_end(ctx, &b)` | `iui_nav_end(ctx, &n)` | |
| `iui_nav_drawer_begin(ctx, &d, x, y, h)` | `iui_nav_begin(ctx, &n)` | `IUI_NAV_DRAWER`, `n.size = h`; false while closed |
| `iui_nav_drawer_item(ctx, &d, icon, label, i)` | `iui_nav_item(ctx, &n, &item)` | |
| `iui_nav_drawer_divider(ctx, &d)` | `iui_nav_item(ctx, &n, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER})` | |
| `iui_nav_drawer_end(ctx, &d)` | `iui_nav_end(ctx, &n)` | |
| `iui_bottom_app_bar_begin(ctx, &b, x, y, w)` | `iui_nav_begin(ctx, &n)` | `IUI_NAV_BOTTOM_APP_BAR`, `n.size = w` |
| `iui_bottom_app_bar_action(ctx, &b, icon)` | `iui_nav_item(ctx, &n, &(iui_nav_item_t) {.icon = icon})` | |
| `iui_bottom_app_bar_fab(ctx, &b, icon, size)` | `iui_nav_item(ctx, &n, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = icon, .fab_size = size})` | |
| `iui_bottom_app_bar_end(ctx, &b)` | `iui_nav_end(ctx, &n)` | |

### Buttons

`iui_button()` now takes an `iui_button_options` (its old three-argument form is
gone); `kind` picks the form and the zero value is the text button.

| Old | New | Note |
|---|---|---|
| `iui_button(ctx, label, align)` | `iui_button(ctx, &(iui_button_options) {.label = label, .alignment = align})` | |
| `iui_button_styled(ctx, label, align, style)` | `iui_button(ctx, &(iui_button_options) {.label = label, .alignment = align, .style = style})` | |
| `iui_icon_button(ctx, icon, style, sel)` | `iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = icon, .icon_style = style, .selected = sel})` | |
| `iui_fab(ctx, x, y, icon, size)` | `iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = x, .y = y, .icon = icon, .fab_size = size})` | |
| `iui_fab_extended(ctx, x, y, icon, label)` | `iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB, .x = x, .y = y, .icon = icon, .label = label})` | |

### Accessibility notifications

| Old | New | Note |
|---|---|---|
| `iui_a11y_notify_focus(ctx, w, bounds)` | `iui_a11y_notify(ctx, &(iui_a11y_event_t) {.type = IUI_A11Y_EVENT_FOCUS, .widget = w, .bounds = bounds})` | |
| `iui_a11y_notify_state(ctx, w, old, new)` | `iui_a11y_notify(ctx, &(iui_a11y_event_t) {.type = IUI_A11Y_EVENT_STATE, .widget = w, .old_state = old, .new_state = new})` | equal values still report nothing |
| `iui_a11y_notify_value(ctx, w, old, new)` | `iui_a11y_notify(ctx, &(iui_a11y_event_t) {.type = IUI_A11Y_EVENT_VALUE, .widget = w, .old_value = old, .new_value = new})` | equal values still report nothing |

### Layouts

Boxes, grids and tables open with `iui_layout_begin()`, advance with
`iui_layout_next()` and close with `iui_layout_end()`. The `kind` member of
`iui_layout_opts_t` picks the layout (`IUI_LAYOUT_BOX`, the zero value,
`IUI_LAYOUT_GRID` or `IUI_LAYOUT_TABLE`); `iui_box_config_t` is now
`iui_layout_opts_t` with the same member names. Begin returns `bool` for every
kind and opens nothing on false, so pair `iui_layout_end()` with a begin that
returned true: an end closes the innermost open layout, and a table or a grid
that failed to open has none of its own.

`iui_layout_next()` takes the cell text as its second argument, which only a
table reads (printf-style); pass `NULL` for a box and a grid.

| Old | New | Note |
|---|---|---|
| `iui_box_begin(ctx, &cfg)` | `iui_layout_begin(ctx, &o)` | `o` is the `iui_box_config_t` under its new name |
| `iui_box_next(ctx)` | `iui_layout_next(ctx, NULL)` | |
| `iui_box_end(ctx)` | `iui_layout_end(ctx)` | |
| `r = iui_grid_begin(ctx, cols, w, h, pad)` | `iui_layout_begin(ctx, &o)`, then `r = iui_get_layout_rect(ctx)` | `IUI_LAYOUT_GRID`, `o.cols`, `o.cell_w`, `o.cell_h`, `o.pad`; false instead of an empty rect |
| `iui_grid_next(ctx)` | `iui_layout_next(ctx, NULL)` | |
| `iui_grid_end(ctx)` | `iui_layout_end(ctx)` | |
| `iui_table_begin(ctx, &t, cols, widths)` | `iui_layout_begin(ctx, &o)` | `IUI_LAYOUT_TABLE`, `o.table = &t`, `o.cols`, `o.widths`; `o.header = true` when the table has header cells |
| `iui_table_header(ctx, &t, text)` | `iui_layout_next(ctx, text)` | the first row of a table with `header` set; `text` is a format, so pass `"%s", text` for text that is not a literal |
| `iui_table_row_begin(ctx, &t)` | none | a row begins after the previous row's last cell |
| `iui_table_cell(ctx, &t, fmt, ...)` | `iui_layout_next(ctx, fmt, ...)` | |
| `iui_table_row_end(ctx, &t)` | none | a row ends after its last column; `iui_layout_end()` finishes a row left partly filled |
| `iui_table_end(ctx, &t)` | `iui_layout_end(ctx)` | |

A check on the empty rect that a failed `iui_grid_begin()` returned becomes a
check of the `bool`, and the migration script does not rewrite it: without that
check `iui_layout_next()` and `iui_layout_end()` act on the layout around the
grid. A row's divider is drawn with its last cell, so custom drawing that used
to sit between the last `iui_table_cell()` and `iui_table_row_end()` now lands
on top of the divider, and every row must supply all its columns.

A table and a grid cannot be open together, and neither can two of the same
kind (the refused begin returns false and reports `IUI_ERR_MISUSE` with
`IUI_DETAIL_NESTED_LAYOUT`); boxes still nest up to `IUI_MAX_LAYOUT_DEPTH`
levels, inside or around a grid cell. Cells past the last column of a row start the next row instead of being
ignored, and `iui_table_state` gained an `in_header` member.

### Value widgets

`iui_slider()`, `iui_range_slider()`, `iui_checkbox()`, `iui_radio()`,
`iui_switch()` and `iui_segmented()` return an `iui_value_result` with three
members, each false on a frame the widget was not used:

- `changed`: the value differs from the one passed in, on each frame it does (a
  drag reports on the frames that move the thumb, not on the frames that hold
  it still);
- `committed`: the user finished a change, once: when a drag ends (released over
  the slider or anywhere else), when a track click has moved the thumb to its
  target, and at once for a click or a key press;
- `activated`: the user pressed or clicked the widget, or pressed Enter on it
  while it had focus, whether or not the value changed.

A disabled widget reports nothing, and a slider disabled in the middle of a
drag lets go of it. `iui_slider()` now reads and writes its value through a
pointer and leaves it alone unless it changed, so `v = iui_slider(ctx, v, ...)`
becomes `iui_slider(ctx, &v, ...)`.

| Old | New | Note |
|---|---|---|
| `v = iui_slider(ctx, v, min, max, step, o)` | `iui_slider(ctx, &v, min, max, step, o)` | `.changed` is true when `v` moved; `.committed` when the drag ended |
| `if (iui_range_slider(...))` | `if (iui_range_slider(...).changed)` | |
| `if (iui_checkbox(...))` | `if (iui_checkbox(...).changed)` | |
| `if (iui_switch(...))` | `if (iui_switch(...).changed)` | |
| `if (iui_radio(...))` | `if (iui_radio(...).activated)` | the old result was true for a click on the chosen button too; `.changed` is true only when the choice moved |
| `iui_segmented(...)` | `iui_segmented(...)` | returned nothing before |

The migration script rewrites a slider assigned back to the variable it read,
a slider declared from a value (`float v = iui_slider(ctx, 50.f, ...)`), and a
boolean use of the other widgets; review a slider call that passes an
expression, which has no address to write to.

### Tabs, text field, dropdown and chip

`iui_tabs()`, `iui_textfield()`, `iui_dropdown()` and `iui_chip()` return an
`iui_value_result` too. Each widget documents its members in `iui.h`:

- `iui_tabs()`: `activated` for a press on any tab, `changed` and `committed`
  together when another tab is chosen. The selection is read and written
  through a pointer, so `tab = iui_tabs(ctx, tab, ...)` becomes
  `iui_tabs(ctx, &tab, ...)`. An index outside the tabs is brought onto them
  and reported as `changed`.
- `iui_textfield()`: `changed` when the text was edited (what `value_changed`
  reported), `committed` on Enter while the field is editable (`submitted`),
  `activated` for a press in the text and for each Enter. Text edit and submit
  stay separate events. `iui_textfield_result` is gone: the icon clicks are
  `leading_icon_clicked` and `trailing_icon_clicked` in the `iui_edit_state`
  the caller already owns, set on each call and true only on the frame of the
  click.
- `iui_dropdown()`: `activated` for a press on the field or on an option,
  `changed` and `committed` together when another option is picked (the old
  `true`). The selection stays behind `selected_index`.
- `iui_search_bar()`: returns an `iui_value_result` instead of
  `iui_search_bar_result`. `changed` is the text edited (or emptied by the
  clear icon), `committed` is Enter (`submitted`), and `activated` is Enter or
  a click on the trailing icon. A custom `trailing_icon` reports `activated`
  alone (`trailing_clicked`); the clear icon reports `changed` and `activated`
  but not `committed` (`cleared`), so a submit handler does not run on a
  clear. A press on the bar itself only focuses it.
- `iui_chip()`: `activated` for a click on the body (the old `true`);
  `changed` and `committed` when a filter chip toggled or an input chip was
  removed. The remove icon of an input chip reports `changed` and `committed`
  only, not `activated`.

| Old | New | Note |
|---|---|---|
| `t = iui_tabs(ctx, t, ...)` | `iui_tabs(ctx, &t, ...)` | `.changed` is true when `t` moved |
| `iui_textfield_result r = iui_textfield(...)` | `iui_value_result r = iui_textfield(...)` | |
| `r.value_changed` | `r.changed` | |
| `r.submitted` | `r.committed` | |
| `iui_search_bar_result r` | `iui_value_result r` | |
| `r.cleared` | `r.changed && r.activated && !r.committed` | the clear icon, with the buffer emptied |
| `r.trailing_clicked` | `r.activated && !r.committed && !r.changed` | a custom trailing icon; `changed` stays false, which tells it from the clear icon |
| `r.leading_icon_clicked`, `r.trailing_icon_clicked` | `edit.leading_icon_clicked`, `edit.trailing_icon_clicked` | members of the caller's `iui_edit_state` |
| `if (iui_dropdown(...))` | `if (iui_dropdown(...).changed)` | |
| `if (iui_chip(...))` | `if (iui_chip(...).activated)` | `.changed` is true only for a toggled filter chip or a removal, and an input chip's removal is not `.activated`, so test `.changed` for the removal and `.activated` for the body |

The migration script rewrites these uses, except the icon clicks of a text
field, which need a look at the `iui_edit_state` the call was given, and the
members read from a saved result (`r.value_changed`). A tabs call whose result
was discarded now writes the chosen tab back too. The search bar's `cleared`
and `trailing_clicked` are not converted: the build stops on them until they
are rewritten as in the table.

## Layout capacity names

The capacity macros of `iui_layout_begin()` no longer say "box": the box
functions are gone and the limits belong to the layout API. There is no alias
for the old names:

| Old | New |
|---|---|
| `IUI_MAX_BOX_DEPTH` | `IUI_MAX_LAYOUT_DEPTH` |
| `IUI_MAX_BOX_CHILDREN` | `IUI_MAX_LAYOUT_CHILDREN` |
| `IUI_DETAIL_BOX_DEPTH` | `IUI_DETAIL_LAYOUT_DEPTH` |
| `IUI_DETAIL_BOX_CHILDREN` | `IUI_DETAIL_LAYOUT_CHILDREN` |

Values, defaults and the configuration signature are unchanged: the signature
covers the values, not the names, and no Kconfig symbol carried them. A build
that set the old names with `-D` must set the new ones, or it silently gets the
defaults and `iui_init()` refuses it if its signature differs.

A grid or table begun inside a grid or table used to return false with nothing
reported. It now also records `IUI_ERR_MISUSE` with `IUI_DETAIL_NESTED_LAYOUT`
(a new value at the end of `iui_status_detail_t`).

## Scroll begin result

`iui_scroll_begin()` returns `bool` and takes a fifth argument, a nullable
`iui_rect_t *` for the viewport. It returns true for every begin that needs an
`iui_scroll_end()`, including a viewport with a zero side, and false for a
rejected one (nested, too wide, or a full clip stack); a rejected begin also
leaves the scroll state and the wheel input as they were, and writes an empty
rect. The old rect result could not tell a zero-sized viewport at the origin
from a rejection, and the frame status is kept for the whole frame, so it could
not identify one call.

| Old | New |
|---|---|
| `iui_scroll_begin(ctx, &s, w, h);` | `iui_scroll_begin(ctx, &s, w, h, NULL);` |
| `iui_rect_t vp = iui_scroll_begin(ctx, &s, w, h);` | `iui_rect_t vp; bool ok = iui_scroll_begin(ctx, &s, w, h, &vp);` |
