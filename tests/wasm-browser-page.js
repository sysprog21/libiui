/*
 * The replay program of mk/wasm.mk in a browser page (tests/wasm-browser.html).
 *
 * window.runReplay(script, adapter) runs one script of tests/replay (the text
 * of the file) on a new instance of the program: every event is a real DOM event
 * dispatched on the page, handled by assets/web/iui-wasm.js, and the frame read
 * after each step is what getImageData returns for the canvas the glue drew
 * on, so the whole presentation path is part of the comparison. The result is
 * { status, frames, log, stderr }: frames is the base64 of frames.rgba.
 */
"use strict";

/* A frame is fresh from the present of the glue until it is read */
let fresh = false;
const present = IuiCanvas.present;
IuiCanvas.present = function (...args) {
    present.apply(this, args);
    fresh = true;
};

/* The adapter of tests/replay-wasm.c reads and clears Module.page.image */
const page = {
    get image() {
        if (!fresh || !IuiCanvas.ctx)
            return null;
        const { width, height } = IuiCanvas.canvas;
        return IuiCanvas.ctx.getImageData(0, 0, width, height);
    },
    set image(value) {
        fresh = false;
    },
};

/* Dispatch a DOM event the way a browser would: the mouse on the canvas or,
 * for a release, the window, keys and text on the document
 */
function dispatch(name, init) {
    const canvas = IuiCanvas.canvas;
    const box = canvas.getBoundingClientRect();
    const at = {
        clientX: box.left + canvas.clientLeft + (init.clientX || 0),
        clientY: box.top + canvas.clientTop + (init.clientY || 0),
    };
    const options = Object.assign({ bubbles: true, cancelable: true }, init, at);
    switch (name) {
    case "mousemove":
    case "mousedown":
        return canvas.dispatchEvent(new MouseEvent(name, options));
    case "mouseup":
        return window.dispatchEvent(new MouseEvent(name, options));
    case "wheel":
        return canvas.dispatchEvent(new WheelEvent(name, options));
    case "compositionend":
        return document.dispatchEvent(new CompositionEvent(name, options));
    default:
        return document.dispatchEvent(new KeyboardEvent(name, options));
    }
}

function toBase64(bytes) {
    let text = "";
    for (let i = 0; i < bytes.length; i += 0x8000)
        text += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
    return btoa(text);
}

async function runReplay(script, adapter) {
    let status = null;
    let stderr = "";
    let dropped = false;
    const senders = makeSenders((name, init) => {
        dropped = false;
        dispatch(name, init);
        return dropped ? 0 : 1;
    });
    /* The glue reads the global Module at every event */
    const module = window.Module = {
        arguments: [adapter, "/script.rpl", "/out"],
        print() {},
        printErr(text) { stderr += text + "\n"; },
        onExit(code) { status = code; },
        page,
        replay: { send: (kind, a, b, text) => senders[kind](a, b, text) },
        preRun: [() => {
            module.FS.mkdir("/out");
            module.FS.writeFile("/script.rpl", script);
        }],
        /* The port reports a key or a code point its queue has no room for
         * through the result of its export, which the glue ignores
         */
        onRuntimeInitialized() {
            for (const name of ["_iui_wasm_key", "_iui_wasm_char"]) {
                const port = module[name];
                module[name] = (...args) => {
                    const queued = port(...args);
                    dropped = dropped || !queued;
                    return queued;
                };
            }
        },
    };
    fresh = false;
    await createIuiModule(module);
    if (status === null)
        return { status: 1, frames: "", log: "", stderr: stderr + "the program did not exit\n" };
    const files = status === 0
        ? { frames: module.FS.readFile("/out/frames.rgba"), log: module.FS.readFile("/out/actions.log", { encoding: "utf8" }) }
        : { frames: new Uint8Array(0), log: "" };
    return { status, frames: toBase64(files.frames), log: files.log, stderr };
}

window.runReplay = runReplay;
