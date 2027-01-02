/*
 * Tests of assets/web/iui-wasm.js that need no browser: the framebuffer
 * conversion (padded rows, ARGB8888 and RGB565), device-pixel-ratio tracking,
 * pointer scaling and wheel normalization. Run: node tests/test-wasm-glue.js
 */
"use strict";
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const assert = require("assert");

function load() {
    const canvas = {
        style: {}, width: 0, height: 0,
        rect: { left: 10, top: 20, width: 100, height: 50 },
        addEventListener() {},
        getBoundingClientRect() { return this.rect; },
        getContext() {
            return {
                createImageData: (w, h) => ({
                    width: w, height: h, data: new Uint8ClampedArray(w * h * 4),
                }),
                putImageData(image) { canvas.put = image; },
            };
        },
    };
    const window = { devicePixelRatio: 1, addEventListener() {} };
    const sandbox = {
        window, module: { exports: {} }, console: { log() {}, error() {} },
        document: {
            getElementById: () => canvas,
            addEventListener() {},
        },
    };
    vm.createContext(sandbox);
    const file = path.join(__dirname, "..", "assets", "web", "iui-wasm.js");
    vm.runInContext(fs.readFileSync(file, "utf8"), sandbox);
    return { C: sandbox.module.exports.IuiCanvas, canvas, window };
}

/* Values from the sandbox have another Object prototype */
const eq = (a, b) => assert.strictEqual(JSON.stringify(a), JSON.stringify(b));
const rgba = (img) => Array.from(new Uint8ClampedArray(img.data.buffer));

/* ARGB8888 rows padded to 16 bytes: the padding must not be read */
{
    const { C, canvas } = load();
    C.init(3, 2);
    const mem = new ArrayBuffer(64);
    const w32 = new Uint32Array(mem, 8);
    w32.fill(0xDEADBEEF);
    w32.set([0xFF112233, 0x80FF0000, 0x0000FF00], 0); /* row 0 */
    w32.set([0xFFABCDEF, 0xFF000000, 0xFFFFFFFF], 4); /* row 1 */
    C.present(mem, 8, 3, 2, 16, 0);
    eq(rgba(canvas.put), [
        0x11, 0x22, 0x33, 0xFF, /* 0xFF112233 */
        0xFF, 0x00, 0x00, 0x80, /* 0x80FF0000 */
        0x00, 0xFF, 0x00, 0x00, /* 0x0000FF00 */
        0xAB, 0xCD, 0xEF, 0xFF,
        0x00, 0x00, 0x00, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF,
    ]);
}

/* RGB565 rows padded to 8 bytes (w = 3: 6 bytes of pixels) */
{
    const { C, canvas } = load();
    C.init(3, 2);
    const mem = new ArrayBuffer(32);
    const h16 = new Uint16Array(mem, 4);
    h16.fill(0xFFFF);
    h16.set([0xF800, 0x07E0, 0x001F], 0);
    h16.set([0x0000, 0xFFFF, 0x8410], 4);
    C.present(mem, 4, 3, 2, 8, 1);
    eq(rgba(canvas.put), [
        0xFF, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0xFF,
        0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x84, 0x82, 0x84, 0xFF,
    ]);
}

/* The canvas follows the device pixel ratio once told to */
{
    const { C, canvas, window } = load();
    C.init(100, 50);
    assert.strictEqual(canvas.width, 100);
    eq(C.pixelSize(), { width: 100, height: 50 });
    window.devicePixelRatio = 1.5;
    /* The canvas keeps its size until the backend has a framebuffer for it */
    eq(C.pixelSize(), { width: 150, height: 75 });
    assert.strictEqual(canvas.width, 100);
    C.resizeBacking();
    eq([canvas.width, canvas.height], [150, 75]);
    window.devicePixelRatio = 2;
    C.resizeBacking();
    eq([canvas.width, canvas.height], [200, 100]);
}

/* Pointer positions are logical whatever the CSS size of the canvas */
{
    const { C, canvas } = load();
    C.init(200, 100); /* drawn 100x50 CSS pixels on the page: scaled by 2 */
    eq(C.position({ clientX: 60, clientY: 45 }), { x: 100, y: 50 });
    /* A 2 px border: the drawable area starts inside it */
    canvas.rect = { left: 0, top: 0, width: 204, height: 104 };
    canvas.clientLeft = canvas.clientTop = 2;
    canvas.clientWidth = 200;
    canvas.clientHeight = 100;
    eq(C.position({ clientX: 7.9, clientY: 9.2 }), { x: 5, y: 7 });
}

/* One wheel step is 20 units in every deltaMode; a browser's page-down
 * (positive deltaY) is a negative library delta, which scrolls toward the end
 */
{
    const { C } = load();
    const near = (a, b) => assert.ok(Math.abs(a - b) < 1e-9, a + " vs " + b);
    near(C.wheel({ deltaMode: 0, deltaX: 0, deltaY: 100 }).y, -20);
    near(C.wheel({ deltaMode: 1, deltaX: 0, deltaY: 3 }).y, -20);
    near(C.wheel({ deltaMode: 2, deltaX: 0, deltaY: 1 }).y, -100);
    near(C.wheel({ deltaMode: 0, deltaX: -50, deltaY: 0 }).x, 10);
}

console.log("wasm glue: ok");
