#!/bin/sh
# Fixtures for scripts/check-claim.sh: a copy of it runs in a scratch tree.
#
#   row        a phrase that is the first cell of a row passes, in any case
#   proof      a phrase that only another row's proof mentions fails
#   absent     a phrase the README does not use is not checked
#
# Usage: scripts/test-check-claim.sh

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)

tmp=$(mktemp -d "${TMPDIR:-/tmp}/test-check-claim.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

mkdir -p "$tmp/scripts" "$tmp/docs"
cp "$root/scripts/check-claim.sh" "$tmp/scripts/"
printf 'Runs on WebAssembly and in 32 MiB.\n' >"$tmp/README.md"
printf 'WebAssembly\n32 MiB\nCarousel\n' >"$tmp/scripts/claims.txt"

failures=0
expect() { # <0|1> <what>
	if sh "$tmp/scripts/check-claim.sh" >/dev/null 2>&1; then got=0; else got=1; fi
	[ "$got" -eq "$1" ] || {
		echo "test-check-claim: $2" >&2
		failures=$((failures + 1))
	}
}

cat >"$tmp/docs/claim-status.md" <<'EOM'
| Claim phrase | Proof |
|--------------|-------|
| webassembly | `tests/a` |
| 32 MiB | `tests/b` |
EOM
expect 0 "a row whose first cell is the phrase was refused"

cat >"$tmp/docs/claim-status.md" <<'EOM'
| Claim phrase | Proof |
|--------------|-------|
| 32 MiB | built for WebAssembly too |
EOM
expect 1 "a mention in another row's proof was accepted"

printf 'WebAssembly and 32 MiB, no more\n' >"$tmp/docs/claim-status.md"
expect 1 "text outside a table was accepted"

[ "$failures" -eq 0 ] || exit 1
echo "test-check-claim: OK"
