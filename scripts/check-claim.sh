#!/bin/sh
# Fail if a claim phrase in README.md has no row in docs/claim-status.md.
#
# Each line of scripts/claims.txt is a phrase. When the README contains the
# phrase, a row of docs/claim-status.md must have it as the text of its first
# cell; a mention in another row's proof does not count. A phrase the README no
# longer uses is not checked, so removing an overstated claim needs no table
# edit.
#
# Usage: scripts/check-claim.sh

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
readme="$root/README.md"
status="$root/docs/claim-status.md"
list="$root/scripts/claims.txt"

# Whether a table row of the status file starts with the phrase $1 (any case)
has_row() {
	awk -F'|' -v phrase="$1" 'BEGIN { phrase = tolower(phrase) }
		/^\|/ {
			cell = $2
			gsub(/^[ \t]+|[ \t]+$/, "", cell)
			if (tolower(cell) == phrase) found = 1
		}
		END { exit !found }' "$status"
}

fail=0
while IFS= read -r phrase; do
	[ -n "$phrase" ] || continue
	if grep -qiF -- "$phrase" "$readme" && ! has_row "$phrase"; then
		echo "check-claim: no row in docs/claim-status.md for: $phrase" >&2
		fail=1
	fi
done <"$list"

[ "$fail" -eq 0 ] && echo "check-claim: OK"
exit "$fail"
