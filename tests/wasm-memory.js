/*
 * Linear memory of the WebAssembly example, measured by running it under Node.
 *
 *   node tests/wasm-memory.js <probe.js> <frames> <dpr>[,<dpr>...] [refuse]
 *
 * <probe.js> is the example linked with _sbrk exported (mk/wasm.mk). The
 * example runs in the page of tests/wasm-dom.js at the first device pixel
 * ratio until it has presented <frames> frames. A page that changes its ratio
 * (a zoom, a move to another display) is run by listing more: after each
 * change the example must present a frame at the new size and <frames> more
 * frames. With "refuse" the linear memory cannot grow: every request for more
 * is refused, as on a device that is out of memory, and a ratio whose
 * framebuffer does not fit in the initial size leaves the page at its last size.
 * Then one JSON line is printed:
 *
 *   used   bytes the module has claimed from linear memory (the top of its
 *          heap: static data, stack and every allocation still mapped)
 *   total  size of the linear memory
 *   width, height  size of the last framebuffer in physical pixels
 *   sizes  the framebuffer sizes presented, in order, without repeats
 *   clipped  frames presented at another size than the canvas had
 *   refused  requests for more memory that were refused
 */
"use strict";
const path = require("path");
const { install } = require("./wasm-dom.js");

const [, , file, framesArg, dprArg, mode] = process.argv;
const frames = Number(framesArg);
const ratios = String(dprArg).split(",").map(Number);
if (!file || !(frames > 0) || !ratios.every((r) => r > 0)) {
    process.stderr.write("usage: wasm-memory.js <probe.js> <frames> <dpr>[,<dpr>...] [refuse]\n");
    process.exit(1);
}

/* Growing is refused the way the engine refuses it: by a RangeError, which the
 * runtime turns into a failed allocation */
let refused = 0;
if (mode === "refuse") {
    WebAssembly.Memory.prototype.grow = function () {
        refused++;
        throw new RangeError("memory growth refused by the test");
    };
}

const Module = {};
const page = install(Module, { width: 800, height: 600, dpr: ratios[0] });
const deadline = setTimeout(() => {
    process.stderr.write("wasm-memory: timed out after " + page.presented + " frames\n");
    process.exit(1);
}, 60000);

let step = 0; /* the ratio in use, as an index of ratios */
let target = frames; /* presented frames that end this step */
require(path.resolve(file))(Module).then(() => {
    const wait = setInterval(() => {
        if (page.presented < target)
            return;
        if (step + 1 < ratios.length) {
            /* The next ratio: the page changes it, the port follows */
            window.devicePixelRatio = ratios[++step];
            target = page.presented + frames;
            return;
        }
        clearInterval(wait);
        clearTimeout(deadline);
        const used = Module._sbrk(0);
        process.stdout.write(JSON.stringify({
            used, total: page.memory, width: page.image.width, height: page.image.height,
            frames: page.presented, dpr: ratios[step], sizes: page.sizes, clipped: page.clipped, refused,
        }) + "\n");
        process.exit(0);
    }, 5);
});
