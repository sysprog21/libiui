#!/bin/sh
# Check the build rules of the WebAssembly port.
#
# - the export list of the link holds each function of ports/wasm-exports.h
#   once (a comment line in the header is not a function)
# - a goal of the test profile that builds the wasm or mcu tree (check-parity)
#   waits for a goal of that profile given with it, and check-wasm-browser for
#   check-parity, so that -j never makes two makes write one tree
# - find-dead.sh fails when it is told to scan the WebAssembly port and emcc is
#   missing
# and with emcc, in a scratch tree:
# - a .wasm that is gone (the example, the probe, the replay programs) is made
#   again by its own recipe
# - a dry run leaves the program alone
# - a change of mk/sources.mk links the example again
#
# Usage: scripts/check-wasm-build.sh [make-args...] (default: -j<cpus>) The
# build goes in a scratch directory; the source tree is left alone.

set -eu

# Run from a make recipe, the flags of the caller would reach the inner makes
unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

[ $# -gt 0 ] || set -- "-j$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/wasm-build.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

status=0
fail() {
	echo "check-wasm-build: $*" >&2
	status=1
}

# Ordering of the profiles
order() { # order <profile-of-the-goal> <profile-it-waits-for> <goals...>
	p=$1
	q=$2
	shift 2
	make -pn O="$tmp/dry" "$@" 2>/dev/null | grep -m1 "^profile\\.$p: " | grep -q "profile\\.$q" ||
		fail "make $* does not run profile $q before profile $p"
}
order test wasm check-parity wasm-replay
order test mcu check-parity check-mcu
# Both goals of the test profile build the wasm tree
make -pn O="$tmp/dry" check-parity check-wasm-browser 2>/dev/null |
	grep -q '^check-wasm-browser: .*| .*check-parity' ||
	fail "make check-parity check-wasm-browser runs both builds of the wasm tree at once"

# find-dead.sh and a missing emcc
mkdir "$tmp/cfg"
: >"$tmp/cfg/iui_config.h"
if DEAD_REQUIRE_WASM=1 PATH=/usr/bin:/bin sh scripts/find-dead.sh "$tmp/cfg" >/dev/null 2>&1; then
	fail "find-dead.sh passes with DEAD_REQUIRE_WASM and no emcc"
fi

if ! command -v emcc >/dev/null 2>&1; then
	echo "check-wasm-build: emcc not found: skipping the Emscripten builds"
	[ "$status" -eq 0 ] && echo "check-wasm-build: OK"
	exit "$status"
fi

# wasm <make-args...>: the wasm profile, in the scratch tree
wasm() {
	make -f mk/profile.mk PROFILE=wasm O="$tmp/out" CC=emcc AR=emar CFLAGS= LDFLAGS= "$@"
}
out=$tmp/out/wasm
programs="$out/libiui_example $out/wasm-probe.js $out/replay-argb.js $out/replay-rgb565.js $out/replay-browser.js"
# shellcheck disable=SC2086
wasm "$@" wasm-browser wasm-replay $out/wasm-probe.js >/dev/null ||
	{
		echo "check-wasm-build: the build failed" >&2
		exit 1
	}

# The companions come back
for js in $programs; do
	w=${js%.js}.wasm
	rm -f "$w"
	wasm "$@" -n "$w" >/dev/null 2>&1 || :
	[ -e "$js" ] || fail "a dry run for ${w#"$out"/} removed ${js#"$out"/}"
	wasm "$@" "$w" >/dev/null 2>&1 && [ -s "$w" ] ||
		fail "no recipe makes ${w#"$out"/} again"
done

# The export list: one entry per function
link=$(wasm "$@" -n -W mk/sources.mk "$out/libiui_example" 2>&1 | grep 'EXPORTED_FUNCTIONS')
[ -n "$link" ] || fail "a change of mk/sources.mk does not link the example again"
for f in $(sed -n 's/^[a-z][a-z0-9_ ]* \**\(iui_wasm_[a-z0-9_]*\)[^a-z0-9_].*/\1/p' ports/wasm-exports.h); do
	n=$(printf '%s\n' "$link" | grep -o "\"_$f\"" | wc -l)
	[ "$n" -eq 1 ] || fail "_$f is in the export list $n times"
done

[ "$status" -eq 0 ] && echo "check-wasm-build: OK"
exit "$status"
