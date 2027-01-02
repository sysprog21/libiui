/*
 * Run the replay program built for WebAssembly (mk/wasm.mk) under Node:
 *
 *   node tests/replay-wasm.js <replay.js> <adapter> <script> <out-dir>
 *
 * The program is tests/replay-main.c with the adapter of tests/replay-wasm.c.
 * It runs in the page of tests/wasm-dom.js, and this file is where its events
 * become DOM events: a pointer move is a mousemove on the canvas, a key is a
 * keydown with the name a browser reports, typed text is a keypress or a
 * compositionend, and so on. The exit status is the program's (0 a pass, 1 a
 * failure, 2 a port that cannot open).
 */
"use strict";
const path = require("path");
const { install } = require("./wasm-dom.js");

const [, , file, ...args] = process.argv;
if (!file || args.length !== 3) {
    process.stderr.write("usage: replay-wasm.js <replay.js> <adapter> <script> <out-dir>\n");
    process.exit(1);
}

/* Bits of iui_mouse_button_t (and of MouseEvent.buttons) and the number of the
 * same button in MouseEvent.button
 */
const BUTTONS = [[1, 0], [2, 2], [4, 1]];

const Module = { arguments: args };
const page = install(Module);
Module.page = page;

/* iui_key_code_t and the name a browser reports for the key, written out here
 * rather than read back from the glue's own table, so that a wrong entry there
 * is seen
 */
const key_names = {
    8: "Backspace", 9: "Tab", 13: "Enter", 27: "Escape", 127: "Delete",
    256: "ArrowLeft", 257: "ArrowRight", 258: "ArrowUp", 259: "ArrowDown",
    260: "Home", 261: "End",
};

let held = 0; /* buttons down, as MouseEvent.buttons */
let x = 0, y = 0; /* the pointer */
const noop = () => {};
const fail = (message) => { throw new Error(message); };

/* Event numbers of tests/replay-wasm.c. Returns 1 if a listener took it. */
const senders = [
    /* MOVE */ (a, b) => {
        x = a; y = b;
        return send("mousemove", { clientX: x, clientY: y, buttons: held });
    },
    /* PRESS */ (bits) => {
        let taken = 1;
        for (const [bit, button] of BUTTONS) {
            if (!(bits & bit))
                continue;
            held |= bit;
            taken &= send("mousedown", { clientX: x, clientY: y, button, buttons: held,
                                         preventDefault: noop });
        }
        return taken;
    },
    /* RELEASE */ (bits) => {
        let taken = 1;
        for (const [bit, button] of BUTTONS) {
            if (!(bits & bit))
                continue;
            held &= ~bit;
            taken &= send("mouseup", { clientX: x, clientY: y, button, buttons: held });
        }
        return taken;
    },
    /* KEY */ (code, modifiers) => send("keydown", {
        key: key_names[code] || fail("no browser key name for code " + code), preventDefault: noop,
        ctrlKey: !!(modifiers & 1), shiftKey: !!(modifiers & 2), altKey: !!(modifiers & 4),
    }),
    /* CHAR */ (cp) => send("keypress", {
        key: String.fromCodePoint(cp), ctrlKey: false, metaKey: false,
    }),
    /* TEXT */ (a, b, text) => send("compositionend", { data: text, target: page.canvas }),
    /* WHEEL: steps of IUI_PORT_WHEEL_STEP; a browser reports 100 pixels a step
     * and the opposite sign
     */
    /* WHEEL */ (dx, dy) => send("wheel", {
        deltaMode: 0, deltaX: -dx * 100, deltaY: -dy * 100, preventDefault: noop,
    }),
];

/* The port reports a key or a code point its queue has no room for through the
 * result of its export; the glue ignores it, so note it here
 */
let dropped = false;
Module.onRuntimeInitialized = () => {
    for (const name of ["_iui_wasm_key", "_iui_wasm_char"]) {
        const port = Module[name];
        Module[name] = (...args) => {
            const queued = port(...args);
            dropped = dropped || !queued;
            return queued;
        };
    }
};

function send(name, event) {
    if (!page.listeners[name] || !page.listeners[name].length)
        return 0;
    dropped = false;
    page.dispatch(name, event);
    return dropped ? 0 : 1;
}

Module.replay = { send: (kind, a, b, text) => senders[kind](a, b, text) };
Module.onExit = (code) => { process.exitCode = code; };

require(path.resolve(file))(Module).catch((e) => {
    process.stderr.write(String(e && e.stack || e) + "\n");
    process.exitCode = 1;
});
