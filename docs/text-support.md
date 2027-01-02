# Text support

What text the library handles, and what it leaves out on purpose.

## Decision

- **Glyphs.** The built-in fonts cover printable ASCII (0x20 to 0x7E). The
  vector font draws any other code point as its fallback box; the 5x7 bitmap
  font of the raster ports draws one `?` per byte of the sequence. The vector
  font measures the fallback with the width it draws. A larger font table costs
  flash that the Cortex-M4 images do not have; an application that needs more
  glyphs supplies its own `draw_text` and `text_width` callbacks.
- **Encoding.** Text is UTF-8. A text field stores what is typed as UTF-8 and
  edits valid UTF-8 by code point: the caret, Backspace and Delete step over a
  whole code point, and a password field draws one mask character per code
  point. An input that does not fit the buffer is refused whole, never cut
  inside a sequence. Text that is not valid UTF-8 is split by the rule of
  `iui_utf8_next()`: a lead byte and the continuation bytes that follow it form
  one unit, a cut-short sequence at the end of the string included, and no read
  goes past the end of the string. A text field edits and a password field
  masks such text by these units, not by code points.
- **Layout.** Left to right only. There is no right-to-left layout, no
  bidirectional reordering, no shaping (ligatures, Arabic joining, Indic
  clusters) and no combining marks: in the vector font each code point is one
  glyph with its own advance. The coverage rows are marked out of scope: they
  need a bidirectional and shaping engine and font data, a larger change than
  this library takes on (no size was measured).

## Tests

`tests/test-text.c` covers editing by code point, the fallback glyph and its
advance in both fonts (the vector path and the bitmap pixels) and text that
ends inside a sequence; the last one detects an overread only in the
sanitizer build (`make ci-sanitize`). `tests/test-input.c` covers the UTF-8
helpers and the password mask.
