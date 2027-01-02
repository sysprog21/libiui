#!/usr/bin/env bash

# Reject a commit whose staged C, header, or shell comments are not reflowed.
#
# Checks run against a snapshot of the index rather than the working tree, so a
# partially staged file is judged on what is actually being committed. A checker
# that cannot run at all, exit 2 and in practice a missing tool, prints a note
# and lets the commit through: the hook is a convenience, CI is the authority.

set -uo pipefail

# git runs hooks from the top of the working tree.
ci_dir=$(git rev-parse --show-toplevel)/.ci || exit 1

staged=()
while IFS= read -r -d '' file; do
	case "$file" in
	externals/* | tools/* | .build/* | build/*) continue ;;
	*.c | *.h | *.sh) staged+=("$file") ;;
	esac
done < <(git diff --cached --name-only -z --diff-filter=ACMRT)

failed=0
if [ "${#staged[@]}" -gt 0 ]; then
	snapshot=$(mktemp -d) || exit 1
	trap 'rm -rf "$snapshot"' EXIT

	# commentflow reads ColumnLimit from .clang-format, so the snapshot needs
	# the staged copy of it beside the files.
	{
		printf '%s\0' "${staged[@]}"
		git ls-files -z -- .clang-format
	} | git checkout-index --stdin -z -f --prefix="$snapshot/" || exit 1

	status=0
	(cd "$snapshot" && "$ci_dir/check-commentflow.sh" "${staged[@]}") ||
		status=$?
	case "$status" in
	0) ;;
	1) failed=1 ;;
	2) echo "note: commentflow unavailable; CI will check it" >&2 ;;

	# Anything else is the checker dying rather than declining, and a signal
	# is not a verdict on the tree: block instead of waving it on.
	*)
		echo "error: commentflow exited with status $status" >&2
		failed=1
		;;
	esac
fi

exit "$failed"
