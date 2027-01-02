/*
 * libiui WebAssembly JavaScript Glue Code
 *
 * Provides the canvas, frame presentation and event handling for the WASM
 * backend. The backend draws into a framebuffer in WebAssembly memory; this
 * code only copies it to the canvas.
 * Pattern inspired by Mado's mado-wasm.js.
 */

/* Canvas presentation module */
const IuiCanvas = {
    canvas: null,
    ctx: null,
    image: null, /* ImageData the framebuffer is converted into */
    dpr: 1, /* Device pixel ratio */

    /* Convert a framebuffer into RGBA bytes. The rows start pitch bytes apart
     * at byte offset ptr of memory, and may be padded, so only the width
     * pixels of each row are read. format is iui_pixel_format_t: 0 for
     * 0xAARRGGBB words (little-endian, straight alpha), 1 for opaque RGB565
     * half-words. dst is a Uint32Array of width * height words; its bytes are
     * R, G, B, A, i.e. the words 0xAABBGGRR.
     */
    convert: function (memory, ptr, width, height, pitch, format, dst) {
        if (format === 1) {
            const half = pitch >> 1;
            const src = new Uint16Array(memory, ptr, half * (height - 1) + width);
            for (let y = 0; y < height; y++) {
                for (let x = 0, i = y * half, o = y * width; x < width; x++) {
                    const p = src[i + x];
                    const r = (p >> 11) & 0x1F;
                    const g = (p >> 5) & 0x3F;
                    const b = p & 0x1F;
                    /* Repeat the top bits into the low ones, as
                     * iui_rgb565_decode() does.
                     */
                    dst[o + x] = 0xFF000000 |
                        (((b << 3) | (b >> 2)) << 16) |
                        (((g << 2) | (g >> 4)) << 8) |
                        ((r << 3) | (r >> 2));
                }
            }
            return;
        }
        const words = pitch >> 2;
        const src = new Uint32Array(memory, ptr, words * (height - 1) + width);
        for (let y = 0; y < height; y++) {
            for (let x = 0, i = y * words, o = y * width; x < width; x++) {
                const p = src[i + x];
                dst[o + x] = ((p & 0xFF00FF00) | ((p >>> 16) & 0xFF) |
                              ((p & 0xFF) << 16)) >>> 0;
            }
        }
    },

    /* Copy the framebuffer at byte offset ptr of the WebAssembly memory buffer
     * to the canvas. The canvas is width x height physical pixels, so it is
     * not scaled; putImageData ignores the context transform. pitch and
     * format are as for convert().
     */
    present: function (memory, ptr, width, height, pitch, format) {
        if (!this.ctx)
            return;
        if (!this.image || this.image.width !== width ||
            this.image.height !== height)
            this.image = this.ctx.createImageData(width, height);

        /* Memory can grow between frames: the caller passes the current buffer
         * and it is viewed anew each time.
         */
        this.convert(memory, ptr, width, height, pitch, format,
                     new Uint32Array(this.image.data.buffer));
        this.ctx.putImageData(this.image, 0, 0);
    },

    /* Size the canvas in physical pixels from the device pixel ratio, with the
     * CSS size, in logical pixels, unchanged.
     */
    resizeBacking: function () {
        this.dpr = window.devicePixelRatio || 1;
        var size = this.pixelSize();
        this.canvas.width = size.width;
        this.canvas.height = size.height;
        this.image = null;
    },

    /* The canvas size, in physical pixels, the current device pixel ratio
     * calls for (browser zoom, a window moved to another display change it).
     * The backend sizes its framebuffer to it, then calls resizeBacking().
     */
    pixelSize: function () {
        var dpr = window.devicePixelRatio || 1;
        return {
            width: Math.round(this.width * dpr),
            height: Math.round(this.height * dpr)
        };
    },

    /* Logical position of a mouse event on the canvas, in the units the
     * backend works in (the size passed to init), whatever the CSS size of the
     * canvas is on the page.
     */
    position: function (e) {
        if (!this.canvas)
            return { x: 0, y: 0 };
        /* The drawable area is inside the border */
        var rect = this.canvas.getBoundingClientRect();
        var left = rect.left + (this.canvas.clientLeft || 0);
        var top = rect.top + (this.canvas.clientTop || 0);
        var w = this.canvas.clientWidth || rect.width;
        var h = this.canvas.clientHeight || rect.height;
        var sx = w > 0 ? this.width / w : 1;
        var sy = h > 0 ? this.height / h : 1;
        return {
            x: Math.floor((e.clientX - left) * sx),
            y: Math.floor((e.clientY - top) * sy)
        };
    },

    /* A wheel event in the units of IUI_PORT_WHEEL_STEP per step (the backend
     * sets wheelStep from it). Browsers
     * report pixels (about 100 per step), lines (3 per step) or pages, as
     * deltaMode says; a page counts as 5 steps. The library's sign is the
     * opposite of a browser's (positive deltaY is down), so both are negated.
     */
    wheelStep: 20,
    wheel: function (e) {
        var k;
        switch (e.deltaMode) {
            case 1: k = this.wheelStep / 3; break;
            case 2: k = this.wheelStep * 5; break;
            default: k = this.wheelStep / 100; break;
        }
        return { x: -e.deltaX * k, y: -e.deltaY * k };
    },

    /* Initialize Canvas context */
    init: function (width, height) {
        console.log("[IuiCanvas] init() called with " + width + "x" + height);
        if (typeof addConsoleLine === "function") {
            addConsoleLine("Canvas init: " + width + "x" + height, false);
        }

        this.canvas = document.getElementById("iui-canvas");
        if (!this.canvas) {
            /* Create canvas if not found */
            this.canvas = document.createElement("canvas");
            this.canvas.id = "iui-canvas";
            document.body.appendChild(this.canvas);
        }

        this.width = width;
        this.height = height;
        /* Set canvas size (CSS pixels) */
        this.canvas.style.width = width + "px";
        this.canvas.style.height = height + "px";

        /* Set actual canvas size (physical pixels for HiDPI) */
        this.resizeBacking();

        this.ctx = this.canvas.getContext("2d");

        /* Setup event listeners, once: a second init must not double them */
        if (this.eventsCanvas !== this.canvas) {
            this.setupEvents();
            this.eventsCanvas = this.canvas;
        }

        console.log("[IuiCanvas] Canvas initialized: " + width + "x" + height + " (DPR: " + this.dpr + ")");
        return true;
    },

    /* Setup event listeners */
    setupEvents: function () {
        var canvas = this.canvas;
        var self = this;

        /* Mouse motion - get fresh bounding rect each event for scroll/resize handling */
        canvas.addEventListener("mousemove", function (e) {
            var p = self.position(e);
            Module._iui_wasm_mouse_motion(p.x, p.y, e.buttons);
        });

        /* Mouse button down */
        canvas.addEventListener("mousedown", function (e) {
            e.preventDefault();
            var p = self.position(e);
            Module._iui_wasm_mouse_button(p.x, p.y, e.button, 1);
        });

        /* Mouse button up, also outside the canvas, so a drag begun on the
         * canvas ends where the button is released. The port ignores the
         * release of a button not pressed on the canvas.
         */
        window.addEventListener("mouseup", function (e) {
            var p = self.position(e);
            Module._iui_wasm_mouse_button(p.x, p.y, e.button, 0);
        });

        /* Mouse wheel */
        canvas.addEventListener("wheel", function (e) {
            var d = self.wheel(e);
            Module._iui_wasm_scroll(d.x, d.y);
            e.preventDefault();
        }, { passive: false });

        /* Keyboard events */
        document.addEventListener("keydown", function (e) {
            var key = self.mapKey(e.key);
            if (key !== 0) {
                /* Match iui_modifier_t in include/iui.h. */
                var modifiers = (e.ctrlKey ? 1 : 0) |
                                (e.shiftKey ? 2 : 0) |
                                (e.altKey ? 4 : 0);
                Module._iui_wasm_key(key, modifiers);
                e.preventDefault();
            }
        });

        /* A printable key may use a UTF-16 surrogate pair. */
        document.addEventListener("keypress", function (e) {
            if (!e.ctrlKey && !e.metaKey && [...e.key].length === 1) {
                Module._iui_wasm_char(e.key.codePointAt(0));
            }
        });

        /* Text composed by an input method arrives whole, not as keypresses. */
        document.addEventListener("compositionend", function (e) {
            var t = e.target;
            var foreign = t && t !== canvas &&
                (t.isContentEditable || t.tagName === "INPUT" ||
                 t.tagName === "TEXTAREA");
            if (e.data && !foreign) {
                for (const c of e.data)
                    Module._iui_wasm_char(c.codePointAt(0));
            }
        });

        /* Prevent context menu on canvas */
        canvas.addEventListener("contextmenu", function (e) {
            e.preventDefault();
        });

        console.log("[libiui] Event handlers initialized");
    },

    /* Match iui_key_code_t in include/iui.h. */
    mapKey: function (key) {
        switch (key) {
            case "Backspace": return 8;
            case "Tab": return 9;
            case "Enter": return 13;
            case "Escape": return 27;
            case "Delete": return 127;
            case "ArrowLeft": return 256;
            case "ArrowRight": return 257;
            case "ArrowUp": return 258;
            case "ArrowDown": return 259;
            case "Home": return 260;
            case "End": return 261;
            default: return 0;
        }
    },

    /* Cleanup */
    destroy: function () {
        this.canvas = null;
        this.ctx = null;
        this.image = null;
    }
};

