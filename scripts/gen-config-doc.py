#!/usr/bin/env python3
"""Generate docs/config.md from configs/Kconfig, the presets and the headers.

The reference lists every Kconfig symbol with its type, default, range,
dependencies and help text, what each preset sets, and every overridable IUI_*
macro of include/iui.h and include/iui-spec.h with its default. Nothing in it
is typed by hand.

The cost of each module and feature (flash, RAM) comes from tests/size-cost.txt,
which scripts/size-cost.py measures with the toolchain at hand; the file is
checked in because the numbers depend on the compiler, and this script checks
that it has a row for every symbol. It also checks docs/customization.md: every color role, type, shape and spacing
token, duration, easing, text role and elevation level of the headers must be
named in it, and every recipe block of tests/api-examples must be shown in it.

Usage:
  scripts/gen-config-doc.py           rewrite docs/config.md
  scripts/gen-config-doc.py --check   exit 1 if docs/config.md is out of date
                                      or docs/customization.md misses a token, or
                                      tests/size-cost.txt lacks a symbol's row
"""

import functools
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KCONFIG = ROOT / "configs" / "Kconfig"
PRESET_DIR = ROOT / "configs"
HEADERS = [ROOT / "include" / "iui.h", ROOT / "include" / "iui-spec.h"]
SIZE_BUDGET = ROOT / "tests" / "size-budget.txt"
COST = ROOT / "tests" / "size-cost.txt"
OUT = ROOT / "docs" / "config.md"
CUSTOMIZATION = ROOT / "docs" / "customization.md"
EXAMPLES = ROOT / "tests" / "api-examples"

# Presets that are not for users: the test profile's own configuration
INTERNAL_PRESETS = {"test", "test_rgb565"}


def parse_kconfig(text):
    """Return [(menu, symbol dict)] for the symbols that have a prompt."""
    symbols = []
    menu = ""
    cur = None
    in_help = False
    in_choice = False
    choice_defaults = []
    help_indent = 0
    for raw in text.splitlines():
        line = raw.rstrip()
        stripped = line.strip()
        if in_help:
            indent = len(line) - len(line.lstrip())
            if stripped == "" or indent >= help_indent:
                if stripped:
                    cur["help"].append(stripped)
                continue
            in_help = False
        m = re.match(r'menu "(.*)"', line)
        if m:
            menu = m.group(1)
            cur = None
            continue
        if re.match(r"choice\b", line):
            menu, cur, in_choice = "Display backend (choose one)", None, True
            choice_defaults = []
            continue
        if re.match(r"(endmenu|endchoice|comment)\b", line):
            cur = None
            if in_choice and line.startswith("endchoice"):
                for _, sym in symbols:
                    for d in choice_defaults:
                        if d.split()[0] == sym["name"]:
                            cond = d[len(sym["name"]) :].strip()
                            sym["defaults"].append(f"y {cond}".strip())
                menu, in_choice = "", False
            continue
        m = re.match(r"config (\w+)", line)
        if m:
            cur = {
                "name": m.group(1),
                "type": "",
                "prompt": "",
                "defaults": [],
                "range": "",
                "depends": [],
                "help": [],
                "choice": in_choice,
            }
            symbols.append((menu, cur))
            continue
        if cur is None:
            if in_choice and (m := re.match(r"\s+default\s+(.+)", line)):
                choice_defaults.append(m.group(1).strip())
            continue
        m = re.match(r'\s+(bool|int|hex|string)(?:\s+"(.*)")?$', line)
        if m:
            cur["type"], cur["prompt"] = m.group(1), m.group(2) or ""
        elif re.match(r"\s+def_bool\b", line):
            cur["type"] = "bool"
        elif (m := re.match(r"\s+range\s+(\S+)\s+(\S+)", line)) and not cur["range"]:
            cur["range"] = f"{m.group(1)} to {m.group(2)}"
        elif m := re.match(r"\s+default\s+(.+)", line):
            cur["defaults"].append(m.group(1).strip())
        elif m := re.match(r"\s+depends on\s+(.+)", line):
            cur["depends"].append(m.group(1).strip())
        elif stripped == "help":
            in_help = True
            help_indent = len(line) - len(line.lstrip()) + 1
    return [(m, s) for m, s in symbols if s["prompt"]]


