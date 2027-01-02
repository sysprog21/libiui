#!/bin/sh
# Run the C unit suite against a capacity preset.
#
# Usage: scripts/check-preset.sh <preset>     (tiny, desktop, ...)
#
# The preset is configs/<preset>_defconfig. The test profile is built from its
# capacities and options, plus what the tests need whatever the preset says (the
# headless port, every module and demo: configs/test_defconfig), in its own
# tree, $O/preset-<preset> (O defaults to .build), so the library and every
# test are built with the preset's capacities. The headless and
# visual suites build their clients with the default capacities, which
# iui_init() refuses against a library built with other ones, so they are not
# run here.

set -eu

preset=${1:?usage: check-preset.sh <preset>}
root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

defconfig=configs/${preset}_defconfig
[ -f "$defconfig" ] || {
	echo "check-preset: $defconfig not found" >&2
	exit 2
}

tmp=$(mktemp "${TMPDIR:-/tmp}/preset.XXXXXX")
trap 'rm -f "$tmp"' EXIT INT TERM
# The lines of the test configuration win over those of the preset.
awk 'NR == FNR { if (match($0, /CONFIG_[A-Z0-9_]+/)) seen[substr($0, RSTART, RLENGTH)] = 1; next }
    !(match($0, /CONFIG_[A-Z0-9_]+/) && (substr($0, RSTART, RLENGTH) in seen))' \
	configs/test_defconfig "$defconfig" >"$tmp"
cat configs/test_defconfig >>"$tmp"

echo "=== Running the unit suite on the $preset preset ==="
make O="${O:-.build}/preset-$preset" TEST_DEFCONFIG="$tmp" check-unit
