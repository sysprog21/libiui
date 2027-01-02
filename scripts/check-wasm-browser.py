#!/usr/bin/env python3
"""Present the WebAssembly port in a headless Chromium and compare the canvas.

  check-wasm-browser.py --wasm-dir .build/wasm --build-dir .build/test

tests/wasm-browser.js drives Chromium through Playwright against pages this
script serves from the repository and the build directory (nothing is copied):

  replay   every script of tests/replay runs on the replay program (built for
           ARGB8888 and for RGB565) in a page
           with real DOM events; the pixels read back from the canvas after
           each step are compared with the frames of the headless port, byte
           for byte, and the action logs must be identical. That is exact
           because the framebuffer is opaque: putImageData and getImageData
           keep the bytes of an opaque pixel on a canvas of the default sRGB
           color space, the scene is drawn at device pixel ratio 1 (one
           canvas pixel per framebuffer pixel), and nothing in the path scales
           or color-manages. A translucent framebuffer would come back
           premultiplied and rounded, and a canvas of another color space would
           change the bytes; neither is the case here, so no tolerance is
           allowed.
  example  the example page (assets/web/index.html) runs while the device pixel
           ratio goes 1, 2, 3, 4, 2, 1; at each one the canvas must have the
           physical size and hold the pixels of the framebuffer the module
           handed over, and the WebAssembly memory must stay at its initial
           size. The example is animated, so it is not compared with headless.

Playwright is not a dependency of the repository. Install it where the check
looks, and its Chromium:

  npm install --prefix .build/browser-tools playwright
  .build/browser-tools/node_modules/.bin/playwright install chromium

(IUI_BROWSER_TOOLS names another directory.) Without node, Playwright or the
browser the check is skipped with a message; --require (BROWSER_REQUIRE=1 for
make) makes that a failure.
"""

import argparse
import http.server
import importlib.util
import json
import re
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent
UNAVAILABLE = 3  # tests/wasm-browser.js: no Playwright or no Chromium


def load_parity():
    """scripts/check-parity.py as a module, for its build and its comparisons"""
    spec = importlib.util.spec_from_file_location(
        "check_parity", ROOT / "scripts" / "check-parity.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def initial_memory():
    """-sINITIAL_MEMORY of mk/sources.mk"""
    found = re.search(
        r"-sINITIAL_MEMORY=(\d+)", (ROOT / "mk" / "sources.mk").read_text()
    )
    if not found:
        sys.exit("check-wasm-browser: mk/sources.mk has no -sINITIAL_MEMORY")
    return int(found.group(1))


def routes(wasm_dir):
    """{url path: (file, MIME type)}: the only files the server hands out"""
    web, tests = ROOT / "assets" / "web", ROOT / "tests"
    js, wasm = "text/javascript", "application/wasm"
    return {
        "/index.html": (web / "index.html", "text/html"),
        "/iui-wasm.js": (web / "iui-wasm.js", js),
        "/libiui_example.js": (wasm_dir / "libiui_example", js),
        "/libiui_example.wasm": (wasm_dir / "libiui_example.wasm", wasm),
        "/replay.html": (tests / "wasm-browser.html", "text/html"),
        "/replay-events.js": (tests / "replay-events.js", js),
        "/wasm-browser-page.js": (tests / "wasm-browser-page.js", js),
        "/replay-browser.js": (wasm_dir / "replay-browser.js", js),
        "/replay-browser.wasm": (wasm_dir / "replay-browser.wasm", wasm),
        "/replay-browser-rgb565.js": (wasm_dir / "replay-browser-rgb565.js", js),
        "/replay-browser-rgb565.wasm": (wasm_dir / "replay-browser-rgb565.wasm", wasm),
    }


def serve(table):
    """Start a server on a free local port; returns (server, base URL)"""

    class Handler(http.server.BaseHTTPRequestHandler):
        def reply(self, head):
            entry = table.get(self.path.split("?", 1)[0])
            if entry is None or not entry[0].is_file():
                self.send_error(404)
                return
            body = entry[0].read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", entry[1])
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            if not head:
                self.wfile.write(body)

        def do_GET(self):
            self.reply(False)

        def do_HEAD(self):
            self.reply(True)

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_address[1]}"