def default_of(sym):
    """The default shown: the unconditional one, else the first one"""
    if sym["choice"]:
        return " ".join(sym["defaults"]) or "n"
    plain = [d for d in sym["defaults"] if " if " not in d]
    chosen = (plain or sym["defaults"] or ["n" if sym["type"] == "bool" else ""])[0]
    return re.sub(r"\s+if .*", "", chosen)


def first_sentence(lines):
    text = " ".join(lines)
    m = re.match(r"(.+?\.)(\s|$)", text)
    return (m.group(1) if m else text[:160]).replace("|", "\\|")


def parse_preset(path):
    """Return {symbol: value} for one defconfig; 'n' for a disabled one."""
    values = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"CONFIG_(\w+)=(.*)", line)
        if m:
            values[m.group(1)] = "y" if m.group(2) == "y" else m.group(2).strip('"')
            continue
        m = re.match(r"# CONFIG_(\w+) is not set", line)
        if m:
            values[m.group(1)] = "n"
    return values


def presets():
    """Return [(name, values)], 'default' (defconfig) first, then by name."""
    found = []
    for path in sorted(PRESET_DIR.glob("*defconfig")):
        name = (
            path.name[: -len("_defconfig")] if path.name != "defconfig" else "default"
        )
        if name not in INTERNAL_PRESETS:
            found.append((name, parse_preset(path)))
    found.sort(key=lambda p: (p[0] != "default", p[0]))
    return found


def comment_text(text):
    text = re.sub(r"^\s*/?\*+/?\s?|\s*\*+/\s*$", "", text, flags=re.M)
    return " ".join(text.split())


def parse_macros(path):
    """Return ([overridable macros], [fixed macro names]) of one header.

    Overridable: guarded by '#ifndef NAME' (override with -D or by defining it
    before the include). The group is the last block comment before it, the
    note a comment on the same line.
    """
    lines = path.read_text(encoding="utf-8").replace("\\\n", " ").splitlines()
    overridable, fixed = [], []
    group = ""
    group_end = -10
    i = 0
    guard = None
    while i < len(lines):
        line = lines[i]
        if re.match(r"\s*/\*", line):
            block = [line]
            while "*/" not in block[-1] and i + 1 < len(lines):
                i += 1
                block.append(lines[i])
            group = comment_text("\n".join(block))
            group_end = i
            i += 1
            continue
        m = re.match(r"#\s*ifndef\s+(IUI_\w+)", line)
        if m:
            guard = m.group(1)
            guard_comment = group if i - group_end <= 1 else ""
            i += 1
            continue
        m = re.match(r"#\s*define\s+(IUI_\w+)(\(?)\s*(.*)", line)
        if m:
            name, func, rest = m.groups()
            note = ""
            c = re.search(r"/\*(.*?)\*/\s*$", rest)
            if c:
                note, rest = " ".join(c.group(1).split()), rest[: c.start()]
            rest = rest.rstrip(" \\")
            entry = next((e for e in overridable if e["name"] == name), None)
            if name.endswith("_H_"):
                pass  # an include guard
            elif name == guard and not func:
                if entry is None:
                    entry = {
                        "name": name,
                        "default": "",
                        "kconfig": "",
                        "note": note,
                        "group": guard_comment,
                    }
                    overridable.append(entry)
                if rest.startswith("CONFIG_"):
                    entry["kconfig"] = rest
                elif not entry["default"]:
                    entry["default"] = rest
                    entry["note"] = entry["note"] or note
            elif entry is None:
                fixed.append(name + ("()" if func else ""))
        i += 1
    return overridable, fixed


