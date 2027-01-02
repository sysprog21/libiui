#!/bin/sh
# Build the default, test and bench profiles in both goal orders and compare
# the object files: a profile must not depend on which other profile was built
# with it.
#
# Usage: scripts/check-profiles.sh [make-args...]   (for example -j8)
# Needs a .config (run 'make defconfig' first). Works in a scratch directory
# and leaves the source tree alone.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/profiles.XXXXXX")
trap 'rm -rf "$tmp"' EXIT INT TERM

checksums() { # checksums <dir>: checksum of every object, by relative path
	(cd "$1" && find . -name '*.o' | sort | xargs md5sum | md5sum)
}

# Build the benchmark programs without running them
bench=bench/bench-render
make O="$tmp/a" "$@" all "$tmp/a/$bench" libiui_test >/dev/null
make O="$tmp/b" "$@" libiui_test "$tmp/b/$bench" all >/dev/null
a=$(checksums "$tmp/a")
b=$(checksums "$tmp/b")
if [ "$a" != "$b" ]; then
	echo "check-profiles: objects differ between goal orders" >&2
	exit 1
fi
echo "check-profiles: OK"
