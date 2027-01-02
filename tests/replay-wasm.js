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
const { makeSenders } = require("./replay-events.js");

const [, , file, ...args] = process.argv;
if (!file || args.length !== 3) {
    process.stderr.write("usage: replay-wasm.js <replay.js> <adapter> <script> <out-dir>\n");
    process.exit(1);
}

const Module = { arguments: args };
const page = install(Module);
Module.page = page;

const noop = () => {};

/* Event numbers of tests/replay-wasm.c. The DOM events are fakes that carry
 * what the glue reads; a listener that took one makes the result 1.
 */
const senders = makeSenders((name, init) => send(name, Object.assign({
    preventDefault: noop,
    target: name === "compositionend" ? page.canvas : undefined,
}, init)));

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