/* Let tests load this file in Node */
if (typeof module !== "undefined" && module.exports)
    module.exports = { IuiCanvas: IuiCanvas };

/* Emscripten Module configuration */
var Module = Module || {};

/* Tell Emscripten where to find the WASM file */
Module.locateFile = function (path, prefix) {
    console.log("[libiui] locateFile: " + path + " (prefix: " + prefix + ")");
    /* Use provided prefix to support different deployment paths */
    return prefix + path;
};

/* Error handling */
Module.onAbort = function (what) {
    console.error("[libiui] ABORT: " + what);
    if (typeof addConsoleLine === "function") {
        addConsoleLine("ABORT: " + what, true);
    }
};

/* Called when WebAssembly module is ready */
Module.onRuntimeInitialized = function () {
    console.log("[libiui] WebAssembly runtime initialized");

    /* Event handlers are initialized in IuiCanvas.init() called from C code */
    /* Main loop is started by C code via emscripten_set_main_loop_arg */
};

/* Monitor loading progress */
Module.monitorRunDependencies = function (left) {
    console.log("[libiui] Run dependencies remaining: " + left);
};

/* Print output to console */
Module.print = function (text) {
    console.log("[C stdout] " + text);
    if (typeof addConsoleLine === "function") {
        addConsoleLine("[C] " + text, false);
    }
};

