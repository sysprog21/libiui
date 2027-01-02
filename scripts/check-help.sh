#!/bin/sh
# Check the help table (mk/help.mk) against the goals that exist.
#
# Fails when
#   - a goal declared .PHONY in the Makefile or mk/*.mk, or named by a profile,
#     has no HELP line, or a HELP line names no such goal
#   - a profile has no PROFILE_HELP line
#   - a preset has no PRESET_HELP line or no configs/<name>_defconfig, or a
#     configs/<name>_defconfig (other than the test ones) is no preset
#   - 'make help' does not print every one of them
#
# Usage: scripts/check-help.sh

set -eu

# Run from a make recipe, the flags of the caller (-R, variables) would reach
# the inner makes; each one starts clean.
unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/help.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

cat >"$tmp/dump.mk" <<'EOM'
dump:
	@$(foreach g,$(HELP_GOALS),echo 'help $(g)';)
	@$(foreach g,$(HELP_GOALS),$(if $(HELP.$(g)),,echo 'nohelp $(g)';))
	@$(foreach g,$(CI_GOALS),echo 'goal $(g)';)
	@$(foreach p,$(PROFILES),echo 'profile $(p)'; $(foreach g,$(PROFILE_GOALS.$(p)),echo 'goal $(g)';))
	@$(foreach p,$(PROFILES),$(if $(PROFILE_HELP.$(p)),,echo 'noprofilehelp $(p)';))
	@$(foreach p,$(PRESETS),echo 'preset $(p)'; $(if $(PRESET_HELP.$(p)),,echo 'nopresethelp $(p)';))
	@$(foreach v,$(filter HELP.% PROFILE_HELP.% PRESET_HELP.%,$(.VARIABLES)),echo 'var $(v)';)
EOM
make -s -f mk/profiles.mk -f mk/help.mk -f mk/ci.mk -f "$tmp/dump.mk" dump >"$tmp/table"

# Every .PHONY name of the build files except the internal ones (patterns,
# profile.<name>, FORCE)
awk '/^\.PHONY:/ { on = 1; sub(/^\.PHONY:/, "") }
	on {
		cont = ($0 ~ /\\$/)
		gsub(/\\/, "")
		for (i = 1; i <= NF; i++)
			if ($i !~ /[$]/ && $i !~ /^profile\./ && $i != "FORCE")
				print $i
		if (!cont) on = 0
	}' Makefile mk/*.mk >"$tmp/phony"
awk '$1 == "goal" { print $2 }' "$tmp/table" >>"$tmp/phony"
sort -u "$tmp/phony" -o "$tmp/goals"
awk '$1 == "help" { print $2 }' "$tmp/table" | sort >"$tmp/helped"

status=0
fail() {
	echo "check-help: $*" >&2
	status=1
}

for g in $(uniq -d "$tmp/helped"); do
	fail "goal $g is listed twice in HELP_GOALS"
done
for g in $(comm -23 "$tmp/goals" "$tmp/helped"); do
	fail "goal $g has no line in mk/help.mk"
done
for g in $(comm -13 "$tmp/goals" "$tmp/helped"); do
	fail "mk/help.mk describes $g, which is not a goal"
done
for g in $(awk '$1 == "nohelp" { print $2 }' "$tmp/table"); do
	fail "goal $g has an empty HELP line"
done
for p in $(awk '$1 == "noprofilehelp" { print $2 }' "$tmp/table"); do
	fail "profile $p has no PROFILE_HELP line"
done
for p in $(awk '$1 == "nopresethelp" { print $2 }' "$tmp/table"); do
	fail "preset $p has no PRESET_HELP line"
done

awk '$1 == "preset" { print $2 }' "$tmp/table" | sort >"$tmp/presets"

# test_defconfig and test_rgb565_defconfig are the tests' own configurations,
# not presets; both must exist
for c in test test_rgb565; do
	[ -f "configs/${c}_defconfig" ] || fail "configs/${c}_defconfig is missing"
done

# the rgb565 configuration is the test one plus the RGB565 line
if [ -f configs/test_defconfig ] && [ -f configs/test_rgb565_defconfig ]; then
	rc=0
	diff configs/test_defconfig configs/test_rgb565_defconfig >"$tmp/diff" || rc=$?
	if [ "$rc" -gt 1 ]; then
		fail "diff of configs/test_defconfig and configs/test_rgb565_defconfig failed"
	else
		grep '^[<>]' "$tmp/diff" |
			grep -v -e '^[<>] #' -e '^> CONFIG_PORT_SW_RGB565=y$' >"$tmp/diff-extra" || true
		if [ -s "$tmp/diff-extra" ]; then
			fail "configs/test_rgb565_defconfig differs from test_defconfig by more than CONFIG_PORT_SW_RGB565"
		fi
	fi
fi

ls configs | sed -n 's/_defconfig$//p' | grep -vx -e test -e test_rgb565 | sort >"$tmp/configs"
for p in $(comm -23 "$tmp/presets" "$tmp/configs"); do
	fail "preset $p has no configs/${p}_defconfig"
done
for p in $(comm -13 "$tmp/presets" "$tmp/configs"); do
	fail "configs/${p}_defconfig is not in PRESETS"
done

# A description whose goal, profile or preset is not listed
awk '$1 == "help" { print "HELP." $2 }
	$1 == "profile" { print "PROFILE_HELP." $2 }
	$1 == "preset" { print "PRESET_HELP." $2 }' "$tmp/table" | sort >"$tmp/known"
awk '$1 == "var" { print $2 }' "$tmp/table" | sort >"$tmp/vars"
for v in $(comm -13 "$tmp/known" "$tmp/vars"); do
	fail "$v describes nothing that is listed"
done

# 'make help' prints each name in its own section
make -s help >"$tmp/help"
section() { # section <heading> <names...>: each name starts a line of it
	heading=$1
	shift
	sed -n "/^$heading/,/^\$/p" "$tmp/help" >"$tmp/section"
	for name in "$@"; do
		grep -q "^  $name " "$tmp/section" ||
			fail "'make help' does not print $name under $heading"
	done
}
# shellcheck disable=SC2046
section Goals $(cat "$tmp/goals")
# shellcheck disable=SC2046
section Profiles $(awk '$1 == "profile" { print $2 }' "$tmp/table")
# shellcheck disable=SC2046
section Presets $(sed 's/$/_defconfig/' "$tmp/presets")

[ "$status" -eq 0 ] && echo "check-help: OK ($(wc -l <"$tmp/goals") goals)"
exit "$status"