def skip(message, require):
    """Report that the check cannot run here; a failure when it is required"""
    if require:
        print(f"check-wasm-browser: FAILED, required but {message}", file=sys.stderr)
        return 1
    print(f"check-wasm-browser: skipped, {message}")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument(
        "--wasm-dir", required=True, help="where make wasm-browser built"
    )
    parser.add_argument("--build-dir", default=".build/test")
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--cflags", default="-std=c99 -O2 -DIUI_MD3_RUNTIME_VALIDATION")
    parser.add_argument("--scripts", default=str(ROOT / "tests" / "replay"))
    parser.add_argument("--require", action="store_true", help="a skip is a failure")
    parser.add_argument("--keep", help="leave the frames and logs here")
    args = parser.parse_args(argv)

    if shutil.which("node") is None:
        return skip("node not found", args.require)
    wasm_dir = Path(args.wasm_dir).resolve()
    table = routes(wasm_dir)
    missing = [str(f) for f, _ in table.values() if not f.is_file()]
    if missing:
        if shutil.which("emcc") is None:
            return skip("emcc not found, so the programs are not built", args.require)
        sys.exit(f"check-wasm-browser: not built (make wasm-browser): {missing}")
    scripts = sorted(Path(args.scripts).glob("*.rpl"))
    if not scripts:
        sys.exit(f"check-wasm-browser: no scripts in {args.scripts}")

    parity = load_parity()
    work = Path(args.keep).resolve() if args.keep else Path(tempfile.mkdtemp())
    work.mkdir(parents=True, exist_ok=True)
    server, base = serve(table)
    try:
        browser = work / "browser"
        done = subprocess.run(
            [
                "node",
                str(ROOT / "tests" / "wasm-browser.js"),
                base,
                str(browser),
                str(initial_memory()),
            ]
            + [str(s) for s in scripts],
            capture_output=True,
            text=True,
            timeout=900,
        )
        if done.returncode == UNAVAILABLE:
            return skip(done.stderr.strip() or "no browser", args.require)
        lines = done.stdout.strip().splitlines()
        if not lines:
            print(done.stderr, file=sys.stderr)
            print(
                "check-wasm-browser: FAILED, the driver printed nothing",
                file=sys.stderr,
            )
            return 1
        report = json.loads(lines[-1])
        failures = report["failures"]
        print(f"browser: {report['chromium']} (headless Chromium)")

        exe = parity.build(args, work / "headless", headless_only=True)["headless"]
        tolerance = parity.rgb565_tolerance()
        # The logs of the headless run in ARGB8888 are the reference of both formats
        for script in scripts:
            status, msg = parity.replay(
                exe, "headless", script, work / "headless" / script.stem
            )
            if status:
                failures.append(f"{script.stem}: headless failed: {msg}")
        # The canvas of each format against headless in the same format: ARGB8888
        # is the reference itself, RGB565 is compared as check-parity compares it
        for fmt, port, label in (
            ("argb", "headless", "canvas"),
            ("rgb565", "headless-rgb565", "canvas rgb565"),
        ):
            for script in scripts:
                got = browser / fmt / script.stem
                if not (got / "frames.rgba").is_file():
                    continue  # the driver reported the failure
                ref = work / port / script.stem
                if port != "headless":
                    status, msg = parity.replay(exe, port, script, ref)
                    if status:
                        failures.append(f"{script.stem}: {port} failed: {msg}")
                        continue
                elif not (ref / "frames.rgba").is_file():
                    continue  # headless failed, reported above
                log = (got / "actions.log").read_text()
                # The logs of every format equal those of ARGB8888 headless
                problem = parity.compare_logs(
                    (work / "headless" / script.stem / "actions.log").read_text(), log
                ) or parity.compare_frames(
                    (ref / "frames.rgba").read_bytes(),
                    (got / "frames.rgba").read_bytes(),
                    True,
                    tolerance,
                )
                frames = len(log.splitlines())
                if problem:
                    failures.append(f"{script.stem}: {label} against {port}: {problem}")
                    print(f"{script.stem:10} {label:16} FAIL  {problem}")
                else:
                    print(
                        f"{script.stem:10} {label:16} ok    exact, {frames} frames, logs identical"
                    )
        for step in report["example"].get("steps", []):
            print(
                f"example    ratio {step['ratio']}         ran   canvas {step['size']}, "
                f"{step['frames']} frames presented"
            )
    finally:
        server.shutdown()
        if not args.keep:
            shutil.rmtree(work, ignore_errors=True)

    if failures:
        print("\ncheck-wasm-browser: FAILED", file=sys.stderr)
        for failure in failures:
            print(f"  {failure}", file=sys.stderr)
        return 1
    print("\ncheck-wasm-browser: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
