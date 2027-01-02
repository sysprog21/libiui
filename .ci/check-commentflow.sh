#!/usr/bin/env bash
# Verify, or with --write impose, commentflow reflow of C, header, and shell
# comment blocks.
#
# Exit codes: 0 clean, 1 the tree needs reflowing, 2 the check could not run
# (missing tool or unreadable tree). scripts/git-pre-commit.sh relies on this:
# only 1 blocks a commit.
#
# With file arguments, only those files are processed; otherwise every tracked
# or addable *.c, *.h and *.sh outside the third-party trees. The exclusions
# match the third-party and generated trees `make indent` leaves alone.

set -uo pipefail

write=0
case "${1:-}" in
--check) shift ;;
--write)
	write=1
	shift
	;;
esac

COMMENTFLOW=${COMMENTFLOW:-commentflow}

files=()
if [ "$#" -gt 0 ]; then
	files=("$@")
else
	if ! git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
		echo "Error: must be run inside a git work tree" >&2
		exit 2
	fi

	# Go through a temporary file so a git failure is seen here rather than
	# swallowed by a process substitution as an empty, apparently clean tree.
	listing=$(mktemp) || exit 2
	trap 'rm -f "$listing"' EXIT
	git ls-files -z --cached --others --exclude-standard \
		-- '*.c' '*.h' '*.sh' >"$listing" || {
		echo "Error: could not enumerate the worktree" >&2
		exit 2
	}
	while IFS= read -r -d '' file; do
		case "$file" in
		externals/* | tools/* | .build/* | build/*) continue ;;
		esac
		[ -f "$file" ] && files+=("$file")
	done <"$listing"
fi

[ "${#files[@]}" -gt 0 ] || exit 0
if ! command -v "$COMMENTFLOW" >/dev/null 2>&1; then
	echo "Error: $COMMENTFLOW not found" >&2
	echo "Install it from https://github.com/sysprog21/commentflow" >&2
	exit 2
fi

if [ "$write" -eq 1 ]; then
	"$COMMENTFLOW" -- "${files[@]}"
	exit $?
fi

status=0
"$COMMENTFLOW" --check -- "${files[@]}" || status=$?
if [ "$status" -eq 1 ]; then
	echo "Run 'make indent' to reflow comments." >&2
fi
exit "$status"
