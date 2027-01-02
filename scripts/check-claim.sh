#!/bin/sh
# Fail if a claim phrase in README.md has no row in docs/claim-status.md.
#
# Each line of scripts/claims.txt is a phrase. When the README contains the
# phrase, docs/claim-status.md must mention it too. A phrase the README no
# longer uses is not checked, so removing an overstated claim needs no
# table edit.
#
# Usage: scripts/check-claim.sh

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
readme="$root/README.md"
status="$root/docs/claim-status.md"
list="$root/scripts/claims.txt"

fail=0
while IFS= read -r phrase; do
    [ -n "$phrase" ] || continue
    if grep -qiF -- "$phrase" "$readme" && ! grep -qiF -- "$phrase" "$status"; then
        echo "check-claim: no row in docs/claim-status.md for: $phrase" >&2
        fail=1
    fi
done < "$list"

[ "$fail" -eq 0 ] && echo "check-claim: OK"
exit "$fail"
