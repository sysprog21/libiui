/*
 * Built-in Vector Font Definitions
 *
 * Contains glyph data and accessors for the built-in vector font.
 *
 * Reference: Based on classic bitmap font rendering techniques adapted for
 * vectors.
 */

#ifndef IUI_FONT_H
#define IUI_FONT_H

#include <stdint.h>

/* Glyph header accessors for the built-in vector font */
#define IUI_GLYPH_LEFT(g) ((g)[0])
#define IUI_GLYPH_RIGHT(g) ((g)[1])
#define IUI_GLYPH_ASCENT(g) ((g)[2])
#define IUI_GLYPH_DESCENT(g) ((g)[3])
#define IUI_GLYPH_N_SNAP_X(g) ((g)[4])
#define IUI_GLYPH_N_SNAP_Y(g) ((g)[5])
#define IUI_GLYPH_DRAW(g) \
    ((g) + 6 + IUI_GLYPH_N_SNAP_X(g) + IUI_GLYPH_N_SNAP_Y(g))

/* Code points outside printable ASCII use the replacement box. */
const signed char *iui_get_glyph(uint32_t cp);
int iui_vector_font_ascent(void);

#endif /* IUI_FONT_H */
