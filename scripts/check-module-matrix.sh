#!/bin/sh
# Build the library and the unit test binary with every module enabled, with
# each module disabled alone, then with every module disabled. Each build must
# leave no reference to a function that the archive does not define (a module
# may call only the core and the modules its entry in mk/modules.mk lists as
# needs), and the unit test binary must build and pass: a test that needs a
# module is guarded by it.
#
# A guard that is too wide (a test that needs no module hidden behind one) would
# pass by running less, so the number of cases that pass is compared with the
# all-on run: tests/module-matrix.txt records by how many each combination falls
# short, and any other difference fails. Core tests do not move the figures; a
# test added to a module does, for it and for the modules that need it. The
# table shows that a number moved, not which guard is wrong: read the change to
# it before committing it.
#
# Disabling a module also disables the modules that need it.
#
# Usage: scripts/check-module-matrix.sh [--update] [make-args...]
#        (run it directly; make check-module-matrix passes no arguments)
#        (default make args: -j<cpus>)
# --update writes tests/module-matrix.txt from the counts measured now. Builds
# in a scratch directory and leaves .config and the source tree alone.

set -eu

# Run from a make recipe, the flags of the caller (-R, variables) would reach
# the inner makes; each one starts clean.
unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/module-matrix.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

cat >"$tmp/dump.mk" <<'EOM'
dump:
	@$(foreach m,$(MODULES),echo 'module $(m)'; \
	    $(foreach n,$(MODULE_NEEDS.$(m)),echo 'need $(m) $(n)';))
EOM
make -s -f mk/modules.mk -f "$tmp/dump.mk" dump >"$tmp/table"
modules=$(awk '$1 == "module" { print $2 }' "$tmp/table")

# dependents <module>: the module and every module that needs it, directly or
# not
dependents() {
	out=$1
	while :; do
		new=$(awk -v have=" $out " '$1 == "need" && index(have, " " $3 " ") && !index(have, " " $2 " ") { print $2 }' "$tmp/table" | sort -u)
		[ -n "$new" ] || break
		# shellcheck disable=SC2086
		out="$out $(echo $new)"
	done
	echo "$out"
}

build() { # build <label> <module>...: the library and the tests without them
	label=$1
	shift
	echo "=== $label ==="
	script=
	for m in "$@"; do
		script="$script;s/^CONFIG_MODULE_$m=y\$/# CONFIG_MODULE_$m is not set/"
	done
	sed "s/^\$//$script" configs/test_defconfig >"$tmp/defconfig"
	dir=$tmp/build-$(echo "$label" | tr -c 'A-Za-z0-9\n' '-')
	# shellcheck disable=SC2086
	make O="$dir" TEST_DEFCONFIG="$tmp/defconfig" $MAKE_ARGS "$dir/test/libiui.a" "$dir/test/libiui_test" >"$tmp/make.log" 2>&1 || {
		cat "$tmp/make.log" >&2
		echo "check-module-matrix: $label does not build" >&2
		status=1
		return
	}

	# External symbols, one "U name" per undefined and "addr T name" per defined
	# one; Mach-O puts an underscore in front of each name.
	nm -g "$dir/test/libiui.a" >"$tmp/nm"
	missing=$(sed 's/ _/ /' "$tmp/nm" | awk '
		NF == 2 && $1 == "U" && $2 ~ /^iui_/ { used[$2] = 1 }
		NF == 3 { defined[$3] = 1 }
		END { for (s in used) if (!(s in defined)) printf "%s ", s }')
	if [ -n "$missing" ]; then
		echo "check-module-matrix: $label leaves undefined: $missing" >&2
		status=1
	fi

	"$dir/test/libiui_test" >"$tmp/run.log" 2>&1 || {
		tail -n 40 "$tmp/run.log" >&2
		echo "check-module-matrix: the unit tests of $label fail" >&2
		status=1
		return
	}
	passed=$(sed -n 's/^  All \([0-9][0-9]*\) tests passed.*/\1/p' "$tmp/run.log")
	if [ -z "$passed" ]; then
		echo "check-module-matrix: $label prints no count of passing tests" >&2
		status=1
		return
	fi
	echo "$label:$passed" >>"$tmp/counts"
}

update=
for arg in "$@"; do
	shift
	if [ "$arg" = --update ]; then update=1; else set -- "$@" "$arg"; fi
done
MAKE_ARGS=${*:--j$(getconf _NPROCESSORS_ONLN)}
status=0
: >"$tmp/counts"
build "all modules"
for m in $modules; do
	# shellcheck disable=SC2046
	build "without $m" $(dependents "$m")
done
# shellcheck disable=SC2086
build "no modules" $modules

if [ "$status" -eq 0 ]; then
	# The shortfall of each combination against the all-on run
	awk -F: '
		NR == 1 { all = $2; next }
		{ printf "%s: %d\n", $1, all - $2 }' "$tmp/counts" >"$tmp/short"
	if [ -n "$update" ]; then
		{
			echo "# Cases the unit tests run in each module combination fewer than with every"
			echo "# module on. Written by scripts/check-module-matrix.sh --update; the script"
			echo "# fails when a combination differs, which is how a guard that hides too much"
			echo "# is noticed."
			cat "$tmp/short"
		} >tests/module-matrix.txt
		echo "check-module-matrix: wrote tests/module-matrix.txt"
	else
		grep -v '^#' tests/module-matrix.txt >"$tmp/want" || true
		if ! diff -u "$tmp/want" "$tmp/short" >&2; then
			echo "check-module-matrix: a combination runs a different number of cases than tests/module-matrix.txt records; a guard in tests/main.c or a test file may hide more (or less) than its module needs. If the change is meant, run scripts/check-module-matrix.sh --update" >&2
			status=1
		fi
	fi
fi
[ -z "$update" ] || [ "$status" -eq 0 ] || echo "check-module-matrix: tests/module-matrix.txt not written: a combination failed" >&2
[ "$status" -eq 0 ] && echo "check-module-matrix: OK"
exit "$status"
