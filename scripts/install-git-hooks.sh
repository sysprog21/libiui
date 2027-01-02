#!/usr/bin/env bash

# Link this repository's pre-commit hook without replacing a hook already there.

set -uo pipefail

uninstall=0
if [ "${1:-}" = --uninstall ] && [ "$#" -eq 1 ]; then
	uninstall=1
elif [ "$#" -gt 0 ]; then
	echo "usage: $0 [--uninstall]" >&2
	exit 2
fi

# .git/hooks is shared by every linked worktree, so the link has to name the
# main one; pointing it at a linked worktree leaves it dangling once that is
# removed.
root=$(git worktree list --porcelain | sed -n '1s/^worktree //p')
hooks=$(git rev-parse --path-format=absolute --git-path hooks) || exit 1
mkdir -p "$hooks" || exit 1

source=$root/scripts/git-pre-commit.sh
target=$hooks/pre-commit

# .git/hooks being shared has a second consequence: the main worktree may be on
# a branch that does not carry this script, and git runs a dangling hook by
# quietly running nothing. Refuse rather than install a link to a file that is
# not there, so that the hook is never silently absent.
if [ "$uninstall" -eq 0 ] && [ ! -x "$source" ]; then
	if [ -e "$source" ]; then
		echo "Error: $source is not executable" >&2
		echo "git ignores a hook it cannot run, and says nothing about it." >&2
	else
		echo "Error: $source does not exist" >&2
		echo "The main worktree is on a branch without it; check that branch" \
			"out there, or commit this one into it, first." >&2
	fi
	exit 2
fi

# The link is this script's own when it points where the last install pointed,
# which is recorded beside it. A name that merely ends in
# /scripts/git-pre-commit.sh proves nothing: another repository's hook looks the
# same. Recording the target keeps the answer right after the checkout has been
# moved or renamed, which is when the link dangles and needs attention. A link
# from before the record is ours if it resolves to a copy of this very script.
record=$hooks/.pre-commit.installed
ours() {
	local link
	link=$(readlink "$target") || return 1
	if [ -f "$record" ]; then
		[ "$link" = "$(cat "$record")" ]
	else
		[ -e "$target" ] && cmp -s "$target" "$source"
	fi
}

link_hook() { # <message>
	ln -sfn "$source" "$target" && printf '%s\n' "$source" >"$record" &&
		echo "$1"
}

if [ "$uninstall" -eq 1 ]; then
	if [ ! -L "$target" ]; then
		echo "No pre-commit symlink to remove"
	elif ours; then
		rm -f "$target" "$record" && echo "Removed pre-commit"
	else
		echo "Left $target (not ours)"
	fi
elif [ -L "$target" ] && [ ! -e "$target" ] && ours; then

	# A moved or renamed checkout leaves our own link dangling. Keeping it would
	# disable the hook for good, so repoint it.
	link_hook "Repointed pre-commit"
elif [ -e "$target" ] || [ -L "$target" ]; then
	echo "Kept existing $target"

	# Git runs a hook only if it is executable, and says nothing otherwise, so a
	# kept hook that cannot run leaves the gate off while this reports success.
	if [ ! -x "$target" ]; then
		echo "Error: $target is not an executable file, so git will not run it" >&2
		exit 2
	fi
else
	link_hook "Installed pre-commit"
fi
