/*
 * The WebAssembly port in a real browser: headless Chromium driven by
 * Playwright. Run by scripts/check-wasm-browser.py, which serves the pages.
 *
 *   node tests/wasm-browser.js <base-url> <out-dir> <initial-memory> <script>...
 *
 * 1. Each replay script runs on the replay program (tests/wasm-browser-page.js),
 *    built once per surface format (ARGB8888 and RGB565), with real DOM events;
 *    the canvas pixels after every step go to <out-dir>/<format>/<script>/
 *    frames.rgba with the action log, for the caller to compare with the
 *    headless port.
 * 2. The example page (assets/web/index.html) runs while the device pixel ratio
 *    changes under it (Chromium's device emulation, as a zoom or a move to
 *    another display would). At each ratio the canvas must have the physical
 *    size, keep its CSS size, and hold, after every frame, the pixels of the
 *    framebuffer the module handed over, converted here independently of the
 *    glue; and the WebAssembly memory must stay at its initial size.
 *
 * One JSON line is printed. Exit status: 0 all passed, 1 a failure, 3 Playwright
 * or its Chromium is not installed (the reason is on stderr).
 */
"use strict";
const fs = require("fs");
const path = require("path");
const { createRequire } = require("module");

const UNAVAILABLE = 3;
const [, , base, outDir, initialArg, ...scripts] = process.argv;
if (!base || !outDir || !(Number(initialArg) > 0) || !scripts.length) {
    process.stderr.write("usage: wasm-browser.js <base-url> <out-dir> <initial-memory> <script>...\n");
    process.exit(1);
}
const INITIAL_MEMORY = Number(initialArg);
const WIDTH = 800, HEIGHT = 600; /* the example's window */
const RATIOS = [1, 2, 3, 4, 2, 1];
const FRAMES = 5; /* presented and checked at each ratio */
const TIMEOUT = 60000;
/* The replay program of each surface format: adapter, page query, and the
 * directory of its frames under <out-dir> */
const FORMATS = [["wasm", "", "argb"], ["wasm-rgb565", "?rgb565", "rgb565"]];

/* Playwright is not a dependency of the repository: look in the directory
 * named by IUI_BROWSER_TOOLS, in .build/browser-tools and where node looks
 */
function loadPlaywright() {
    const roots = [process.env.IUI_BROWSER_TOOLS,
                   path.join(__dirname, "..", ".build", "browser-tools"),
                   __dirname].filter(Boolean);
    for (const root of roots) {
        try {
            return createRequire(path.join(path.resolve(root), "noop.js"))("playwright");
        } catch (e) {
            if (e.code !== "MODULE_NOT_FOUND")
                throw e;
        }
    }
    return null;
}

/* In the page: count the presented frames, and check each against the bytes the
 * module gave the glue. The glue turns 0xAARRGGBB words into RGBA bytes; this
 * does the same by its own arithmetic, so a wrong glue shows.
 */
function watchFrames() {
    const probe = window.probe = {
        frames: 0, bad: 0, detail: "", memory: 0, size: "", distinct: 0, cssWidth: "",
    };
    const present = IuiCanvas.present;
    IuiCanvas.present = function (memory, ptr, width, height, pitch, format) {
        present.apply(this, arguments);
        const canvas = this.canvas;
        const fail = (why) => { probe.bad++; probe.detail = probe.detail || why; };
        probe.frames++;
        probe.memory = Math.max(probe.memory, memory.byteLength);
        probe.size = canvas.width + "x" + canvas.height;
        probe.cssWidth = canvas.style.width;
        if (format !== 0 || canvas.width !== width || canvas.height !== height)
            return fail("canvas " + probe.size + " for a " + width + "x" + height + " frame");
        const got = this.ctx.getImageData(0, 0, width, height).data;
        const words = pitch >> 2;
        const src = new Uint32Array(memory, ptr, words * (height - 1) + width);
        const colors = new Set();
        for (let y = 0; y < height; y++) {
            for (let x = 0, i = y * words, o = y * width * 4; x < width; x++, o += 4) {
                const p = src[i + x];
                if (got[o] !== ((p >>> 16) & 255) || got[o + 1] !== ((p >>> 8) & 255) ||
                    got[o + 2] !== (p & 255) || got[o + 3] !== (p >>> 24)) {
                    return fail("pixel " + x + "," + y + " is " + Array.from(got.subarray(o, o + 4)) +
                                " for " + (p >>> 0).toString(16));
                }
                if (colors.size < 64)
                    colors.add(p);
            }
        }
        probe.distinct = colors.size;
    };
}

