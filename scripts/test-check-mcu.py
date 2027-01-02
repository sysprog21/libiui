#!/usr/bin/env python3
"""Check the table that make size prints (scripts/check-mcu.py size, then
scripts/size-cost.py --combinations), read from a file:

  - the per-image rows (minimal, full, replay): flash is text plus data
  - the budget rows: ram and flash agree with those rows, headroom is the
    limit minus the value, and the limits are those of tests/size-budget.txt
  - the column headers and the compiler banner (the first line of the
    combination section, with a gcc name and version)
  - that every row appears once, in order
  - the combination rows: one for the core alone ("none"), one per module of
    mk/modules.mk and one for all of them, each with text, data, bss, flash
    (text + data) and ram (data + bss); in no column is a module smaller
    than the core or bigger than all modules

Without a file argument, the checker itself is tested on made-up tables.

Usage: scripts/test-check-mcu.py [size-output-file]
"""

import functools
import importlib.util
import re
import sys
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
IMAGES = ("minimal", "full", "replay")


@functools.cache
def load(name):
    spec = importlib.util.spec_from_file_location(
        name.replace("-", "_"), HERE / f"{name}.py"
    )
    module = importlib.util.module_from_spec(spec)
    sys.modules[module.__name__] = module
    spec.loader.exec_module(module)
    return module


IMAGE_HEADER = "  image       .text   .data    .bss   flash = text + data"
COMBO_HEADER = "  modules         text   data   bss   flash   ram"
BANNER = re.compile(
    r"Library size per module combination, arm toolchain: \S*gcc.* \d+\.\d+.*"
)
IMAGE_ROW = re.compile(r"  (\w+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)")
BUDGET_ROW = re.compile(
    r"  (\w+)\.(flash|ram)\s+(\d+) of\s+(\d+)  \(headroom (-?\d+)\)"
)
COMBO_ROW = re.compile(r"  (\w+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)")


def check(text, modules, budget):
    """The problems of a `make size` output, as a list of strings"""
    problems = []
    lines = text.splitlines()

    def section(title, header):
        """The lines after @title and the @header line that follows it"""
        if lines.count(title) != 1:
            problems.append(f"{title!r} appears {lines.count(title)} times")
            return []
        rest = lines[lines.index(title) + 1 :]
        end = next((i for i, l in enumerate(rest) if l.startswith("===")), len(rest))
        rest = rest[:end]
        if header not in rest:
            problems.append(f"{title}: no header {header.strip()!r}")
            return []
        return rest[rest.index(header) + 1 :]

    images, names = {}, []
    body = section("=== Cortex-M4 image sizes ===", IMAGE_HEADER)
    for line in body:
        m = IMAGE_ROW.fullmatch(line)
        if not m:
            continue
        names.append(m[1])
        t, d, b, flash = (int(m[i]) for i in (2, 3, 4, 5))
        images[m[1]] = (flash, d + b)
        if flash != t + d:
            problems.append(f"{m[1]}: flash {flash} is not {t} + {d}")
    if names != list(IMAGES):
        problems.append(f"image rows {names}, expected {list(IMAGES)}")

    keys = []
    for line in body:
        m = BUDGET_ROW.fullmatch(line)
        if not m:
            continue
        key = f"{m[1]}.{m[2]}"
        keys.append(key)
        value, limit, room = int(m[3]), int(m[4]), int(m[5])
        if m[1] in images and value != images[m[1]][m[2] == "ram"]:
            problems.append(f"{key}: {value} differs from the image row")
        if limit != budget.get(key):
            problems.append(f"{key}: limit {limit}, not {budget.get(key)}")
        if room != limit - value:
            problems.append(f"{key}: headroom {room}, not {limit - value}")
    wanted = [f"{i}.{m}" for i in IMAGES for m in ("flash", "ram")]
    if keys != wanted:
        problems.append(f"budget rows {keys}, expected {wanted}")

    body = section("=== Library size per module combination ===", COMBO_HEADER)
    if body:
        banner = lines[lines.index("=== Library size per module combination ===") + 1]
        if not BANNER.fullmatch(banner):
            problems.append("no compiler banner with a version after the section title")
    labels, cols = [], {}
    for line in body:
        m = COMBO_ROW.fullmatch(line)
        if m:
            labels.append(m[1])
            cols[m[1]] = [int(m[i]) for i in range(2, 7)]
    if labels != ["none", *modules, "all"]:
        problems.append(
            f"combination rows {labels}, expected {['none', *modules, 'all']}"
        )
    for label, (text_, data, bss, flash, ram) in cols.items():
        if flash != text_ + data or ram != data + bss:
            problems.append(f"{label}: flash {flash} or ram {ram} is not derived")
        for name, at in (
            ("text", 0),
            ("data", 1),
            ("bss", 2),
            ("flash", 3),
            ("ram", 4),
        ):
            if (text_, data, bss, flash, ram)[at] < cols.get("none", [0] * 5)[at]:
                problems.append(f"{label}: {name} smaller than the core alone")
            if (text_, data, bss, flash, ram)[at] > cols.get("all", [1 << 62] * 5)[at]:
                problems.append(f"{label}: {name} bigger than all modules")
    return problems