def shorten(text, limit=110):
    """The text cut at a word boundary"""
    if len(text) <= limit:
        return text
    return text[:limit].rsplit(" ", 1)[0] + " ..."


def cell(text):
    return text.replace("|", "\\|")


@functools.cache
def cost_symbols():
    """The module and feature symbols of configs/Kconfig, in order"""
    parsed = parse_kconfig(KCONFIG.read_text(encoding="utf-8"))
    return [s for _, s in parsed if s["name"].startswith(("MODULE_", "FEATURE_"))]


@functools.cache
def parse_cost():
    """Return ({name: fields}, {label: value}) of tests/size-cost.txt"""
    rows, meta = {}, {}
    for line in COST.read_text(encoding="utf-8").splitlines():
        m = re.match(r"#\s*(toolchain|size tool|base):\s*(.*)", line)
        if m:
            meta[m.group(1)] = m.group(2)
        if line.strip() and not line.startswith("#"):
            fields = line.split()
            if fields[0] in rows:
                meta.setdefault("duplicates", []).append(fields[0])
            rows[fields[0]] = fields
    return rows, meta


def check_cost():
    """Problems of tests/size-cost.txt: its structure, not its numbers, which
    depend on the toolchain that make size-cost measured them with
    """
    if not COST.exists():
        return ["tests/size-cost.txt does not exist; run make size-cost"]
    rows, meta = parse_cost()
    errors = [
        f"tests/size-cost.txt has two rows for {name}"
        for name in meta.get("duplicates", [])
    ]
    for label in ("toolchain", "size tool", "base"):
        if not meta.get(label):
            errors.append(f"tests/size-cost.txt has no '{label}:' line")
    wanted = ["base"] + ["CONFIG_" + s["name"] for s in cost_symbols()]
    for name in wanted:
        row = rows.get(name)
        if row is None:
            errors.append(f"tests/size-cost.txt has no row for {name}")
        elif len(row) != 7 or row[1] not in (("-",) if name == "base" else ("y", "n")):
            errors.append(f"tests/size-cost.txt: malformed row for {name}")
        elif not all(re.fullmatch(r"-?\d+", v) for v in row[2:6]):
            errors.append(f"tests/size-cost.txt: non-numeric size for {name}")
    errors += [
        f"tests/size-cost.txt has a row for unknown {name}"
        for name in rows
        if name not in wanted
    ]
    return errors


def render_cost(out):
    """Append the per-symbol cost table of tests/size-cost.txt to @out"""
    rows, meta = parse_cost()
    base = rows["base"]
    kind, _, version = meta["toolchain"].partition(": ")
    preset = meta["base"].replace("_defconfig", "")
    together = any(rows["CONFIG_" + s["name"]][6] != "-" for s in cost_symbols())
    out += [
        "",
        "### Cost of each module and feature",
        "",
        f"The library built with the `{preset}` preset with and without each symbol,",
        "as the difference of the object sizes of `libiui.a`, measured with",
        f"{version} ({kind} toolchain). The archive is not linked, so the",
        "figures count every function of the objects, not what a linker keeps; the",
        "whole-image budgets above are what a port has to fit. Flash is text plus",
        "data; the context column is the growth of `sizeof(iui_context)`, the RAM",
        "the application allocates. A module is measured together with the modules",
        "that need it. The numbers depend on the toolchain: `make size-cost`",
        "measures them into `tests/size-cost.txt`, and `make check-docs` checks",
        "only that each symbol has a row.",
        "",
        f"The whole library: text {base[2]}, data {base[3]}, bss {base[4]}, "
        f"context {base[5]} bytes.",
        "",
        "| Symbol | In preset | Text | Data | Bss | Context |"
        + (" With |" if together else ""),
        "|--------|-----------|------|------|-----|---------|"
        + ("------|" if together else ""),
    ]
    for sym in cost_symbols():
        r = rows["CONFIG_" + sym["name"]]
        line = (
            f"| `CONFIG_{sym['name']}` | {r[1]} | {r[2]} | {r[3]} | {r[4]} | {r[5]} |"
        )
        if together:
            with_ = (
                "" if r[6] == "-" else r[6].replace("CONFIG_", "").replace(",", ", ")
            )
            line += f" {with_} |"
        out.append(line)


