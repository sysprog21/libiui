#!/bin/sh
# Fixtures for scripts/install-git-hooks.sh: each case runs a copy of it in a
# scratch repository.
#
#   install    a hook is linked and uninstall removes it
#   foreign    a link to another repository's scripts/git-pre-commit.sh, live or
#              dangling, is neither repointed nor removed
#   moved      a link of ours left dangling by a moved checkout is repointed
#   legacy     a live link made before the install was recorded is ours when it
#              resolves to a copy of the script
#
# Usage: scripts/test-install-git-hooks.sh

set -eu

unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)

tmp=$(mktemp -d "${TMPDIR:-/tmp}/test-install-hooks.XXXXXX")
# git reports the physical path, and macOS keeps TMPDIR behind a symlink
tmp=$(cd "$tmp" && pwd -P)
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

failures=0
fail() {
	echo "test-install-git-hooks: $*" >&2
	failures=$((failures + 1))
}

# repo <dir>: a repository holding copies of the two scripts
repo() {
	mkdir -p "$1/scripts"
	cp "$root/scripts/install-git-hooks.sh" "$root/scripts/git-pre-commit.sh" \
		"$1/scripts/"
	git -C "$1" init -q
}

run() { (cd "$repo_dir" && bash scripts/install-git-hooks.sh "$@" 2>&1); }

repo_dir=$tmp/mine
repo "$repo_dir"
hook=$repo_dir/.git/hooks/pre-commit
other=$tmp/other/scripts/git-pre-commit.sh

out=$(run) || fail "install failed: $out"
[ "$(readlink "$hook")" = "$repo_dir/scripts/git-pre-commit.sh" ] ||
	fail "install did not link the hook"
out=$(run --uninstall) || fail "uninstall failed: $out"
[ ! -e "$hook" ] && [ ! -L "$hook" ] || fail "uninstall left the hook"

# A link to another repository's hook, dangling and then live
for state in dangling live; do
	rm -rf "$tmp/other"
	if [ $state = live ]; then
		mkdir -p "$tmp/other/scripts"
		printf '#!/bin/sh\nexit 0\n' >"$other"
		chmod +x "$other"
	fi
	ln -sfn "$other" "$hook"
	run --uninstall >/dev/null || fail "foreign $state: uninstall failed"
	[ "$(readlink "$hook")" = "$other" ] ||
		fail "foreign $state: uninstall removed another repository's hook"
	run >/dev/null || true
	[ "$(readlink "$hook")" = "$other" ] ||
		fail "foreign $state: install repointed another repository's hook"
	rm -f "$hook"
done

# Our own link, left dangling by a moved checkout
out=$(run) || fail "reinstall failed: $out"
rm -f "$hook"
ln -sfn "$tmp/moved-away/scripts/git-pre-commit.sh" "$hook"
printf '%s\n' "$tmp/moved-away/scripts/git-pre-commit.sh" \
	>"$repo_dir/.git/hooks/.pre-commit.installed"
run >/dev/null || fail "moved: install failed"
[ "$(readlink "$hook")" = "$repo_dir/scripts/git-pre-commit.sh" ] ||
	fail "moved: the dangling link of ours was not repointed"
run --uninstall >/dev/null
[ ! -L "$hook" ] || fail "moved: uninstall left the repointed link"

# A live link without a record, to a copy of this script
mkdir -p "$tmp/copy/scripts"
cp "$root/scripts/git-pre-commit.sh" "$tmp/copy/scripts/"
ln -sfn "$tmp/copy/scripts/git-pre-commit.sh" "$hook"
run --uninstall >/dev/null
[ ! -L "$hook" ] || fail "legacy: a link to a copy of the script was kept"

if [ "$failures" -ne 0 ]; then
	exit 1
fi
echo "test-install-git-hooks: OK"
