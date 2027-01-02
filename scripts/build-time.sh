#!/bin/sh
# Time the build of the test profile: cold, no-op, one source file touched and
# one public header touched. Report only: the numbers go to the CI log and the
# script exits 0 whatever they are.
#
# Targets on 8 cores: cold 5 s or less, no-op 0.1 s or less.
#
# Usage: scripts/build-time.sh [make-args...]   (default: -j<cpus>)
# The build goes in a scratch directory; ccache is off so that cold is cold,
# and the source tree is left as it was (the touched files get a new mtime).

set -eu

# Run from a make recipe, the flags of the caller would reach the inner makes
unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/build-time.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

[ $# -gt 0 ] || set -- "-j$(getconf _NPROCESSORS_ONLN)"
export NO_CCACHE=1

# now: milliseconds since the epoch
if [ "$(date +%s%N 2>/dev/null | tr -d '0-9')" = "" ] && [ "$(date +%N)" != "N" ]; then
	now() { echo $(($(date +%s%N) / 1000000)); }
else
	now() { python3 -c 'import time; print(int(time.time() * 1000))'; }
fi

# step <label> <file-to-touch or ""> <make-args...>: touch the file, then
# build the test profile and print the time
step() {
	label=$1
	touched=$2
	shift 2
	[ -z "$touched" ] || touch "$touched"
	t0=$(now)
	make O="$tmp/out" "$@" libiui_test >/dev/null
	t1=$(now)
	ms=$((t1 - t0))
	printf '%-22s %d.%03d s\n' "$label" $((ms / 1000)) $((ms % 1000))
	last=$ms
}

# The Kconfig tools are cloned on first use: keep that out of the cold time
[ -f tools/kconfig/kconfiglib.py ] || make -f mk/kconfig.mk tools/kconfig/kconfiglib.py >/dev/null

echo "build-time: test profile, make $*, no ccache"
step "cold" "" "$@"
cold=$last
step "no-op" "" "$@"
noop=$last
# Touch after a pause: a coarse file system clock must see a newer mtime
sleep 1
step "one source file" src/core.c "$@"
sleep 1
step "public header" include/iui.h "$@"

[ "$cold" -le 5000 ] || echo "build-time: cold build over 5 s (target on 8 cores)"
[ "$noop" -le 100 ] || echo "build-time: no-op build over 0.1 s"
exit 0
