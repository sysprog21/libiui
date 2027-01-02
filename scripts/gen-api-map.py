#!/usr/bin/env python3
"""Generate docs/api-map.md and keep docs/embedding.md's code in step.

Usage: scripts/gen-api-map.py [--check]

The map lists every public function of include/iui.h with its category, a
one-line purpose, its signature and a minimal example, after one canonical
frame skeleton. The examples are the blocks marked in tests/api-examples/*.inc:

    /* example: iui_button iui_tooltip */   opens a block for those symbols
    /* skeleton */                          opens the canonical frame
    /* example: embed-keys */               opens a block for docs/embedding.md
    /* example: recipe-theme */             opens a block for docs/customization.md
    /* end */                               closes the open block

The test suite compiles and runs every block (tests/test-api-examples.c), so an
example cannot drift from the API. In docs/embedding.md and
docs/customization.md, a fenced block that follows <!-- example: NAME --> holds
that block's code.

Without options the script rewrites the generated files. With --check it
rewrites nothing and exits 1 if a public function has no entry or no example,
if an entry or example names a function that is not public, or if a generated
file is out of date (make check-docs).
"""

import re
import sys
import textwrap
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "include" / "iui.h"
EXAMPLES = ROOT / "tests" / "api-examples"
API_MAP = ROOT / "docs" / "api-map.md"
# Docs whose <!-- example: NAME --> blocks are refreshed from the examples
EXAMPLE_DOCS = [ROOT / "docs" / "embedding.md", ROOT / "docs" / "customization.md"]

