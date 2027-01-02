#!/usr/bin/env python3
"""Check docs/capacity.md against the sources.

Every capacity macro defined in the sources must be named in the first column of
a table row, and every row must name tests that exist and are called. Every
capacity symbol of configs/Kconfig must be read by include/iui.h and set by each
preset in configs/*_defconfig.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / "docs" / "capacity.md"
KCONFIG = ROOT / "configs" / "Kconfig"
SOURCES = [
    ROOT / "include" / "iui.h",
    ROOT / "include" / "iui-spec.h",
    ROOT / "src" / "internal.h",
    ROOT / "src" / "dialog.c",
    ROOT / "ports" / "port.h",
    ROOT / "ports" / "port-sw.h",
]

# Every limit macro: IUI_MAX_*, action and segment counts, stack sizes and
# depths, and the named tables
LIMIT = re.compile(
    r"^\s*#\s*define\s+("
    r"IUI_(?:PORT_)?MAX_\w+"
    r"|IUI_\w+_MAX_(?:ACTIONS|SEGMENTS|TRACKED)"
    r"|IUI_\w+_STACK_(?:SIZE|DEPTH)"
    r"|IUI_FRAME_ID_SLOTS|IUI_STRING_BUFFER_SIZE"
    r"|IUI_TEXT_CACHE_\w*SIZE|IUI_SEARCH_QUERY_SIZE"
    r"|IUI_PORT_KEY_QUEUE_SIZE|DIALOG_CACHED_WIDTHS"
    r")\b",
    re.M,
)


def check_kconfig(errors):
    """Capacity symbols: read by the header, and set by every preset that sets
    any (a preset such as wasm_defconfig that only overrides the port keeps the
    Kconfig defaults).
    """
    symbols = re.findall(r"^config (IUI_\w+)$", KCONFIG.read_text(), re.M)
    header = (ROOT / "include" / "iui.h").read_text()
    for symbol in symbols:
        if not re.search(rf"^#\s*ifdef CONFIG_{symbol}\b", header, re.M):
            errors.append(f"include/iui.h does not read CONFIG_{symbol}")
    for preset in sorted((ROOT / "configs").glob("*defconfig")):
        text = preset.read_text()
        set_here = set(re.findall(r"^CONFIG_(IUI_\w+)=\d+$", text, re.M))
        if set_here:
            for symbol in symbols:
                if symbol not in set_here:
                    errors.append(f"{preset.name} does not set CONFIG_{symbol}")
    return len(symbols)


def main():
    doc = DOC.read_text()
    macros = set()
    for source in SOURCES:
        macros.update(LIMIT.findall(source.read_text()))
    tests = "\n".join(p.read_text() for p in sorted((ROOT / "tests").glob("*.c")))
    tests = re.sub(r"/\*.*?\*/", "", tests, flags=re.S)  # a comment is not a call

    # Table rows: | limit | location | today | new | kind | test |
    rows = [line for line in doc.splitlines() if line.startswith("| ")]
    rows = [r for r in rows if not r.startswith(("| Limit", "| Rule", "|--", "| -"))]
    cells = [[c.strip() for c in r.strip("|").split("|")] for r in rows]

    errors = []
    first_columns = " ".join(c[0] for c in cells)
    for macro in sorted(macros):
        if not re.search(rf"\b{macro}\b", first_columns):
            errors.append(f"{macro} is not in a row of docs/capacity.md")

    for row, c in zip(rows, cells):
        names = re.findall(r"`(test_\w+)`", c[-1])
        if not names:
            errors.append(f"no test in row: {row[:60]}")
        for name in names:
            # Defined once and called once (from a runner)
            if not re.search(rf"^static void {name}\(", tests, re.M):
                errors.append(f"{name} is not defined in tests/")
            elif len(re.findall(rf"\b{name}\(", tests)) < 2:
                errors.append(f"{name} is never run")

    symbols = check_kconfig(errors)

    for error in errors:
        print(f"check-capacity: {error}", file=sys.stderr)
    if errors:
        return 1
    print(
        f"check-capacity: {len(macros)} limits documented, {len(rows)} rows, "
        f"{symbols} Kconfig capacities"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
