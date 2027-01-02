/*
 * Functions of the WebAssembly port that JavaScript calls
 *
 * assets/web/iui-wasm.js calls these through the module (Module._iui_wasm_*).
 * No C code calls them, so the header exists to give each one a prototype
 * (-Wmissing-prototypes) and to keep the list in one place; the link flags of
 * mk/sources.mk export the same names.
 */

#ifndef IUI_PORT_WASM_EXPORTS_H
#define IUI_PORT_WASM_EXPORTS_H

/* A pointer motion to (@x, @y) in logical pixels; @buttons is the bit set of
 * MouseEvent.buttons, which uses the iui_mouse_button_t bits
 */
void iui_wasm_mouse_motion(int x, int y, int buttons);

/* A button press or release at (@x, @y). @button is the browser's number (0
 * left, 1 middle, 2 right); a release counts only for a button pressed on the
 * canvas.
 */
void iui_wasm_mouse_button(int x, int y, int button, int down);

/* Wheel movement in the units and sign of IUI_INPUT_SCROLL */
void iui_wasm_scroll(float dx, float dy);

/* A key (iui_key_code_t) with its iui_modifier_t bits.
 *
 * Returns 0 if it was dropped (the queue is full, or the port is not open),
 * else 1.
 */
int iui_wasm_key(int keycode, int modifiers);

/* A typed Unicode code point; the result is that of iui_wasm_key() */
int iui_wasm_char(int codepoint);

/* The logical size of the window, 0 before the port is open */
int iui_wasm_get_width(void);
int iui_wasm_get_height(void);

/* Ask the main loop to end */
void iui_wasm_shutdown(void);

#endif /* IUI_PORT_WASM_EXPORTS_H */
