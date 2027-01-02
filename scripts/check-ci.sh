#!/bin/sh
# Check the CI workflow and the scripts it runs.
#
# - .ci/detect-changes.sh writes true only for ANY_CHANGED=true, and false for
#   false, an empty value and anything else
# - the workflow holds no change-detection shell of its own and every .ci
#   script it names exists and is executable
# - every ci-* goal of mk/ci.mk is run by a job of the workflow, and the browser
#   job requires the browser (BROWSER_REQUIRE=1) and the installed Playwright
#   program, which the installer runs directly
# - every checkout drops the token from .git/config (persist-credentials: false)
# - .ci/wait-pages.sh waits for the build of the commit: an empty run list and a
#   failed query are polled again, a workflow-built Pages site is not waited for
# - actionlint finds nothing in the workflow (skipped with a message when it is
#   not installed)
#
# Usage: sh scripts/check-ci.sh

set -eu

# Run from a make recipe, the flags of the caller would reach the inner make
unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/check-ci.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

status=0
fail() {
	echo "check-ci: $*" >&2
	status=1
}

workflow=.github/workflows/main.yml

# expect <ANY_CHANGED value> <output>
expect() {
	: >"$tmp/out"
	if ! ANY_CHANGED=$1 GITHUB_OUTPUT=$tmp/out .ci/detect-changes.sh; then
		fail "detect-changes.sh failed for '$1'"
		return
	fi
	[ "$(cat "$tmp/out")" = "has_code_related_changes=$2" ] ||
		fail "detect-changes.sh says '$(cat "$tmp/out")' for '$1', want $2"
}
expect true true
expect false false
expect '' false
expect 'yes; rm' false
: >"$tmp/out"
env -u ANY_CHANGED GITHUB_OUTPUT="$tmp/out" .ci/detect-changes.sh ||
	fail "detect-changes.sh failed without ANY_CHANGED"
[ "$(cat "$tmp/out")" = "has_code_related_changes=false" ] ||
	fail "detect-changes.sh says '$(cat "$tmp/out")' without ANY_CHANGED, want false"

[ -f "$workflow" ] || {
	echo "check-ci: $workflow not found" >&2
	exit 1
}
grep -q 'ANY_CHANGED: \${{ steps\.changed-files\.outputs\.any_changed }}' "$workflow" ||
	fail "$workflow does not pass the changed-files output as ANY_CHANGED"

if grep -q 'has_code_related_changes=' "$workflow"; then
	fail "$workflow sets has_code_related_changes itself; use .ci/detect-changes.sh"
fi

for s in $(grep -o '\.ci/[A-Za-z0-9_/.-]*\.sh' "$workflow" | sort -u); do
	[ -x "$s" ] || fail "$workflow runs $s, which is missing or not executable"
done

# Actions outside the actions/ organisation run with a commit hash, not a tag a
# maintainer (or an attacker) can move
grep -E '^[[:space:]-]*uses:' "$workflow" | grep -v 'uses: actions/' |
	grep -Ev '@[0-9a-f]{40}( |$)' >"$tmp/unpinned" || true
[ ! -s "$tmp/unpinned" ] ||
	fail "$workflow uses an action that is not pinned to a commit: $(tr -s ' \t' ' ' <"$tmp/unpinned")"

# No checkout leaves the token in .git/config for the steps that follow
awk '/uses: actions\/checkout@/ { on = 1; n = 0; next }
	on { n++ }
	on && /persist-credentials: false/ { on = 0 }
	on && n > 3 { print "checkout without persist-credentials: false"; on = 0 }' \
	"$workflow" >"$tmp/creds"
[ ! -s "$tmp/creds" ] ||
	fail "$workflow has a checkout that keeps the token: $(tr '\n' ' ' <"$tmp/creds")"

# wait_pages <exit status wanted> <Pages build type> <run-list answers...>: run
# the script against a gh that answers the Pages query with the type and each
# run-list query with the next answer ('fail' is a failed query; the last answer
# repeats)
mkdir "$tmp/bin"
cat >"$tmp/bin/gh" <<'EOM'
#!/bin/sh
if [ "$1" = api ]; then
	[ "$FAKE_PAGES" != fail ] || exit 1
	echo "$FAKE_PAGES"
	exit 0
