#!/usr/bin/env python3
"""The image sizes that docs/mcu.md quotes agree with tests/size-budget.txt.

A quoted size reads "`image.metric` is N B of LIMIT B", possibly over a line end. LIMIT must be the
budget file's limit, and N must lie within 2% below it, as the limit is set
about 1% above the measured size. The replay image must be quoted.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NUM = r"(\d{1,3}(?:,\d{3})*)"
QUOTE = re.compile(rf"`(\w+\.(?:flash|ram))`\s+is\s+{NUM}\s+B\s+of\s+{NUM}\s+B\b")
REQUIRED = ("replay.flash", "replay.ram")
SLACK = 0.02


def budget(text):
    """Return {image.metric: limit} from the budget file."""
    limits = {}
    for line in text.splitlines():
        fields = line.split("#", 1)[0].split()
        if len(fields) == 2:
            limits[fields[0]] = int(fields[1])
    return limits


def check(doc, limits):
    """Return the problems found in the document's quoted sizes."""
    errors, seen = [], set()
    visible = re.sub(r"<!--.*?-->", "", doc, flags=re.S)
    for key, size, limit in QUOTE.findall(visible):
        size, limit = int(size.replace(",", "")), int(limit.replace(",", ""))
        seen.add(key)
        if key not in limits:
            errors.append(f"{key} has no budget")
        elif limit != limits[key]:
            errors.append(f"{key}: limit {limit:,} B, budget {limits[key]:,} B")
        elif not limits[key] * (1 - SLACK) <= size <= limits[key]:
            errors.append(f"{key}: {size:,} B is not within 2% of {limits[key]:,} B")
    errors += [f"{key} is not quoted" for key in REQUIRED if key not in seen]
    return errors


def main():
    doc = (ROOT / "docs/mcu.md").read_text(encoding="utf-8")
    limits = budget((ROOT / "tests/size-budget.txt").read_text(encoding="utf-8"))
    errors = check(doc, limits)
    for e in errors:
        print(f"docs/mcu.md: {e}", file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
