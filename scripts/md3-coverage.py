#!/usr/bin/env python3
"""Check docs/md3-coverage.md against the tree.

Fails when
  - a row has an unknown state, or evidence that does not match its state
  - a named API symbol is not in include/iui.h
  - a named spec entry is not a COMPONENT of src/md3-spec.dsl
  - a named golden image or test function does not exist
  - a COMPONENT of the DSL is named by no row
  - a variant of OUT_OF_SCOPE is missing or not out-of-scope; delete its entry
    there when the feature ships

A "done" row needs API, spec, golden and test and an empty gap column; a
"partial" row needs an API and lacks at least one of the other three, with the
gap said; "planned" and "out-of-scope" rows name no evidence.

Usage: scripts/md3-coverage.py [--root DIR]
"""

import argparse
from collections import Counter
import re
import sys
from pathlib import Path

STATES = ("done", "partial", "planned", "out-of-scope")
# Variants that are decided to stay out of the toolkit: they may not be "planned"
OUT_OF_SCOPE = (
    ("Slider", "vertical"),
    ("Text field", "floating label"),
    ("Text field", "multi-line"),
    ("Menu", "submenu"),
    ("Date picker", "range, docked, input"),
    ("Time picker", "input"),
)
COLUMNS = ("family", "variant", "state", "api", "spec", "golden", "test", "gap")


def cells(line):
    return [c.strip() for c in line.strip().strip("|").split("|")]


def names(cell):
    return [] if cell in ("", "-") else [n.strip() for n in cell.split(",")]


def parse(text, errors):
    """Rows of the table under '## Matrix' as dicts"""
    rows = []
    in_matrix = False
    for line in text.splitlines():
        if line.startswith("## "):
            in_matrix = line.strip() == "## Matrix"
            continue
        if not in_matrix or not line.startswith("|"):
            continue
        c = cells(line)
        if c[0] == "Family" or set(c[0]) <= set("-"):
            continue
        if len(c) == len(COLUMNS):
            rows.append(dict(zip(COLUMNS, c)))
        else:
            errors.append(f"malformed row: {line[:60]}")
    return rows


def check_row(row, root, idents, spec, tests, errors):
    name = f"{row['family']} / {row['variant']}"
    state = row["state"]
    if state not in STATES:
        errors.append(f"{name}: unknown state '{state}'")
        return
    api, sp, gold, test = (names(row[k]) for k in ("api", "spec", "golden", "test"))
    if state in ("planned", "out-of-scope"):
        if api or sp or gold or test:
            errors.append(f"{name}: {state} row names evidence")
        if not row["gap"]:
            errors.append(f"{name}: {state} row has no reason")
        return
    if not api:
        errors.append(f"{name}: {state} row has no API")
    if state == "done" and not (sp and gold and test):
        errors.append(f"{name}: done row lacks a spec, golden or test")
    if state == "done" and row["gap"]:
        errors.append(f"{name}: done row carries a gap note; make the gap its own row")
    if state == "partial":
        if sp and gold and test:
            errors.append(f"{name}: has every evidence; make it done")
        if not row["gap"]:
            errors.append(f"{name}: partial row does not say what is missing")
    for sym in api:
        if sym not in idents:
            errors.append(f"{name}: '{sym}' is not in include/iui.h")
    for s in sp:
        if s not in spec:
            errors.append(f"{name}: no COMPONENT '{s}' in the spec")
    for g in gold:
        if not (root / "tests/golden" / f"{g}.png").is_file():
            errors.append(f"{name}: no golden image '{g}'")
    for t in test:
        path, _, func = t.partition("::")
        src = root / "tests" / path
        if not func or not re.fullmatch(r"[\w-]+\.c", path) or not src.is_file():
            errors.append(f"{name}: bad test reference '{t}'")
            continue
        if path not in tests:
            tests[path] = re.sub(r"/\*.*?\*/|//[^\n]*", "", src.read_text(), flags=re.S)
        body = tests[path]
        fn = re.escape(f"test_{func}")
        if not re.search(rf"^static void {fn}\(void\)\s*\{{", body, re.M):
            errors.append(f"{name}: no test function test_{func} in {path}")
        elif not re.search(rf"^\s+{fn}\(\);", body, re.M):
            errors.append(f"{name}: test_{func} is never called in {path}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--root", default=Path(__file__).resolve().parent.parent)
    root = Path(ap.parse_args().root)
    text = (root / "docs/md3-coverage.md").read_text()
    header = re.sub(
        r"/\*.*?\*/|//[^\n]*", "", (root / "include/iui.h").read_text(), flags=re.S
    )
    idents = set(re.findall(r"\w+", header))
    spec = set(
        re.findall(
            r"^\s*COMPONENT\s+(\w+)", (root / "src/md3-spec.dsl").read_text(), re.M
        )
    )

    errors = []
    if not re.search(r"^Catalog snapshot: \d{4}-\d\d-\d\d", text, re.M):
        errors.append("no 'Catalog snapshot: <date>' line")
    rows = parse(text, errors)
    if not rows:
        errors.append("no rows under '## Matrix'")
    seen = set()
    tests = {}
    for row in rows:
        key = (row["family"], row["variant"])
        if key in seen:
            errors.append(f"{key[0]} / {key[1]}: listed twice")
        seen.add(key)
        check_row(row, root, idents, spec, tests, errors)

    states = {(r["family"], r["variant"]): r["state"] for r in rows}
    for key in OUT_OF_SCOPE:
        if key not in states:
            errors.append(f"{key[0]} / {key[1]}: row not found")
        elif states[key] != "out-of-scope":
            errors.append(f"{key[0]} / {key[1]}: is {states[key]}, not out-of-scope")

    used = {s for r in rows for s in names(r["spec"])}
    for missing in sorted(spec - used):
        errors.append(f"spec COMPONENT '{missing}' is in no row")

    if errors:
        for e in errors:
            print(f"check-md3: {e}", file=sys.stderr)
        return 1

    count = Counter(r["state"] for r in rows)
    families = {r["family"] for r in rows}
    have = {r["family"] for r in rows if r["state"] in ("done", "partial")}
    print(
        "md3 coverage: "
        + ", ".join(f"{count[s]} {s}" for s in STATES)
        + f"; {len(have)} of {len(families)} families have an implementation"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