fi
n=$(cat "$FAKE_DIR/n" 2>/dev/null || echo 0)
n=$((n + 1))
echo "$n" >"$FAKE_DIR/n"
a=$(sed -n "${n}p" "$FAKE_DIR/answers")
[ -n "$a" ] || a=$(tail -n 1 "$FAKE_DIR/answers")
[ "$a" != fail ] || exit 1
echo "$a"
EOM
chmod +x "$tmp/bin/gh"
wait_pages() {
	want=$1
	pages=$2
	shift 2
	: >"$tmp/answers"
	for a in "$@"; do echo "$a" >>"$tmp/answers"; done
	rm -f "$tmp/n"
	if PATH="$tmp/bin:$PATH" FAKE_PAGES=$pages FAKE_DIR=$tmp POLL_SECONDS=0 \
		REPOSITORY=o/r COMMIT=c .ci/wait-pages.sh >"$tmp/wp.log" 2>&1; then
		got=0
	else
		got=1
	fi
	[ "$got" = "$want" ] ||
		fail "wait-pages.sh exits $got for pages=$pages answers='$*', want $want"
}
wait_pages 0 workflow fail
wait_pages 0 legacy "1 0"
wait_pages 0 legacy "0 0" "0 0" "1 1" "1 0"
wait_pages 0 legacy fail fail "1 0"
wait_pages 1 legacy "0 0"
wait_pages 1 legacy fail
wait_pages 1 legacy "1 1"
wait_pages 1 fail "1 0"

cat >"$tmp/dump.mk" <<'EOM'
dump:
	@$(foreach g,$(CI_GOALS),echo '$(g)';)
EOM
goals=$(make -s -f mk/profiles.mk -f mk/ci.mk -f "$tmp/dump.mk" dump)
[ -n "$goals" ] || fail "mk/ci.mk lists no CI goals"
for g in $goals; do
	grep -Eq "^[[:space:]]*run: make $g( |\$)" "$workflow" ||
		fail "no job of $workflow runs 'make $g'"
done
grep -q '^[[:space:]]*sh scripts/ci-run.sh.* check-wasm-browser BROWSER_REQUIRE=1' mk/ci.mk ||
	fail "ci-wasm-browser does not pass BROWSER_REQUIRE=1"

# The browser tools run from the installed program: npx --prefix does not
# promise to use the copy installed under that prefix
pw=.build/browser-tools/node_modules/.bin/playwright
grep -q "^[[:space:]]*$pw install --with-deps chromium" .ci/install-deps.sh ||
	fail ".ci/install-deps.sh does not run $pw"
if grep -rnE 'npx .*playwright' .ci .github mk scripts docs tests -I 2>/dev/null |
	grep -v 'scripts/check-ci.sh' >"$tmp/npx"; then
	fail "Playwright runs through npx: $(cat "$tmp/npx")"
fi
grep -Eq "^[[:space:]]+sh scripts/ci-run.sh emcc wasm-browser test -x $pw\$" mk/ci.mk ||
	fail "ci-wasm-browser does not require $pw"

# ci-wasm runs the scenes once, in the parity comparison
grep -q 'check-wasm WASM_SCENES=0' mk/ci.mk ||
	fail "ci-wasm runs the replay scenes in check-wasm as well as in check-parity"
grep -q 'check-dead DEAD_REQUIRE_WASM=1' mk/ci.mk ||
	fail "ci-wasm does not scan the WebAssembly files for dead code"

# ci-test is the job with SDL2: its dead-code scan must not skip the SDL2 port
awk '/^ci-test:/ { on = 1; next } on && /^[^[:space:]]/ { exit } on' mk/ci.mk |
	grep -Eq 'check .*DEAD_REQUIRE_SDL2=1' ||
	fail "ci-test does not require the SDL2 dead-code scan"

if command -v actionlint >/dev/null 2>&1; then
	actionlint "$workflow" || fail "actionlint reports problems"
else
	echo "check-ci: actionlint not found: skipping the workflow lint"
fi

[ "$status" -eq 0 ] && echo "check-ci: OK"
exit "$status"
