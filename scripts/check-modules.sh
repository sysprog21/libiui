#!/bin/sh
# Check the module table (mk/modules.mk) against the tree.
#
# Fails when
#   - a src/*.c or tests/test-*.c file is not in the table, or is in it twice
#   - the table names a file that does not exist
#   - a Kconfig MODULE_ symbol has no entry, or an entry has no symbol
#   - configs/test_defconfig leaves a module off (the tests need them all)
#   - a module's needs are not all modules, or Kconfig lacks the dependency
#
# Usage: scripts/check-modules.sh

set -eu

# Run from a make recipe, the flags of the caller would reach the inner make
unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/modules.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

# Print the table: "srcs <file>", "tests <file>", "module <NAME>", "need <NAME>
# <NEED>" and "feature <NAME>", one per line
cat >"$tmp/dump.mk" <<'EOM'
dump:
	@$(foreach f,$(CORE_SRCS),echo 'srcs $(f)';)
	@$(foreach f,$(CORE_TESTS) $(STANDALONE_TESTS),echo 'tests $(f)';)
	@$(foreach m,$(MODULES),echo 'module $(m)'; \
	    $(foreach f,$(MODULE_SRCS.$(m)),echo 'srcs $(f)';) \
	    $(foreach f,$(MODULE_TESTS.$(m)),echo 'tests $(f)';) \
	    $(foreach n,$(MODULE_NEEDS.$(m)),echo 'need $(m) $(n)';))
	@$(foreach m,$(FEATURES),echo 'feature $(m)'; \
	    $(foreach f,$(FEATURE_TESTS.$(m)),echo 'tests $(f)';))
EOM
make -s -f mk/modules.mk -f "$tmp/dump.mk" dump >"$tmp/table"

status=0
fail() {
	echo "check-modules: $*" >&2
	status=1
}

for kind in srcs tests; do
	if [ "$kind" = srcs ]; then
		pattern='src/*.c'
	else
		pattern='tests/test-*.c tests/replay*.c tests/common.c tests/main.c'
	fi
	awk -v k="$kind" '$1 == k { print $2 }' "$tmp/table" | sort >"$tmp/listed"
	# shellcheck disable=SC2086
	ls $pattern | sort >"$tmp/found"
	for f in $(uniq -d "$tmp/listed"); do
		fail "$f is listed more than once"
	done
	for f in $(comm -13 "$tmp/listed" "$tmp/found"); do
		fail "$f is in no module (add it to mk/modules.mk)"
	done
	for f in $(comm -23 "$tmp/listed" "$tmp/found"); do
		fail "mk/modules.mk lists $f, which does not exist"
	done
done

sed -n 's/^config MODULE_\([A-Z0-9_]*\)$/\1/p' configs/Kconfig | sort >"$tmp/symbols"
awk '$1 == "module" { print $2 }' "$tmp/table" | sort >"$tmp/modules"
for m in $(comm -23 "$tmp/symbols" "$tmp/modules"); do
	fail "Kconfig MODULE_$m has no entry in mk/modules.mk"
done
for m in $(comm -13 "$tmp/symbols" "$tmp/modules"); do
	fail "mk/modules.mk lists $m, which has no Kconfig MODULE_ symbol"
done
for m in $(cat "$tmp/modules"); do
	grep -q "^CONFIG_MODULE_$m=y\$" configs/test_defconfig ||
		fail "configs/test_defconfig does not enable MODULE_$m"
done
for f in $(awk '$1 == "feature" { print $2 }' "$tmp/table"); do
	grep -q "^config FEATURE_$f\$" configs/Kconfig ||
		fail "mk/modules.mk lists feature $f, which has no Kconfig symbol"
done

# Kconfig block of each module: from its config line to the next one
grep '^need ' "$tmp/table" >"$tmp/needs.in" || true
while read -r _ m need; do
	grep -qx "$need" "$tmp/modules" || {
		fail "$m needs $need, which is not a module"
		continue
	}
	awk -v s="config MODULE_$m" '
		$0 == s { on = 1; next }
		/^(config|menu|endmenu|comment)/ { on = 0 }
		# a plain conjunction: not negated, not one of several
		on && $1 == "depends" && $2 == "on" && $0 !~ /\|\|/ \
		    && $0 ~ "(^|[^A-Za-z0-9_!])MODULE_'"$need"'([^A-Za-z0-9_]|$)" { ok = 1 }
		END { exit !ok }' configs/Kconfig ||
		fail "$m needs $need but its Kconfig block has no 'depends on MODULE_$need'"
done <"$tmp/needs.in"

[ "$status" -eq 0 ] && echo "check-modules: OK ($(wc -l <"$tmp/modules") modules)"
exit "$status"
