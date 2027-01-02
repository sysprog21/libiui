/*
 * The events of a replay (tests/replay-wasm.c) as the DOM events a browser
 * sends to assets/web/iui-wasm.js. Shared by tests/replay-wasm.js, which
 * hands them to the page of tests/wasm-dom.js under Node, and by
 * tests/wasm-browser-page.js, which dispatches them in a browser.
 *
 * makeSenders(deliver) returns one function per event number of
 * tests/replay-wasm.c. deliver(name, init) sends a DOM event of that type with
 * the fields of init, and returns 1 if a listener took it, else 0.
 */
"use strict";

/* Bits of iui_mouse_button_t (and of MouseEvent.buttons) and the number of the
 * same button in MouseEvent.button
 */
const BUTTONS = [[1, 0], [2, 2], [4, 1]];

/* iui_key_code_t and the name a browser reports for the key, written out here
 * rather than read back from the glue's own table, so that a wrong entry there
 * is seen
 */
const KEY_NAMES = {
    8: "Backspace", 9: "Tab", 13: "Enter", 27: "Escape", 127: "Delete",
    256: "ArrowLeft", 257: "ArrowRight", 258: "ArrowUp", 259: "ArrowDown",
    260: "Home", 261: "End",
};

function makeSenders(deliver) {
    let held = 0; /* buttons down, as MouseEvent.buttons */
    let x = 0, y = 0; /* the pointer */
    const fail = (message) => { throw new Error(message); };

    /* Press or release the buttons of a bit set, one event each */
    const buttons = (name, update) => (bits) => {
        let taken = 1;
        for (const [bit, button] of BUTTONS) {
            if (!(bits & bit))
                continue;
            held = update(held, bit);
            taken &= deliver(name, { clientX: x, clientY: y, button, buttons: held });
        }
        return taken;
    };

    return [
        /* MOVE */ (a, b) => {
            x = a; y = b;
            return deliver("mousemove", { clientX: x, clientY: y, buttons: held });
        },
        /* PRESS */ buttons("mousedown", (held, bit) => held | bit),
        /* RELEASE */ buttons("mouseup", (held, bit) => held & ~bit),
        /* KEY */ (code, modifiers) => deliver("keydown", {
            key: KEY_NAMES[code] || fail("no browser key name for code " + code),
            ctrlKey: !!(modifiers & 1), shiftKey: !!(modifiers & 2), altKey: !!(modifiers & 4),
        }),
        /* CHAR */ (cp) => deliver("keypress", {
            key: String.fromCodePoint(cp), ctrlKey: false, metaKey: false,
        }),
        /* TEXT */ (a, b, text) => deliver("compositionend", { data: text }),
        /* WHEEL: steps of IUI_PORT_WHEEL_STEP; a browser reports 100 pixels a
         * step and the opposite sign
         */
        /* WHEEL */ (dx, dy) => deliver("wheel", {
            deltaMode: 0, deltaX: -dx * 100, deltaY: -dy * 100,
        }),
    ];
}

if (typeof module !== "undefined" && module.exports)
    module.exports = { makeSenders };
else
    globalThis.makeSenders = makeSenders;
