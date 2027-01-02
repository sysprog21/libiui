#!/bin/sh
# Build the default, test and bench profiles in both goal orders and compare the
# object files: a profile must not depend on which other profile was built with
# it. The tiny profile is built as well: from its own defconfig, into its own
# tree, leaving .config alone.
#
# Usage: scripts/check-profiles.sh [make-args...] (for example -j8) Needs a
# .config (run 'make defconfig' first). Works in a scratch directory and leaves
# the source tree alone.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/profiles.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

checksums() { # checksums <dir>: checksum of every object, by relative path
	(cd "$1" && find . -name '*.o' | sort | xargs cksum | cksum)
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

# The tiny profile builds from configs/tiny_defconfig in its own tree, whatever
# .config says, and leaves .config as it was
before=$(cksum .config 2>/dev/null || echo none)
make O="$tmp/c" "$@" PROFILE=tiny all >/dev/null
after=$(cksum .config 2>/dev/null || echo none)
if [ "$before" != "$after" ]; then
	echo "check-profiles: the tiny profile changed .config" >&2
	exit 1
fi
if ! grep -q 'CONFIG_IUI_MAX_WINDOWS 2$' "$tmp/c/tiny/iui_config.h" ||
	! grep -q 'CONFIG_IUI_STRING_BUFFER_SIZE 256$' "$tmp/c/tiny/iui_config.h" ||
	[ ! -f "$tmp/c/tiny/libiui.a" ] || [ ! -f "$tmp/c/tiny/libiui_example" ]; then
	echo "check-profiles: the tiny profile is not built with the tiny capacities" >&2
	exit 1
fi
echo "check-profiles: OK"