/* Print errors to console */
Module.printErr = function (text) {
    console.error("[C stderr] " + text);
    if (typeof addConsoleLine === "function") {
        addConsoleLine("[C err] " + text, true);
    }
};

/* Intercept ALL console.log to capture EM_ASM output */
(function() {
    var originalLog = console.log;
    var originalError = console.error;
    console.log = function() {
        originalLog.apply(console, arguments);
        /* Forward important messages to on-page console */
        var msg = Array.prototype.slice.call(arguments).join(" ");
        if (msg.indexOf("[example]") >= 0 || msg.indexOf("[libiui]") >= 0 || msg.indexOf("[IuiCanvas]") >= 0) {
            if (typeof addConsoleLine === "function") {
                addConsoleLine(msg, false);
            }
        }
    };
    console.error = function() {
        originalError.apply(console, arguments);
        var msg = Array.prototype.slice.call(arguments).join(" ");
        if (typeof addConsoleLine === "function") {
            addConsoleLine("ERROR: " + msg, true);
        }
    };
})();

/* Canvas element reference */
Module.canvas = (function () {
    return document.getElementById("iui-canvas");
})();

/* Global error handler */
window.onerror = function (msg, url, line, col, error) {
    console.error("[iui-wasm.js] ERROR: " + msg + " at " + url + ":" + line + ":" + col);
    if (typeof addConsoleLine === "function") {
        addConsoleLine("ERROR: " + msg, true);
    }
    return false;
};

/* Handle promise rejections */
window.onunhandledrejection = function (event) {
    console.error("[iui-wasm.js] Unhandled rejection: " + event.reason);
    if (typeof addConsoleLine === "function") {
        addConsoleLine("Unhandled rejection: " + event.reason, true);
    }
};

console.log("[iui-wasm.js] Module configured, waiting for libiui_example.js...");
if (typeof addConsoleLine === "function") {
    addConsoleLine("Module configured, loading WASM...", false);
}
