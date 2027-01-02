#!/usr/bin/env python3
"""Fixtures for scripts/migrate-api.py: each case is a source text and what the
migration must make of it.

Usage: scripts/test-migrate-api.py
"""

import importlib.util
import sys
from pathlib import Path

SPEC = importlib.util.spec_from_file_location(
    "migrate_api", Path(__file__).resolve().parent / "migrate-api.py"
)
migrate_api = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(migrate_api)

KEY = "iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = 1})"

CASES = [
    (
        "for header: the condition is a value, the body a statement",
        "void f(iui_context *ctx) {\n"
        '    for (i = 0; iui_checkbox(ctx, "a", &b); i++) {}\n'
        '    for (int i = 0; i < 2; i++) { iui_checkbox(ctx, "x", &b); }\n'
        "}\n",
        "void f(iui_context *ctx) {\n"
        '    for (i = 0; iui_checkbox(ctx, "a", &b).changed; i++) {}\n'
        '    for (int i = 0; i < 2; i++) { iui_checkbox(ctx, "x", &b); }\n'
        "}\n",
    ),
    (
        "a semicolon of an earlier statement does not end a for header",
        "void f(iui_context *ctx) {\n"
        "    a(); b();\n"
        '    while (x; iui_checkbox(ctx, "a", &b)) {}\n'
        "}\n",
        "void f(iui_context *ctx) {\n"
        "    a(); b();\n"
        '    while (x; iui_checkbox(ctx, "a", &b).changed) {}\n'
        "}\n",
    ),
    (
        "calls in strings and comments stay as they are",
        'puts("iui_update_key(ctx, 1)"); /* iui_update_key(ctx, 2) */\n'
        "// iui_update_key(ctx, 3)\n"
        "char c = '\"'; iui_update_key(ctx, 1);\n",
        'puts("iui_update_key(ctx, 1)"); /* iui_update_key(ctx, 2) */\n'
        "// iui_update_key(ctx, 3)\n"
        f"char c = '\"'; {KEY};\n",
    ),
    (
        "a comma or a parenthesis in a literal does not split an argument",
        'iui_button(ctx, "a, b)", 0);\n',
        'iui_button(ctx, &(iui_button_options) {.label = "a, b)", .alignment = 0});\n',
    ),
    (
        "blanks inside a string literal are kept",
        'iui_button(ctx,\n    "a   b\\t c",\n    0);\n',
        "iui_button(ctx, &(iui_button_options) "
        '{.label = "a   b\\t c", .alignment = 0});\n',
    ),
    (
        "a line comment in an argument list does not swallow the rest",
        "iui_update_mouse_pos(ctx, 1, // x\n    2);\n",
        "iui_input(ctx, &(iui_input_t) "
        "{.type = IUI_INPUT_MOUSE_POS, .x = 1, .y = // x\n 2});\n",
    ),
    (
        "no context argument: the pointer declared in the function",
        "void f(int n, iui_context *ui) {\n    iui_menu_open(&m, 1, 2);\n}\n",
        "void f(int n, iui_context *ui) {\n"
        "    iui_overlay_open(ui, &(iui_overlay_opts_t) "
        "{.kind = IUI_OVERLAY_MENU, .state = &m, .x = 1, .y = 2});\n}\n",
    ),
    (
        "no context argument: NULL when the function has none, and the context "
        "of another function is not borrowed",
        "void f(iui_context *ctx) { iui_begin_frame(ctx); }\n"
        "void g(void) {\n    iui_menu_close(&m);\n}\n",
        "void f(iui_context *ctx) { iui_begin_frame(ctx); }\n"
        "void g(void) {\n"
        "    iui_overlay_close(NULL, &(iui_overlay_opts_t) "
        "{.kind = IUI_OVERLAY_MENU, .state = &m});\n}\n",
    ),
    (
        "no context argument: a name that only looks like a context is not one",
        "void f(void) {\n    iui_foo(c, 1);\n    iui_menu_close(&m);\n}\n",
        "void f(void) {\n    iui_foo(c, 1);\n"
        "    iui_overlay_close(NULL, &(iui_overlay_opts_t) "
        "{.kind = IUI_OVERLAY_MENU, .state = &m});\n}\n",
    ),
]


def main():
    failures = 0
    for name, source, want in CASES:
        got = migrate_api.migrate(source)
        if got != want:
            failures += 1
            print(f"test-migrate-api: {name}", file=sys.stderr)
            print(f"  want: {want!r}\n  got:  {got!r}", file=sys.stderr)
        elif migrate_api.migrate(got) != got:
            failures += 1
            print(
                f"test-migrate-api: {name}: not stable on a second run", file=sys.stderr
            )
    if failures:
        return 1
    print(f"test-migrate-api: OK ({len(CASES)} cases)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