def render():
    symbols = parse_kconfig(KCONFIG.read_text(encoding="utf-8"))
    pres = presets()
    out = [
        "# Configuration reference",
        "",
        "Generated by `scripts/gen-config-doc.py` from `configs/Kconfig`, the presets",
        "in `configs/` and the headers; do not edit it by hand. `make check-docs`",
        "fails when it is out of date. Colors, type, shape and motion are in",
        "[customization.md](customization.md); the limits behind the capacity",
        "symbols in [capacity.md](capacity.md).",
        "",
        "Choose a configuration with `make config` (menu), `make <preset>_defconfig`",
        "or by editing `.config`; a build reads `.config` and writes `iui_config.h`.",
        "",
        "## Kconfig symbols",
        "",
    ]
    for menu in dict.fromkeys(m for m, _ in symbols):
        out += [
            f"### {menu or 'General'}",
            "",
            "| Symbol | Type | Default | Range | Depends on | Purpose |",
            "|--------|------|---------|-------|------------|---------|",
        ]
        for m, s in symbols:
            if m != menu:
                continue
            out.append(
                "| `CONFIG_{}` | {} | {} | {} | {} | {} |".format(
                    s["name"],
                    s["type"],
                    cell(f"`{default_of(s)}`" if default_of(s) else ""),
                    s["range"],
                    cell(" and ".join(s["depends"])),
                    first_sentence(s["help"]) or cell(s["prompt"]),
                )
            )
        out.append("")

    out += [
        "## Presets",
        "",
        "What each preset sets; `-` leaves the Kconfig default. `make <name>_defconfig`",
        "writes `.config` from `configs/<name>_defconfig` (`default` is",
        "`configs/defconfig`). `make ci-preset PRESET=<name>` runs the unit suite on",
        "a preset and prints `sizeof(iui_context)` of that test build (see",
        "[capacity.md](capacity.md) for the shipped sizes).",
        "",
    ]
    head = "| Symbol | Kconfig | " + " | ".join(n for n, _ in pres) + " |"
    out += [head, "|" + "---|" * (2 + len(pres))]
    used = [
        s
        for _, s in symbols
        if any(s["name"] in v for _, v in pres) and s["name"] != "CONFIGURED"
    ]
    for s in used:
        cells = [f"`{v[s['name']]}`" if s["name"] in v else "-" for _, v in pres]
        out.append(
            f"| `CONFIG_{s['name']}` | `{default_of(s)}` | " + " | ".join(cells) + " |"
        )
    out.append("")

    out += [
        "## Overridable IUI macros",
        "",
        "Each macro is guarded by `#ifndef`: define it before including the header",
        "(or pass `-D`) to override the default. A macro with a Kconfig symbol takes",
        "that symbol's value from `iui_config.h` first. The capacity macros must",
        "match between the library and its clients (`IUI_CONFIG_SIGNATURE`).",
        "",
    ]
    for path in HEADERS:
        overridable, fixed = parse_macros(path)
        rel = path.relative_to(ROOT)
        out += [
            f"### `{rel}`",
            "",
            "| Macro | Default | Kconfig | Comment |",
            "|-------|---------|---------|----------------|",
        ]
        for e in overridable:
            text = cell(shorten(e["group"]))
            if e["note"]:
                text = (text + "; " if text else "") + cell(e["note"])
            out.append(
                "| `{}` | {} | {} | {} |".format(
                    e["name"],
                    f"`{cell(e['default'])}`" if e["default"] else "",
                    f"`{e['kconfig']}`" if e["kconfig"] else "",
                    text,
                )
            )
        out.append("")
        if fixed:
            out += [
                "Not overridable (fixed by the header): "
                + ", ".join(f"`{n}`" for n in fixed)
                + ".",
                "",
            ]

    out += ["## Cost", ""]
    out += [
        "The RAM of the context follows the capacity symbols (each symbol's help",
        "text states its bytes per unit; [capacity.md](capacity.md) lists the",
        "measured context size of each preset). The whole-image flash and RAM",
        "budgets of the Cortex-M4 images (`make size`) are below, and the cost of",
        "each module and feature after them.",
        "",
        "| Image metric | Limit (bytes) |",
        "|--------------|---------------|",
    ]
    for line in SIZE_BUDGET.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            key, limit = line.split()
            out.append(f"| `{key}` | {limit} |")
    if not check_cost():
        render_cost(out)
    return "\n".join(out).rstrip("\n") + "\n"