# Category, then (symbol, one-line purpose) in reading order
CATEGORIES = [
    (
        "Context and frame",
        [
            ("iui_min_memory_size", "Bytes of caller-owned memory a context needs."),
            (
                "iui_init_checked",
                "Create a context in that memory (iui_init() is this call with the header's own signature); fails if client and library capacities differ.",
            ),
            (
                "iui_init_result",
                "Why the last iui_init() of this thread returned NULL.",
            ),
            (
                "iui_set_renderer_ext",
                "Tell the context renderer properties that iui_config_t cannot carry (capability bits); NULL restores the defaults.",
            ),
            (
                "iui_get_memory_stats",
                "Context bytes by category and the high-water mark of each fixed table, optionally restarting the marks.",
            ),
            ("iui_begin_frame", "Start a frame and clear the status."),
            ("iui_end_frame", "Finish the frame; input edges are cleared."),
            (
                "iui_get_status",
                "First error recorded this frame (capacity or misuse), or IUI_OK.",
            ),
            ("iui_get_status_detail", "What the error from iui_get_status() is about."),
            (
                "iui_begin_window",
                "Begin a window; widgets until iui_end_window() go into it.",
            ),
            (
                "iui_end_window",
                "End the window begun by a successful iui_begin_window().",
            ),
            (
                "iui_push_id",
                "Open an identity scope so repeated labels stay distinct widgets.",
            ),
            ("iui_pop_id", "Close the scope opened by iui_push_id()."),
        ],
    ),
    (
        "Input",
        [
            (
                "iui_input",
                "Deliver one input event: pointer, buttons, key, character, modifiers or scroll.",
            ),
        ],
    ),
    (
        "Layout",
        [
            ("iui_newline", "Move to the next row."),
            ("iui_divider", "Draw a horizontal divider line."),
            ("iui_spacing_snap", "Round a length to the 4dp spacing grid."),
            ("iui_layout_metrics", "Columns, margin and gutter for a window width."),
            (
                "iui_layout_begin",
                "Open a box (a row or column of sized children), a grid of equal cells or a table; false when it could not open.",
            ),
            (
                "iui_layout_next",
                "Rectangle of the next box child or grid cell; draws the next cell of a table from printf-style text.",
            ),
            ("iui_layout_end", "Close the innermost open layout."),
            ("iui_get_layout_rect", "Rectangle the next widget will take."),
            ("iui_get_window_rect", "Rectangle of the current window."),
            (
                "iui_get_remaining_height",
                "Height left from the layout cursor to the window bottom.",
            ),
            (
                "iui_require_content_width",
                "Tell an auto-width window how wide its content must be.",
            ),
        ],
    ),
    (
        "Containers and data display",
        [
            ("iui_scroll_begin", "Begin a scrollable viewport of a given size."),
            (
                "iui_scroll_end",
                "End the viewport; returns true when the content is taller than the view.",
            ),
            ("iui_scroll_by", "Scroll a viewport by a delta (momentum, touch drag)."),
            ("iui_scroll_to", "Scroll a viewport to an absolute position."),
            (
                "iui_card_begin",
                "Begin a card surface; later widgets lay out inside it.",
            ),
            ("iui_carousel_begin", "Begin a horizontally scrolling carousel."),
            ("iui_carousel_item", "Add a carousel item; returns true when clicked."),
            ("iui_carousel_end", "End the carousel."),
            (
                "iui_list_item",
                "Draw a one-, two- or three-line list row; returns true when clicked.",
            ),
            ("iui_list_divider", "Draw an inset divider between list rows."),
        ],
    ),
    (
        "Text and indicators",
        [
            ("iui_text", "Draw printf-style text with an alignment."),
            ("iui_text_styled", "Draw printf-style text in an MD3 typography style."),
            (
                "iui_progress_linear",
                "Draw a linear progress bar, determinate or indeterminate.",
            ),
            ("iui_progress_circular", "Draw a circular progress indicator."),
            (
                "iui_loading_indicator",
                "Draw a turning, morphing shape for a short wait of unknown length.",
            ),
            ("iui_tooltip", "Show a plain tooltip for the row just drawn."),
            (
                "iui_tooltip_rich",
                "Show a tooltip with a title, body and action; returns true on the action.",
            ),
            ("iui_badge_dot", "Draw a notification dot at an anchor."),
            ("iui_badge_number", "Draw a count badge at an anchor."),
            (
                "iui_banner",
                "Draw a banner with up to two actions; returns the pressed action.",
            ),
            (
                "iui_top_app_bar",
                "Draw a top app bar; returns true when its navigation icon is clicked.",
            ),
            ("iui_top_app_bar_action", "Add an action icon to the top app bar."),
        ],
    ),
    (
        "Controls",
        [
            (
                "iui_button",
                "Draw a text, icon, FAB, extended FAB or FAB menu button from options.",
            ),
            (
                "iui_button_group",
                "Draw a connected or standard button group, or a split button.",
            ),
            (
                "iui_checkbox",
                "Draw a checkbox bound to an unchecked, checked or mixed state.",
            ),
            ("iui_radio", "Draw a radio button bound to a group value."),
            ("iui_switch", "Draw a switch bound to a bool."),
            (
                "iui_slider",
                "Draw a slider bound to a float; returns an iui_value_result.",
            ),
            (
                "iui_range_slider",
                "Draw a two-thumb range slider; returns an iui_value_result.",
            ),
            ("iui_segmented", "Draw a segmented button row bound to a selected index."),
            (
                "iui_tabs",
                "Draw a tab row bound to a selected index; returns an iui_value_result.",
            ),
            (
                "iui_chip",
                "Draw an assist, filter, input or suggestion chip; returns an iui_value_result.",
            ),
            (
                "iui_dropdown",
                "Draw an exposed dropdown menu; returns an iui_value_result.",
            ),
            (
                "iui_textfield",
                "Draw an editable text field over a caller-owned buffer; returns an iui_value_result.",
            ),
            ("iui_search_bar", "Draw a search bar over a caller-owned buffer."),
        ],
    ),
    (
        "Overlays",
        [
            (
                "iui_overlay_open",
                "Show a modal, menu, dialog, snackbar, sheet, drawer, full-screen dialog, search view or picker.",
            ),
            (
                "iui_overlay_begin",
                "Draw the overlay for this frame and return its result.",
            ),
            (
                "iui_overlay_item",
                "Add a menu item, dialog action or search suggestion.",
            ),
            (
                "iui_overlay_end",
                "Finish the content of an overlay whose begin returned 1.",
            ),
            ("iui_overlay_close", "Dismiss the overlay."),
            (
                "iui_overlay_is_open",
                "True while the overlay (or, for a modal, any overlay) is open.",
            ),
            (
                "iui_overlay_dismissed",
                "True on a click that started and ended outside the top user modal.",
            ),
        ],
    ),
    (
        "Navigation",
        [
            (
                "iui_nav_begin",
                "Start a navigation rail, bar, drawer or bottom app bar.",
            ),
            (
                "iui_nav_item",
                "Add a destination, FAB or divider; returns true when clicked.",
            ),
            ("iui_nav_end", "End the navigation component."),
        ],
    ),
    (
        "Theme",
        [
            ("iui_get_theme", "The context's current theme."),
            ("iui_theme_light", "The built-in light theme."),
            ("iui_theme_dark", "The built-in dark theme."),
            ("iui_set_theme", "Copy a theme into the context."),
            (
                "iui_set_style",
                "Replace the type scale, shape and spacing tokens of the context.",
            ),
            (
                "iui_theme_from_seed",
                "A theme from one seed color (needs FEATURE_DYNAMIC_COLOR).",
            ),
            ("iui_relative_luminance", "WCAG relative luminance of a color."),
            ("iui_contrast_ratio", "WCAG contrast ratio of two colors."),
            (
                "iui_theme_validate_contrast",
                "Count the theme color pairs that fail WCAG AA.",
            ),
        ],
    ),
    (
        "Focus",
        [
            ("iui_set_focus", "Focus the widget with a label in the current scope."),
            ("iui_has_focus", "True if the widget with that label has focus."),
            ("iui_get_focused_id", "Identity of the focused widget, 0 if none."),
            ("iui_clear_focus", "Clear keyboard focus."),
            ("iui_focus_next", "Move focus to the next widget (Tab)."),
            ("iui_focus_prev", "Move focus to the previous widget (Shift+Tab)."),
            (
                "iui_focus_move",
                "Move focus to the nearest widget up, down, left or right (arrow keys, D-pad).",
            ),
        ],
    ),
    (
        "Drawing, clipping and motion",
        [
            ("iui_push_clip", "Push a clip rectangle."),
            ("iui_pop_clip", "Pop the clip rectangle."),
            (
                "iui_get_component_state",
                "Hover and press state of a rectangle for a custom widget.",
            ),
            ("iui_draw_shadow", "Draw an elevation shadow."),
            ("iui_draw_elevated_box", "Draw a box with its elevation shadow."),
            (
                "iui_has_vector_primitives",
                "True if the renderer can draw lines, circles and arcs.",
            ),
            ("iui_draw_line", "Draw a line; false if unsupported."),
            (
                "iui_draw_circle",
                "Draw a filled or stroked circle; false if unsupported.",
            ),
            ("iui_draw_arc", "Draw an arc; false if unsupported."),
            ("iui_ease", "Apply an easing curve to a 0..1 value."),
            ("iui_motion_progress", "Progress of an enter or exit animation."),
            ("iui_ink_bounds_enable", "Track the rectangle each frame draws into."),
            (
                "iui_ink_bounds_get",
                "The rectangle this frame drew into: a hint for a partial flush, not a safe region.",
            ),
            (
                "iui_damage_add",
                "Mark a screen region as changed (needs FEATURE_DAMAGE and iui_config_t.screen_w/h).",
            ),
            (
                "iui_damage_get",
                "Take the marked regions, at most @max; returns the true count.",
            ),
        ],
    ),
    (
        "Accessibility",
        [
            ("iui_set_a11y_callbacks", "Register screen reader callbacks."),
            ("iui_announce", "Announce text to the screen reader."),
            ("iui_a11y_notify", "Report a focus, state or value change."),
            ("iui_a11y_describe", "Build a spoken description from a hint."),
        ],
    ),
]

