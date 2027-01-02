#!/bin/sh
# Build the library with each module disabled alone, then with every module
# disabled, and check that no build leaves a reference to a function that the
# archive does not define: a module may call only the core and the modules its
# entry in mk/modules.mk lists as needs.
#
# Disabling a module also disables the modules that need it. Only the library
# is built: the unit tests exercise every module and need them all.
#
# Usage: scripts/check-module-matrix.sh [make-args...]   (default: -j<cpus>)
# Builds in a scratch directory and leaves .config and the source tree alone.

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

build() { # build <label> <module>...: the library without the modules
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
	make O="$dir" TEST_DEFCONFIG="$tmp/defconfig" $MAKE_ARGS "$dir/test/libiui.a" >/dev/null
	# External symbols, one "U name" per undefined and "addr T name" per
	# defined one; Mach-O puts an underscore in front of each name.
	nm -g "$dir/test/libiui.a" >"$tmp/nm"
	missing=$(sed 's/ _/ /' "$tmp/nm" | awk '
		NF == 2 && $1 == "U" && $2 ~ /^iui_/ { used[$2] = 1 }
		NF == 3 { defined[$3] = 1 }
		END { for (s in used) if (!(s in defined)) printf "%s ", s }')
	if [ -n "$missing" ]; then
		echo "check-module-matrix: $label leaves undefined: $missing" >&2
		status=1
	fi
}

MAKE_ARGS=${*:--j$(getconf _NPROCESSORS_ONLN)}
status=0
build "all modules"
for m in $modules; do
	# shellcheck disable=SC2046
	build "without $m" $(dependents "$m")
done
# shellcheck disable=SC2086
build "no modules" $modules
[ "$status" -eq 0 ] && echo "check-module-matrix: OK"
exit "$status"