def struct_fields(text, typedef):
    """Field names of 'typedef struct {...} <typedef>;' in a header's text"""
    end = re.search(r"\}\s*" + typedef + r"\s*;", text)
    if not end:
        sys.exit(f"gen-config-doc: no struct {typedef} in include/iui.h")
    start = text.rindex("typedef struct", 0, end.start())
    body = text[text.index("{", start) + 1 : end.start()]
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return re.findall(r"(\w+)\s*(?:\[\w*\])?;", body)


def enum_values(text, prefix):
    body = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return sorted(set(re.findall(rf"\b({prefix}\w+)\s*(?:=|,|\n|\}})", body)))


def check_customization():
    """Names the customization page must mention, and does not"""
    if not CUSTOMIZATION.exists():
        return ["docs/customization.md does not exist"]
    header, spec = (p.read_text(encoding="utf-8") for p in HEADERS)
    tokens = []
    for typedef in (
        "iui_theme_t",
        "iui_typography_scale",
        "iui_shape_tokens",
        "iui_spacing_tokens",
    ):
        tokens += [(typedef, f) for f in struct_fields(header, typedef)]
    tokens += [
        ("duration", n)
        for n in sorted(set(re.findall(r"#define (IUI_DURATION_\w+)", spec)))
    ]
    for prefix in (
        "IUI_EASING_",
        "IUI_TEXT_(?:HEADLINE|TITLE|BODY|LABEL)_",
        "IUI_ELEVATION_",
    ):
        tokens += [(prefix, n) for n in enum_values(header, prefix)]
    page = CUSTOMIZATION.read_text(encoding="utf-8")
    errors = [
        f"docs/customization.md does not name {name} ({kind})"
        for kind, name in tokens
        if f"`{name}`" not in page
    ]
    shown = set(re.findall(r"<!-- example: (\S+) -->\n```c\n", page))
    for path in sorted(EXAMPLES.glob("*.inc")):
        for name in re.findall(
            r"/\* example: (recipe-\S+) \*/", path.read_text(encoding="utf-8")
        ):
            if name not in shown:
                errors.append(f"docs/customization.md does not show {name}")
    return errors


def main(argv):
    if set(argv) - {"--check"}:
        print(__doc__.strip().split("\n\n")[0], file=sys.stderr)
        return 2
    errors = check_customization() + check_cost()
    text = render()
    stale = not OUT.exists() or OUT.read_text(encoding="utf-8") != text
    if "--check" not in argv and stale and not errors:
        OUT.write_text(text, encoding="utf-8")
        print("wrote docs/config.md")
        stale = False
    for e in errors:
        print("gen-config-doc: " + e, file=sys.stderr)
    if stale:
        print(
            "gen-config-doc: docs/config.md is out of date; "
            "run scripts/gen-config-doc.py",
            file=sys.stderr,
        )
    if errors or stale:
        return 1
    if "--check" in argv:
        print("gen-config-doc: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