def table(modules, banner="gcc (made up) 13.2.1 20231009", texts=None, ram=None):
    """A well-formed output for @modules, as make size prints it. @ram maps a
    label to its (data, bss); the others have (0, 1)."""
    out = ["=== Cortex-M4 image sizes ===", IMAGE_HEADER]
    for i, image in enumerate(IMAGES):
        out.append(f"  {image:8} {1000 + i:8d} {8:7d} {100:7d}   {1008 + i}")
    out.append("Against tests/size-budget.txt:")
    budget = load("check-mcu").read_budget()
    for i, image in enumerate(IMAGES):
        for metric, value in (("flash", 1008 + i), ("ram", 108)):
            limit = budget[f"{image}.{metric}"]
            out.append(
                f"  {image}.{metric:5} {value:8d} of {limit:8d}  "
                f"(headroom {limit - value})"
            )
    out += [
        "=== Library size per module combination ===",
        f"Library size per module combination, arm toolchain: {banner}",
        "(base preset tiny, features as in it; bytes, whole archive)",
        COMBO_HEADER,
    ]
    for i, label in enumerate(["none", *modules, "all"]):
        text = (texts or {}).get(label, 1000 + 100 * i if label != "all" else 9000)
        data, bss = (ram or {}).get(label, (0, 1))
        out.append(
            f"  {label:<12}{text:8d}{data:7d}{bss:6d}{text + data:8d}{data + bss:6d}"
        )
    return "\n".join(out) + "\n"


def modules_of_make():
    return [k.lower() for k in load("size-cost").module_needs()]


class Checker(unittest.TestCase):
    def setUp(self):
        self.modules = ["basic", "input", "list"]
        self.budget = load("check-mcu").read_budget()

    def problems(self, text):
        return check(text, self.modules, self.budget)

    def test_well_formed(self):
        self.assertEqual(self.problems(table(self.modules)), [])

    def test_missing_row(self):
        text = table(self.modules).replace("  input ", "  inpu_ ")
        self.assertTrue(self.problems(text))

    def test_wrong_flash(self):
        text = table(self.modules).replace("   1009\n", "   1010\n", 1)
        self.assertTrue(any("flash" in p for p in self.problems(text)))

    def test_wrong_headroom(self):
        text = re.sub(
            r"headroom (\d+)\)",
            lambda m: f"headroom {int(m[1]) + 1})",
            table(self.modules),
            count=1,
        )
        self.assertTrue(any("headroom" in p for p in self.problems(text)))

    def test_no_banner(self):
        text = table(self.modules, banner="gcc")
        self.assertTrue(any("banner" in p for p in self.problems(text)))

    def test_duplicate_rows(self):
        text = table(self.modules)
        for row in ("  list ", "  full     ", "  full.ram"):
            line = next(l for l in text.splitlines() if l.startswith(row))
            self.assertTrue(self.problems(text.replace(line, line + "\n" + line)), row)

    def test_swapped_header(self):
        text = table(self.modules).replace("data   bss", "bss   data")
        self.assertTrue(any("header" in p for p in self.problems(text)))

    def test_banner_after_table(self):
        lines = table(self.modules).splitlines()
        banner = next(l for l in lines if l.startswith("Library size per"))
        lines.remove(banner)
        self.assertTrue(self.problems("\n".join(lines + [banner]) + "\n"))

    def test_garbage_banner(self):
        text = table(self.modules, banner="garbage 1.2")
        self.assertTrue(any("banner" in p for p in self.problems(text)))

    def test_module_names_with_digits(self):
        self.modules = ["io_2", "list"]
        self.assertEqual(self.problems(table(self.modules)), [])

    def test_module_larger_than_all(self):
        text = table(self.modules, texts={"list": 99999})
        self.assertTrue(any("bigger" in p for p in self.problems(text)))

    def test_module_smaller_than_core(self):
        text = table(self.modules, texts={"list": 10})
        self.assertTrue(any("smaller" in p for p in self.problems(text)))

    def test_data_and_bss_are_bounded_too(self):
        for label, cell, word in (
            ("list", (0, 0), "smaller"),  # bss under the core's
            ("list", (5, 1), "bigger"),  # data and ram over all modules'
        ):
            text = table(self.modules, ram={label: cell})
            found = self.problems(text)
            self.assertTrue(any(word in p for p in found), (cell, found))


def main(argv):
    if len(argv) == 1:
        unittest.main(argv=argv[:1])
    problems = check(
        Path(argv[1]).read_text(),
        modules_of_make(),
        load("check-mcu").read_budget(),
    )
    for p in problems:
        print(f"test-check-mcu: {p}", file=sys.stderr)
    if not problems:
        print("test-check-mcu: the size table is complete")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
