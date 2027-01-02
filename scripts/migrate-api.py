#!/usr/bin/env python3
"""Rewrite calls to the old libiui functions into the consolidated forms.

Usage: scripts/migrate-api.py FILE...

Each FILE is rewritten in place. The rules are the ones in docs/migration.md:
input events go through iui_input(), overlays through iui_overlay_*(),
navigation through iui_nav_*(), buttons through iui_button() with an options
structure, accessibility notifications through iui_a11y_notify(), and boxes,
grids and tables through iui_layout_begin(), iui_layout_next() and
iui_layout_end(), and the value widgets (tabs, dropdown, chip and text field
too) through the iui_value_result they return.

The rewrite is textual. A call it cannot parse (unbalanced parentheses, or too
few arguments) is left as it is, so review the diff and build afterwards. Calls
that had no context argument (iui_menu_open(), iui_dialog_show() and the like)
get the iui_context pointer declared in the function around them, or NULL when
there is none (the context is not read for those). Text in comments and in
string and character literals is never rewritten.
"""

import functools
import re
import sys

MASKED = "\x01"


@functools.lru_cache(maxsize=4)
def code_mask(text):
    """text with every comment, string literal and character literal replaced
    by MASKED, character for character (a line comment takes its newline), so
    that an index into the mask is an index into the text."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        ch = text[i]
        if ch in "\"'":
            j = i + 1
            while j < n and text[j] != ch and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            end = min(j + 1, n)
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            end = n if j < 0 else j + 2
        elif text.startswith("//", i):
            j = i
            while j < n and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            end = min(j + 1, n)
        else:
            i += 1
            continue
        out[i:end] = MASKED * (end - i)
        i = end
    return "".join(out)


def normalize(arg, mask):
    """Trim an argument and squeeze the blanks between its tokens, leaving the
    text of a literal or a comment as it is."""
    out, blank = [], False
    for ch, m in zip(arg, mask):
        if m.isspace():
            blank = True
            continue
        if blank and out:
            out.append(" ")
        blank = False
        out.append(ch)
    return "".join(out)


def find_calls(text, name):
    """Return (start, end, args) for each call of name in code, args as text."""
    mask = code_mask(text)
    pattern = re.compile(r"(?<![\w>.])" + re.escape(name) + r"\s*\(")
    calls = []
    pos = 0
    while True:
        match = pattern.search(mask, pos)
        if not match:
            return calls
        depth, cur, i = 1, match.end(), match.end()
        args = []
        while i < len(mask) and depth:
            ch = mask[i]
            if ch in "([{":
                depth += 1
            elif ch in ")]}":
                depth -= 1
                if not depth:
                    break
            elif ch == "," and depth == 1:
                args.append((cur, i))
                cur = i + 1
            i += 1
        if depth:
            pos = match.end()
            continue
        if mask[cur:i].strip() or args:
            args.append((cur, i))
        calls.append(
            (
                match.start(),
                i + 1,
                [normalize(text[a:b], mask[a:b]) for a, b in args],
            )
        )
        pos = i + 1


def rewrite(text, name, build):
    """Replace each call of name with build(args, text, start), if it returns one."""
    out, last = [], 0
    for start, end, args in find_calls(text, name):
        if start < last:  # inside a call rewritten above; a later pass gets it
            continue
        try:
            new = build(args, text, start)
        except IndexError:
            new = None
        if new is not None:
            out.append(text[last:start])
            out.append(new)
            last = end
    out.append(text[last:])
    return "".join(out)


def ctx_near(text, pos):
    """The iui_context pointer declared in the function around pos (a parameter
    or a local before pos), or NULL when there is none."""
    mask = code_mask(text)
    depth, top = 0, -1
    for i in range(pos):
        if mask[i] == "{":
            if depth == 0:
                top = i
            depth += 1
        elif mask[i] == "}" and depth:
            depth -= 1
    if not depth:  # not inside a function body
        return "NULL"
    head = max(mask.rfind(";", 0, top), mask.rfind("}", 0, top)) + 1
    names = re.findall(r"\biui_context\s*\*\s*(?:const\s+)?(\w+)", mask[head:pos])
    return names[-1] if names else "NULL"


def literal(type_name, **members):
    body = ", ".join(f".{k} = {v}" for k, v in members.items() if v is not None)
    return f"&({type_name}) {{{body}}}"


# Input -----------------------------------------------------------------

INPUT = [
    ("iui_update_mouse_pos", "MOUSE_POS", ["x", "y"]),
    ("iui_update_mouse_buttons", "MOUSE_BUTTONS", ["pressed", "released"]),
    ("iui_update_key", "KEY", ["key"]),
    ("iui_update_char", "CHAR", ["codepoint"]),
    ("iui_update_modifiers", "MODIFIERS", ["modifiers"]),
    ("iui_update_scroll", "SCROLL", ["x", "y"]),
]


def migrate_input(text):
    for old, kind, fields in INPUT:

        def build(args, _text, _start, kind=kind, fields=fields):
            event = literal(
                "iui_input_t", type="IUI_INPUT_" + kind, **dict(zip(fields, args[1:]))
            )
            return f"iui_input({args[0]}, {event})"

        text = rewrite(text, old, build)
    return text


# Overlays ----------------------------------------------------------------

# old name, kind, operation, takes ctx first, state and option members in order
OVERLAY = [
    ("iui_menu_open", "MENU", "open", False, ["state", "x", "y"]),
    ("iui_menu_close", "MENU", "close", False, ["state"]),
    ("iui_menu_begin", "MENU", "begin", True, ["state", "menu"]),
    ("iui_menu_end", "MENU", "end", True, ["state"]),
    (
        "iui_dialog_show",
        "DIALOG",
        "open",
        False,
        ["state", "title", "message", "buttons"],
    ),
    ("iui_dialog_close", "DIALOG", "close", False, ["state"]),
    ("iui_dialog", "DIALOG", "begin", True, ["state", "screen_w", "screen_h"]),
    (
        "iui_fullscreen_dialog_open",
        "FULLSCREEN_DIALOG",
        "open",
        False,
        ["state", "title"],
    ),
    ("iui_fullscreen_dialog_close", "FULLSCREEN_DIALOG", "close", False, ["state"]),
    (
        "iui_fullscreen_dialog_begin",
        "FULLSCREEN_DIALOG",
        "begin",
        True,
        ["state", "screen_w", "screen_h"],
    ),
    ("iui_fullscreen_dialog_end", "FULLSCREEN_DIALOG", "end", True, ["state"]),
    ("iui_search_view_open", "SEARCH_VIEW", "open", False, ["state"]),
    ("iui_search_view_close", "SEARCH_VIEW", "close", False, ["state"]),
    (
        "iui_search_view_begin",
        "SEARCH_VIEW",
        "begin",
        True,
        ["state", "screen_w", "screen_h", "placeholder"],
    ),
    ("iui_search_view_end", "SEARCH_VIEW", "end", True, ["state"]),
    ("iui_side_sheet_open", "SIDE_SHEET", "open", False, ["state"]),
    ("iui_side_sheet_close", "SIDE_SHEET", "close", False, ["state"]),
    (
        "iui_side_sheet_begin",
        "SIDE_SHEET",
        "begin",
        True,
        ["state", "screen_w", "screen_h"],
    ),
    ("iui_side_sheet_end", "SIDE_SHEET", "end", True, ["state"]),
    ("iui_bottom_sheet_open", "BOTTOM_SHEET", "open", False, ["state"]),
    ("iui_bottom_sheet_close", "BOTTOM_SHEET", "close", False, ["state"]),
    (
        "iui_bottom_sheet_begin",
        "BOTTOM_SHEET",
        "begin",
        True,
        ["state", "screen_w", "screen_h"],
    ),
    ("iui_bottom_sheet_end", "BOTTOM_SHEET", "end", True, ["state"]),
    (
        "iui_snackbar_show",
        "SNACKBAR",
        "open",
        False,
        ["state", "message", "duration", "buttons"],
    ),
    ("iui_snackbar_close", "SNACKBAR", "close", False, ["state"]),
    ("iui_snackbar", "SNACKBAR", "begin", True, ["state", "screen_w", "screen_h"]),
    (
        "iui_date_picker_show",
        "DATE_PICKER",
        "open",
        False,
        ["state", "year", "month", "day"],
    ),
    ("iui_date_picker_close", "DATE_PICKER", "close", False, ["state"]),
    (
        "iui_date_picker",
        "DATE_PICKER",
        "begin",
        True,
        ["state", "screen_w", "screen_h"],
    ),
    (
        "iui_time_picker_show",
        "TIME_PICKER",
        "open",
        False,
        ["state", "hour", "minute", "use_24h"],
    ),
    ("iui_time_picker_close", "TIME_PICKER", "close", False, ["state"]),
    (
        "iui_time_picker",
        "TIME_PICKER",
        "begin",
        True,
        ["state", "screen_w", "screen_h"],
    ),
    ("iui_nav_drawer_open", "NAV_DRAWER", "open", False, ["state"]),
    ("iui_nav_drawer_close", "NAV_DRAWER", "close", False, ["state"]),
]

# old name, kind, builds the item literal from the arguments after the state
OVERLAY_ITEMS = [
    ("iui_menu_add_item", "MENU", lambda a: a[0]),
    (
        "iui_fullscreen_dialog_action",
        "FULLSCREEN_DIALOG",
        lambda a: literal("iui_overlay_item_t", text=a[0]),
    ),
    (
        "iui_search_view_suggestion",
        "SEARCH_VIEW",
        lambda a: literal("iui_overlay_item_t", leading_icon=a[0], text=a[1]),
    ),
]

MODAL = [
    ("iui_begin_modal", "begin", lambda a: {"id": a[1]}),
    ("iui_end_modal", "end", lambda a: {}),
    ("iui_close_modal", "close", lambda a: {}),
    ("iui_is_modal_active", "is_open", lambda a: {}),
]


def migrate_overlays(text):
    for old, kind, op, has_ctx, members in OVERLAY:

        def build(
            args, text, start, kind=kind, op=op, has_ctx=has_ctx, members=members
        ):
            ctx = args[0] if has_ctx else ctx_near(text, start)
            rest = args[1:] if has_ctx else args
            if len(rest) < len(members):
                return None
            opts = dict(zip(members, rest))
            if opts.get("menu") == "NULL":
                del opts["menu"]
            o = literal("iui_overlay_opts_t", kind="IUI_OVERLAY_" + kind, **opts)
            return f"iui_overlay_{op}({ctx}, {o})"

        text = rewrite(text, old, build)

    for old, kind, item in OVERLAY_ITEMS:

        def build(args, _text, _start, kind=kind, item=item):
            o = literal("iui_overlay_opts_t", kind="IUI_OVERLAY_" + kind, state=args[1])
            return f"iui_overlay_item({args[0]}, {o}, {item(args[2:])})"

        text = rewrite(text, old, build)

    for old, op, extra in MODAL:

        def build(args, _text, _start, op=op, extra=extra):
            o = literal("iui_overlay_opts_t", kind="IUI_OVERLAY_MODAL", **extra(args))
            return f"iui_overlay_{op}({args[0]}, {o})"

        text = rewrite(text, old, build)
    text = rewrite(
        text, "iui_modal_should_close", lambda a, t, s: f"iui_overlay_dismissed({a[0]})"
    )
    return re.sub(r"\biui_menu_item\b", "iui_overlay_item_t", text)


# Navigation --------------------------------------------------------------

NAV_BEGIN = [
    ("iui_nav_rail_begin", "RAIL", ["state", "x", "y", "size"]),
    ("iui_nav_bar_begin", "BAR", ["state", "x", "y", "size", "total_items"]),
    ("iui_nav_drawer_begin", "DRAWER", ["state", "x", "y", "size"]),
    ("iui_bottom_app_bar_begin", "BOTTOM_APP_BAR", ["state", "x", "y", "size"]),
]


def nav_item(**members):
    return literal("iui_nav_item_t", **members)


def destination(a):
    return nav_item(icon=a[0], label=a[1], index=a[2])


NAV_ITEMS = [
    (
        "iui_nav_rail_fab",
        "RAIL",
        lambda a: nav_item(type="IUI_NAV_ITEM_FAB", icon=a[0]),
    ),
    ("iui_nav_rail_item", "RAIL", destination),
    ("iui_nav_bar_item", "BAR", destination),
    ("iui_nav_drawer_item", "DRAWER", destination),
    (
        "iui_nav_drawer_divider",
        "DRAWER",
        lambda a: nav_item(type="IUI_NAV_ITEM_DIVIDER"),
    ),
    ("iui_bottom_app_bar_action", "BOTTOM_APP_BAR", lambda a: nav_item(icon=a[0])),
    (
        "iui_bottom_app_bar_fab",
        "BOTTOM_APP_BAR",
        lambda a: nav_item(type="IUI_NAV_ITEM_FAB", icon=a[0], fab_size=a[1]),
    ),
]

NAV_END = [
    ("iui_nav_rail_end", "RAIL"),
    ("iui_nav_bar_end", "BAR"),
    ("iui_nav_drawer_end", "DRAWER"),
    ("iui_bottom_app_bar_end", "BOTTOM_APP_BAR"),
]


def migrate_nav(text):
    for old, kind, members in NAV_BEGIN:

        def build(args, _text, _start, kind=kind, members=members):
            if len(args) < len(members) + 1:
                return None
            o = literal(
                "iui_nav_opts_t",
                kind="IUI_NAV_" + kind,
                **dict(zip(members, args[1:])),
            )
            return f"iui_nav_begin({args[0]}, {o})"

        text = rewrite(text, old, build)
    for old, kind, item in NAV_ITEMS:

        def build(args, _text, _start, kind=kind, item=item):
            o = literal("iui_nav_opts_t", kind="IUI_NAV_" + kind, state=args[1])
            return f"iui_nav_item({args[0]}, {o}, {item(args[2:])})"

        text = rewrite(text, old, build)
    for old, kind in NAV_END:

        def build(args, _text, _start, kind=kind):
            o = literal("iui_nav_opts_t", kind="IUI_NAV_" + kind, state=args[1])
            return f"iui_nav_end({args[0]}, {o})"

        text = rewrite(text, old, build)
    return text


# Buttons -----------------------------------------------------------------

# old name, kind (None for the text button), members, members dropped when NULL
BUTTONS = [
    ("iui_button_styled", None, ["label", "alignment", "style"], ()),
    (
        "iui_icon_button",
        "ICON",
        ["icon", "icon_style", "selected"],
        ("selected",),
    ),
    (
        "iui_fab_extended",
        "EXTENDED_FAB",
        ["x", "y", "icon", "label"],
        ("icon",),
    ),
    ("iui_fab", "FAB", ["x", "y", "icon", "fab_size"], ()),
    ("iui_button", None, ["label", "alignment"], ()),
]


def migrate_buttons(text):
    for old, kind, members, optional in BUTTONS:

        def build(
            args, _text, _start, old=old, kind=kind, members=members, optional=optional
        ):
            if len(args) != len(members) + 1:
                return None  # also leaves an iui_button() already migrated
            opts = {
                m: v
                for m, v in zip(members, args[1:])
                if v != "NULL" or m not in optional
            }
            if kind:
                opts = {"kind": "IUI_BUTTON_KIND_" + kind, **opts}
            return f"iui_button({args[0]}, {literal('iui_button_options', **opts)})"

        text = rewrite(text, old, build)
    return text


# Accessibility -----------------------------------------------------------

A11Y = [
    ("iui_a11y_notify_focus", "FOCUS", ["bounds"]),
    ("iui_a11y_notify_state", "STATE", ["old_state", "new_state"]),
    ("iui_a11y_notify_value", "VALUE", ["old_value", "new_value"]),
]


def migrate_a11y(text):
    for old, kind, members in A11Y:

        def build(args, _text, _start, kind=kind, members=members):
            if len(args) != len(members) + 2:
                return None
            event = literal(
                "iui_a11y_event_t",
                type="IUI_A11Y_EVENT_" + kind,
                widget=args[1],
                **dict(zip(members, args[2:])),
            )
            return f"iui_a11y_notify({args[0]}, {event})"

        text = rewrite(text, old, build)
    return text


# Layouts -----------------------------------------------------------------


def statement_lhs(text, start):
    """The "name = " or "type name = " that starts the statement ending at start."""
    line_start = text.rfind("\n", 0, start) + 1
    match = re.fullmatch(r"(\s*)((?:\w+\s+)?\w+)\s*=\s*", text[line_start:start])
    return (match.group(1), match.group(2)) if match else None


def table_has_header(text, state, start):
    """True if a header cell of the table @state comes before its first row."""
    end = text.find("iui_table_end(", start)
    body = text[start : end if end >= 0 else len(text)]
    rows = body.find("iui_table_row_begin(")
    head = body.find("iui_table_header(")
    return head >= 0 and (rows < 0 or head < rows)


def migrate_layouts(text):
    def begin_box(args, _text, _start):
        return f"iui_layout_begin({', '.join(args)})"

    text = rewrite(text, "iui_box_begin", begin_box)
    text = rewrite(
        text, "iui_box_next", lambda a, t, s: f"iui_layout_next({a[0]}, NULL)"
    )
    text = rewrite(text, "iui_box_end", lambda a, t, s: f"iui_layout_end({a[0]})")
    text = re.sub(r"\biui_box_config_t\b", "iui_layout_opts_t", text)

    def begin_grid(args, text, start):
        if len(args) != 5:
            return None
        ctx, cols, w, h, pad = args
        opts = literal(
            "iui_layout_opts_t",
            kind="IUI_LAYOUT_GRID",
            cols=cols,
            cell_w=w,
            cell_h=h,
            pad=pad,
        )
        call = f"iui_layout_begin({ctx}, {opts})"
        lhs = statement_lhs(text, start)
        if lhs:  # the first cell was the return value
            indent, name = lhs
            return f"{call};\n{indent}{name} = iui_get_layout_rect({ctx})"
        return call

    text = rewrite(text, "iui_grid_begin", begin_grid)
    # the rewrite left the assignment in front of the begin: drop it there
    text = re.sub(
        r"^([ \t]*)(?:\w+\s+)?\w+ = (iui_layout_begin\([^\n]*\);\n\1(?:\w+\s+)?\w+ = iui_get_layout_rect)",
        r"\1\2",
        text,
        flags=re.M,
    )
    text = rewrite(
        text, "iui_grid_next", lambda a, t, s: f"iui_layout_next({a[0]}, NULL)"
    )
    text = rewrite(text, "iui_grid_end", lambda a, t, s: f"iui_layout_end({a[0]})")

    def begin_table(args, text, start):
        if len(args) != 4:
            return None
        ctx, state, cols, widths = args
        members = dict(kind="IUI_LAYOUT_TABLE", table=state, cols=cols, widths=widths)
        if table_has_header(text, state, start):
            members["header"] = "true"
        return f"iui_layout_begin({ctx}, {literal('iui_layout_opts_t', **members)})"

    def header(args, _text, _start):
        name = args[2]
        if re.fullmatch(r'"[^"%\\]*"', name):
            return f"iui_layout_next({args[0]}, {name})"
        return f'iui_layout_next({args[0]}, "%s", {name})'

    text = rewrite(text, "iui_table_begin", begin_table)
    text = rewrite(text, "iui_table_header", header)
    text = rewrite(
        text,
        "iui_table_cell",
        lambda a, t, s: f"iui_layout_next({a[0]}, {', '.join(a[2:])})",
    )
    text = rewrite(text, "iui_table_end", lambda a, t, s: f"iui_layout_end({a[0]})")
    # a row ends by itself after its last cell
    return re.sub(
        r"^[ \t]*iui_table_row_(?:begin|end)\([^;]*\);[ \t]*\n", "", text, flags=re.M
    )


# Value widgets ------------------------------------------------------------

LVALUE = r"\*?[A-Za-z_]\w*(?:(?:->|\.)\w+|\[[^\]]*\])*"

# old boolean result -> the member that keeps its meaning
VALUE_MEMBER = [
    ("iui_range_slider", "changed"),
    ("iui_checkbox", "changed"),
    ("iui_switch", "changed"),
    ("iui_radio", "activated"),
    ("iui_dropdown", "changed"),
    ("iui_chip", "activated"),
]

# fields of the old iui_textfield_result that keep their meaning in the
# iui_value_result of the call
TEXTFIELD_MEMBER = {"value_changed": "changed", "submitted": "committed"}


def in_parentheses(text, start):
    """True if start is inside an unclosed ( or [: an if condition, an argument
    or a for header, whose semicolons end no statement."""
    mask = code_mask(text)
    depth = 0
    for i in range(start - 1, -1, -1):
        ch = mask[i]
        if ch in ")]}":
            depth += 1
        elif ch in "([{":
            if not depth:
                return ch != "{"
            depth -= 1
    return False


def is_statement(text, start):
    """True if the call at start stands alone, so its result is ignored."""
    if in_parentheses(text, start):
        return False
    line_start = text.rfind("\n", 0, start) + 1
    before = text[line_start:start].strip()
    if before:
        return before in ("else", "(void)") or before.endswith((";", "{", "}"))
    # alone on its line: a statement unless the line before leaves an
    # expression open
    previous = text[:line_start].rstrip()
    return not previous.endswith(("&&", "||", "(", ",", "=", "!", "?", ":"))


def slider_pointer(lvalue):
    """The address of an lvalue. Keeping the & on *p leaves the call alone on a
    later pass, which would otherwise take the pointer p for a float."""
    return "&" + lvalue


def migrate_pointer(text, name, ctype):
    """The value moves into a pointer: v = name(ctx, v, ...) edits v."""
    out, last = [], 0
    for start, end, args in find_calls(text, name):
        if start < last or len(args) != 6 or args[1].startswith("&"):
            continue
        line_start = text.rfind("\n", 0, start) + 1
        head = text[line_start:start]
        ctx, value, rest = args[0], args[1], args[2:]
        tail = ", ".join(rest)
        match = re.fullmatch(
            r"(\s*)(?:" + ctype + r"\s+)?(" + LVALUE + r")\s*=\s*", head
        )
        if not match:
            if is_statement(text, start) and re.fullmatch(LVALUE, value):
                call = f"{name}({ctx}, {slider_pointer(value)}, {tail})"
                out += [text[last:start], call]
                last = end
            continue
        indent, lhs = match.groups()
        if re.fullmatch(LVALUE, value) and lhs == value:
            call = f"{name}({ctx}, {slider_pointer(value)}, {tail})"
            out += [text[last:line_start], indent, call]
        elif head.lstrip().startswith(ctype + " "):  # a declaration with a value
            call = f"{name}({ctx}, {slider_pointer(lhs)}, {tail})"
            out += [text[last:start], f"{value};\n{indent}{call}"]
        else:
            continue
        last = end
    out.append(text[last:])
    return "".join(out)


def migrate_slider(text):
    return migrate_pointer(text, "iui_slider", "float")


def migrate_tabs(text):
    return migrate_pointer(text, "iui_tabs", "int")


def migrate_textfield(text):
    """The result's fields are members of the iui_value_result the call returns.
    The icon clicks of a text field moved to the edit state and need a review,
    and so do the clear and trailing-icon clicks of a search bar."""
    # the search bar returns the same type; its clear and trailing-icon clicks
    # (cleared, trailing_clicked) have no member of the same name and stop the
    # build until they are rewritten by hand
    for call in ("iui_textfield", "iui_search_bar"):
        for start, end, args in reversed(find_calls(text, call)):
            match = re.match(r"\s*\.(value_changed|submitted)\b", text[end:])
            if match:
                name = match.group(1)
                text = (
                    text[:end]
                    + "."
                    + TEXTFIELD_MEMBER[name]
                    + text[end + match.end() :]
                )
    return re.sub(r"\biui_(?:textfield|search_bar)_result\b", "iui_value_result", text)


def migrate_values(text):
    text = migrate_tabs(text)
    text = migrate_textfield(text)
    text = migrate_slider(text)
    for name, member in VALUE_MEMBER:
        out, last = [], 0
        for start, end, args in find_calls(text, name):
            if start < last or is_statement(text, start):
                continue
            if text.startswith(".", end):  # already a member access
                continue
            out += [text[last:end], f".{member}"]
            last = end
        out.append(text[last:])
        text = "".join(out)
    return text


def migrate(text):
    for step in (
        migrate_input,
        migrate_overlays,
        migrate_nav,
        migrate_buttons,
        migrate_a11y,
        migrate_layouts,
        migrate_values,
    ):
        # a call nested in another call's arguments is rewritten on a later pass
        for _ in range(3):
            new = step(text)
            if new == text:
                break
            text = new
    return text


def main(paths):
    if not paths:
        print(__doc__.strip().split("\n\n")[0], file=sys.stderr)
        return 2
    for path in paths:
        with open(path, encoding="utf-8") as f:
            old = f.read()
        new = migrate(old)
        if new != old:
            with open(path, "w", encoding="utf-8") as f:
                f.write(new)
            print(f"rewrote {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
