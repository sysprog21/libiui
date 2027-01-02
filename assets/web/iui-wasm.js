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

    /* Copy the ARGB32 framebuffer at byte offset ptr of the WebAssembly memory
     * buffer to the canvas. The canvas is width x height physical pixels, so it is
     * not scaled; putImageData ignores the context transform.
     */
    present: function (memory, ptr, width, height) {
        if (!this.ctx)
            return;
        if (!this.image || this.image.width !== width ||
            this.image.height !== height)
            this.image = this.ctx.createImageData(width, height);

        /* Memory can grow between frames: the caller passes the current buffer
         * and it is viewed anew each time. The
         * framebuffer is little-endian 0xAARRGGBB and ImageData wants the bytes
         * R, G, B, A, i.e. 0xAABBGGRR: swap red and blue.
         */
        const src = new Uint32Array(memory, ptr, width * height);
        const dst = new Uint32Array(this.image.data.buffer);
        for (let i = 0; i < dst.length; i++) {
            const p = src[i];
            dst[i] = (p & 0xFF00FF00) | ((p >>> 16) & 0xFF) | ((p & 0xFF) << 16);
        }
        this.ctx.putImageData(this.image, 0, 0);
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
        this.dpr = window.devicePixelRatio || 1;

        /* Set canvas size (CSS pixels) */
        this.canvas.style.width = width + "px";
        this.canvas.style.height = height + "px";

        /* Set actual canvas size (physical pixels for HiDPI) */
        this.canvas.width = Math.round(width * this.dpr);
        this.canvas.height = Math.round(height * this.dpr);

        this.ctx = this.canvas.getContext("2d");
        this.image = null;

        /* Setup event listeners */
        this.setupEvents();

        console.log("[IuiCanvas] Canvas initialized: " + width + "x" + height + " (DPR: " + this.dpr + ")");
        return true;
    },

    /* Setup event listeners */
    setupEvents: function () {
        var canvas = this.canvas;
        var self = this;

        /* Mouse motion - get fresh bounding rect each event for scroll/resize handling */
        canvas.addEventListener("mousemove", function (e) {
            var rect = canvas.getBoundingClientRect();
            var x = Math.floor(e.clientX - rect.left);
            var y = Math.floor(e.clientY - rect.top);
            var buttons = e.buttons;
            Module._iui_wasm_mouse_motion(x, y, buttons);
        });

        /* Mouse button down */
        canvas.addEventListener("mousedown", function (e) {
            e.preventDefault();
            var rect = canvas.getBoundingClientRect();
            var x = Math.floor(e.clientX - rect.left);
            var y = Math.floor(e.clientY - rect.top);
            Module._iui_wasm_mouse_button(x, y, e.button, 1);
        });

        /* Mouse button up, also outside the canvas, so a drag begun on the
         * canvas ends where the button is released. The port ignores the
         * release of a button not pressed on the canvas.
         */
        window.addEventListener("mouseup", function (e) {
            var rect = canvas.getBoundingClientRect();
            var x = Math.floor(e.clientX - rect.left);
            var y = Math.floor(e.clientY - rect.top);
            Module._iui_wasm_mouse_button(x, y, e.button, 0);
        });

        /* Mouse wheel */
        canvas.addEventListener("wheel", function (e) {
            Module._iui_wasm_scroll(e.deltaX, e.deltaY);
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
