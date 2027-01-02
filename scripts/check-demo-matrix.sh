#!/bin/sh
# Build the example application with every demo disabled on its own.
#
# The demos are listed in examples/demo-list.def. For each Kconfig symbol used
# there (a DEMO_ symbol or the module a demo needs), this script builds
# configs/defconfig with only that symbol turned off, so a demo cannot silently
# depend on another one. The first build keeps every demo on.
#
# It first checks that the carousel and the side sheet appear in a demo.
#
# Usage: scripts/check-demo-matrix.sh [make-args...] (for example -j8) Each
# build uses the demo profile (mk/profiles.mk) in a scratch tree, so .config and
# the build trees of the source tree are left alone.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/demo-matrix.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

# The components demo shows the carousel and the side sheet: a call that goes
# away takes the only demonstration of the widget with it.
for api in iui_carousel_begin IUI_OVERLAY_SIDE_SHEET; do
	grep -q "$api" examples/*.c || {
		echo "check-demo-matrix: no demo uses $api" >&2
		exit 1
	}
done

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