BLOCK_OPEN = re.compile(r"^\s*/\* (example: (.+?)|skeleton) \*/\s*$")
BLOCK_END = re.compile(r"^\s*/\* end \*/\s*$")


def public_functions():
    """Return {name: signature} for every function declared in the header."""
    text = HEADER.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    text = re.sub(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", "", text, flags=re.M)
    found = {}
    for m in re.finditer(r"([^;{}]*?\b(iui_\w+)\s*\([^;{}]*?\))\s*;", text, flags=re.S):
        found[m.group(2)] = " ".join(m.group(1).split()) + ";"
    return found


def init_alias_errors():
    """iui_init is not a map entry: the header declares the exported function
    with parentheses, so that the macro of the same name can stand over
    iui_init_checked(). Check both are still there, and the pair is documented
    in the entry of iui_init_checked.
    """
    text = HEADER.read_text(encoding="utf-8")
    errors = []
    if not re.search(
        r"^iui_context\s*\*\s*\(iui_init\)\s*\(const iui_config_t\s*\*\s*\w*\)\s*;",
        text,
        flags=re.M,
    ):
        errors.append("iui_init: the parenthesized declaration is gone from the header")
    if not re.search(
        r"^#\s*define\s+iui_init\s*\(\.\.\.\)\s+iui_init_checked\(", text, flags=re.M
    ):
        errors.append("iui_init: no macro over iui_init_checked() in the header")
    entry = next(
        (d for s, d in sum((c for _, c in CATEGORIES), []) if s == "iui_init_checked"),
        "",
    )
    if "iui_init()" not in entry:
        errors.append(
            "iui_init_checked: its map entry does not name the iui_init alias"
        )
    return errors


def examples():
    """Return ({name: code} for each block, {symbol: [block names]})."""
    blocks, by_symbol = {}, {}
    for path in sorted(EXAMPLES.glob("*.inc")):
        name = None
        lines = []
        for line in path.read_text(encoding="utf-8").splitlines():
            if name is None:
                m = BLOCK_OPEN.match(line)
                if m:
                    name = "skeleton" if m.group(1) == "skeleton" else m.group(2)
                    lines = []
            elif BLOCK_OPEN.match(line):
                sys.exit(f"{path}: block '{name}' is open at another block")
            elif BLOCK_END.match(line):
                key = name if name == "skeleton" else name.replace(" ", "+")
                if key in blocks:
                    sys.exit(f"{path}: block '{key}' is defined twice")
                blocks[key] = textwrap.dedent("\n".join(lines)).strip("\n")
                if not blocks[key].strip():
                    sys.exit(f"{path}: block '{key}' is empty")
                for symbol in [] if name == "skeleton" else name.split():
                    by_symbol.setdefault(symbol, []).append(key)
                name = None
            else:
                lines.append(line)
        if name is not None:
            sys.exit(f"{path}: block '{name}' has no end marker")
    return blocks, by_symbol


def render_map(functions, blocks, by_symbol):
    out = [
        "# API map",
        "",
        "Every public function of `include/iui.h`, by category, with a minimal",
        "example. Generated by `scripts/gen-api-map.py` from the header and the",
        "blocks in `tests/api-examples/`, which the test suite compiles and runs;",
        "do not edit it by hand. The host contract is in [embedding.md](embedding.md)",
        "and the limits in [capacity.md](capacity.md).",
        "",
        "## Frame skeleton",
        "",
        "Every program has this shape: init once, then per frame deliver input, begin",
        "the frame, draw widgets, end the frame, check the status, present.",
        "",
        "```c",
        blocks["skeleton"],
        "```",
        "",
    ]
    for category, symbols in CATEGORIES:
        out += [f"## {category}", ""]
        for symbol, purpose in symbols:
            keys = by_symbol[symbol]
            out += [
                f"### `{symbol}`",
                "",
                purpose,
                "",
                "```c",
                functions[symbol],
                "```",
                "",
            ]
            out += ["```c", blocks[keys[0]], "```", ""]
    return "\n".join(out).rstrip("\n") + "\n"


def render_example_doc(path, blocks):
    text = path.read_text(encoding="utf-8")

    def refresh(m):
        name = m.group(2)
        if name not in blocks:
            sys.exit(f"{path.name}: no example block named '{name}'")
        return m.group(1) + blocks[name] + "\n" + m.group(4)

    return re.sub(
        r"(<!-- example: (\S+) -->\n```c\n)(.*?)(```)", refresh, text, flags=re.S
    )


def main(argv):
    check = "--check" in argv
    if set(argv) - {"--check"}:
        print(__doc__.strip().split("\n\n")[0], file=sys.stderr)
        return 2

    functions = public_functions()
    blocks, by_symbol = examples()
    listed = [s for _, symbols in CATEGORIES for s, _ in symbols]
    errors = init_alias_errors()
    for symbol in sorted(set(functions) - set(listed)):
        errors.append(f"{symbol}: public, but missing from the API map table")
    for symbol in sorted(set(listed) - set(functions)):
        errors.append(f"{symbol}: in the API map table, but not public")
    for symbol in sorted(set(listed) & set(functions)):
        if symbol not in by_symbol:
            errors.append(f"{symbol}: no example in tests/api-examples/")
    for symbol in sorted(set(by_symbol) - set(functions)):
        if not symbol.startswith(("embed-", "recipe-")):
            errors.append(f"{symbol}: example for a function that is not public")
    if len(set(listed)) != len(listed):
        errors.append("a symbol is listed twice in the API map table")
    if "skeleton" not in blocks:
        errors.append("tests/api-examples/ has no skeleton block")
    if errors:
        print("\n".join("gen-api-map: " + e for e in errors), file=sys.stderr)
        return 1

    new_map = render_map(functions, blocks, by_symbol)
    new_docs = {p: render_example_doc(p, blocks) for p in EXAMPLE_DOCS if p.exists()}
    stale = []
    if not API_MAP.exists() or API_MAP.read_text(encoding="utf-8") != new_map:
        stale.append(API_MAP)
    stale += [
        p for p, text in new_docs.items() if p.read_text(encoding="utf-8") != text
    ]

    if check:
        for path in stale:
            print(
                f"gen-api-map: {path.relative_to(ROOT)} is out of date; "
                "run scripts/gen-api-map.py",
                file=sys.stderr,
            )
        if stale:
            return 1
        print(f"gen-api-map: OK ({len(listed)} functions)")
        return 0

    for path in stale:
        path.write_text(
            new_map if path == API_MAP else new_docs[path], encoding="utf-8"
        )
        print(f"wrote {path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
