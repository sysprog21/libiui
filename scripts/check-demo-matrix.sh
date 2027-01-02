#!/bin/sh
# Build the example application with every demo disabled on its own.
#
# The demos are listed in examples/demo-list.def. For each Kconfig symbol used
# there (a DEMO_ symbol or the module a demo needs), this script builds configs/defconfig with only that symbol turned off,
# so a demo cannot silently depend on another one. The first build keeps every
# demo on.
#
# Usage: scripts/check-demo-matrix.sh [make-args...]   (for example -j8)
# It overwrites .config and src/iui_config.h.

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
	python3 tools/kconfig/defconfig.py --kconfig configs/Kconfig "$cfg" >/dev/null
	python3 tools/kconfig/genconfig.py --header-path src/iui_config.h \
		configs/Kconfig >/dev/null
	make clean-build >/dev/null
	make "$@" libiui_example
}

[ -f tools/kconfig/defconfig.py ] || make defconfig >/dev/null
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
echo "All demo configurations build."