async function main() {
    const playwright = loadPlaywright();
    if (!playwright) {
        process.stderr.write("playwright is not installed (npm install --prefix .build/browser-tools " +
                             "playwright, then .build/browser-tools/node_modules/.bin/playwright install chromium; IUI_BROWSER_TOOLS names another directory)\n");
        return UNAVAILABLE;
    }
    let browser;
    try {
        browser = await playwright.chromium.launch();
    } catch (e) {
        process.stderr.write("chromium does not start: " + String(e.message).split("\n")[0] +
                             " (.build/browser-tools/node_modules/.bin/playwright install chromium)\n");
        return UNAVAILABLE;
    }
    const result = { chromium: browser.version(), replay: [], example: {}, failures: [] };
    const fail = (message) => result.failures.push(message);
    const problems = []; /* what the example page reported */
    try {
        /* 1. The replay scene on a canvas */
        const context = await browser.newContext({ deviceScaleFactor: 1, viewport: { width: 1024, height: 768 } });
        const errors = [];
        /* Each surface format is a program of its own, in a page of its own */
        for (const [adapter, query, sub] of FORMATS) {
            const replay = await context.newPage();
            replay.on("pageerror", (e) => errors.push(String(e)));
            await replay.goto(base + "/replay.html" + query);
            for (const file of scripts) {
                const name = path.basename(file, ".rpl");
                const text = fs.readFileSync(file, "utf8");
                const run = await replay.evaluate(([t, a]) => window.runReplay(t, a), [text, adapter]);
                result.replay.push({ script: name, adapter, status: run.status });
                if (run.status !== 0) {
                    fail(adapter + " " + name + ": the replay exited with " + run.status + ": " + run.stderr.trim());
                    continue;
                }
                const dir = path.join(outDir, sub, name);
                fs.mkdirSync(dir, { recursive: true });
                fs.writeFileSync(path.join(dir, "frames.rgba"), Buffer.from(run.frames, "base64"));
                fs.writeFileSync(path.join(dir, "actions.log"), run.log);
            }
            await replay.close();
        }
        if (errors.length)
            fail("replay page errors: " + errors.join("; "));
        await context.close();

        /* 2. The example page through changes of the device pixel ratio */
        const view = { width: 1280, height: 900 };
        const shown = await browser.newContext({ deviceScaleFactor: 1, viewport: view });
        const page = await shown.newPage();
        page.on("pageerror", (e) => problems.push(String(e)));
        page.on("console", (m) => { if (m.type() === "error") problems.push(m.text()); });
        await page.goto(base + "/index.html");
        await page.waitForFunction(() => typeof IuiCanvas !== "undefined" && IuiCanvas.ctx, null, { timeout: TIMEOUT });
        await page.evaluate(watchFrames);
        const session = await shown.newCDPSession(page);
        const steps = [];
        for (const ratio of RATIOS) {
            if (ratio !== 1 || steps.length)
                await session.send("Emulation.setDeviceMetricsOverride",
                                   Object.assign({ deviceScaleFactor: ratio, mobile: false }, view));
            const want = WIDTH * ratio + "x" + HEIGHT * ratio;
            /* The port follows the ratio on its next frame, then FRAMES more are checked */
            const seen = await page.evaluate(() => {
                window.probe.bad = 0; /* each ratio is judged on its own frames */
                window.probe.detail = "";
                return window.probe.frames;
            });
            await page.waitForFunction(([size, from, n]) =>
                window.probe.size === size && window.probe.frames >= from + n,
                [want, seen, FRAMES], { timeout: TIMEOUT }).catch(async (e) => {
                throw new Error("ratio " + ratio + ": no " + FRAMES + " frames of " + want + ": " +
                                JSON.stringify(await page.evaluate(() => window.probe)));
            });
            const probe = await page.evaluate(() => Object.assign({}, window.probe, {
                dpr: window.devicePixelRatio, width: IuiCanvas.canvas.width,
            }));
            steps.push({ ratio, size: probe.size, frames: probe.frames, distinct: probe.distinct });
            if (probe.bad)
                fail("ratio " + ratio + ": the canvas differs from the framebuffer: " + probe.detail);
            if (probe.dpr !== ratio)
                fail("ratio " + ratio + ": the page reports devicePixelRatio " + probe.dpr);
            if (probe.cssWidth !== WIDTH + "px")
                fail("ratio " + ratio + ": the canvas CSS width is " + probe.cssWidth + ", not " + WIDTH + "px");
            if (probe.distinct < 8)
                fail("ratio " + ratio + ": the canvas shows " + probe.distinct + " colors, it looks blank");
            if (probe.memory > INITIAL_MEMORY)
                fail("ratio " + ratio + ": WebAssembly memory grew to " + probe.memory + " beyond " + INITIAL_MEMORY);
        }
        result.example = { steps, memory: await page.evaluate(() => window.probe.memory) };
        if (problems.length)
            fail("example page errors: " + problems.join("; "));
    } catch (e) {
        fail(String(e && e.stack || e) + (problems.length ? "\npage: " + problems.join("; ") : ""));
    } finally {
        await browser.close();
    }
    process.stdout.write(JSON.stringify(result) + "\n");
    return result.failures.length ? 1 : 0;
}

main().then((code) => process.exit(code), (e) => {
    process.stderr.write(String(e && e.stack || e) + "\n");
    process.exit(1);
});
