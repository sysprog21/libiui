#!/bin/sh
# Build the example application with every demo disabled on its own.
#
# The demos are listed in examples/demo-list.def. For each Kconfig symbol used
# there (a DEMO_ symbol or the module a demo needs), this script builds
# configs/defconfig with only that symbol turned off, so a demo cannot silently
# depend on another one. The first build keeps every demo on.
#
# Usage: scripts/check-demo-matrix.sh [make-args...] (for example -j8) Each
# build uses the demo profile (mk/profiles.mk) in a scratch tree, so .config and
# the build trees of the source tree are left alone.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/demo-matrix.XXXXXX")
trap 'rm -rf "$tmp"' EXIT INT TERM

syms=$(sed -n 's/^#ifdef CONFIG_\(\(DEMO\|MODULE\)_[A-Z_]*\)$/\1/p' examples/demo-list.def)

build() { # build <label> <defconfig> [make-args...]
	label=$1
	cfg=$2
	shift 2
	echo "=== $label ==="
	rm -rf "$tmp/out"
	make "$@" O="$tmp/out" PROFILE=demo DEMO_DEFCONFIG="$cfg" libiui_example
}

before=$(cksum <.config 2>/dev/null || echo none)
build "all demos" configs/defconfig "$@"
for sym in $syms; do
	sed "s/^CONFIG_$sym=y\$/# CONFIG_$sym is not set/" configs/defconfig \
		>"$tmp/defconfig"
	grep -q "^# CONFIG_$sym is not set" "$tmp/defconfig" || {
		echo "$sym is not enabled in configs/defconfig" >&2
		exit 1
	}
	build "without $sym" "$tmp/defconfig" "$@"
done
after=$(cksum <.config 2>/dev/null || echo none)
if [ "$before" != "$after" ]; then
	echo "check-demo-matrix: .config was changed" >&2
	exit 1
fi
echo "All demo configurations build."
