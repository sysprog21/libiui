/*
 * A page for the WebAssembly build to run in under Node: just enough of window
 * and document for assets/web/iui-wasm.js, which is loaded unchanged. The
 * canvas keeps the listeners the glue registers and the last image it was
 * given, so a test can send events the way a browser does and read back what
 * the glue presented. Used by tests/wasm-memory.js.
 */
"use strict";
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const GLUE = path.join(__dirname, "..", "assets", "web", "iui-wasm.js");

/* Install window, document and the glue in the global scope. @module is the
 * Emscripten Module, which the glue calls for events. Returns the page.
 */
function install(module, options) {
    const opts = Object.assign({ width: 0, height: 0, dpr: 1 }, options);
    const listeners = {};
    const on = (name, fn) => { (listeners[name] = listeners[name] || []).push(fn); };
    const page = {
        listeners,
        image: null, /* the last ImageData put on the canvas */
        presented: 0, /* how many frames were put there */
        clipped: 0, /* frames whose size was not the canvas's */
        sizes: [], /* their sizes, "WxH", without repeats */
        memory: 0, /* largest WebAssembly memory buffer seen at a present */
        dispatch(name, event) {
            for (const fn of listeners[name] || [])
                fn(event);
        },
    };
    const canvas = {
        style: {}, width: 0, height: 0,
        clientLeft: 0, clientTop: 0,
        get clientWidth() { return opts.width || this.width; },
        get clientHeight() { return opts.height || this.height; },
        addEventListener: on,
        getBoundingClientRect() {
            return { left: 0, top: 0, width: this.clientWidth, height: this.clientHeight };
        },
        getContext() {
            return {
                createImageData: (w, h) => ({
                    width: w, height: h, data: new Uint8ClampedArray(w * h * 4),
                }),
                putImageData(image) {
                    page.image = image;
                    page.presented++;
                    if (image.width !== canvas.width || image.height !== canvas.height)
                        page.clipped++;
                    const size = image.width + "x" + image.height;
                    if (page.sizes[page.sizes.length - 1] !== size)
                        page.sizes.push(size);
                },
            };
        },
    };
    page.canvas = canvas;
    const noop = () => {};
    globalThis.window = {
        devicePixelRatio: opts.dpr,
        addEventListener: on,
    };
    globalThis.document = {
        getElementById: () => canvas,
        createElement: () => canvas,
        body: { appendChild: noop },
        addEventListener: on,
    };
    globalThis.Module = module;

    /* The glue logs every call; only errors stay */
    console.log = noop;
    vm.runInThisContext(fs.readFileSync(GLUE, "utf8"), { filename: GLUE });
    /* The glue replaced the printers with ones that prefix and log */
    module.print = (text) => process.stdout.write(text + "\n");
    module.printErr = (text) => process.stderr.write(text + "\n");
    module.onAbort = (what) => process.stderr.write("abort: " + what + "\n");

    /* Note the WebAssembly memory at every present, whichever way it grew */
    const present = IuiCanvas.present;
    IuiCanvas.present = function (memory, ...rest) {
        page.memory = Math.max(page.memory, memory.byteLength);
        return present.call(this, memory, ...rest);
    };
    return page;
}

module.exports = { install, GLUE };
