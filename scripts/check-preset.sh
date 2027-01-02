#!/bin/sh
# Run the C unit suite against a capacity preset.
#
# Usage: scripts/check-preset.sh <preset> (tiny, desktop, ...)
#
# The preset is configs/<preset>_defconfig. The test profile is built from its
# capacities and options, plus what the tests need whatever the preset says (the
# headless port, every module and demo: configs/test_defconfig), in its own
# tree, $O/preset-<preset> (O defaults to .build), so the library and every test
# are built with the preset's capacities. The headless and visual suites build
# their clients with the default capacities, which iui_init() refuses against a
# library built with other ones, so they are not run here.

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
trap 'rm -f "$tmp"' EXIT
trap 'exit 1' INT TERM

# The lines of the test configuration win over those of the preset, except for
# the features: a preset that turns a feature off is tested with it off. A line
# sets or unsets a symbol as 'CONFIG_X=v' or '# CONFIG_X is not set'; a comment
# that only mentions a name sets nothing.
sym='function sym(l) {
    if (match(l, /^CONFIG_[A-Z0-9_]+=/)) return substr(l, RSTART, RLENGTH - 1)
    if (match(l, /^# CONFIG_[A-Z0-9_]+ is not set/)) return substr(l, 3, RLENGTH - 13)
    return ""
}'
awk "$sym"'
    FILENAME == ARGV[1] { test[sym($0)] = 1; next }
    { s = sym($0) }
    s == "" || !(s in test) || s ~ /^CONFIG_FEATURE_/' configs/test_defconfig "$defconfig" >"$tmp"
awk "$sym"'
    FILENAME == ARGV[1] { if (sym($0) ~ /^CONFIG_FEATURE_/) feature[sym($0)] = 1; next }
    !(sym($0) in feature)' "$defconfig" configs/test_defconfig >>"$tmp"

echo "=== Running the unit suite on the $preset preset ==="
make O="${O:-.build}/preset-$preset" TEST_DEFCONFIG="$tmp" check-unit
