#!/bin/sh
# Regenerate tests/md3-dynamic-ref.inc from the reference implementation.
#
# Usage: scripts/gen-dynamic-ref.sh <material-color-utilities-checkout>
#
# The checkout must be at the commit pinned in docs/dynamic-color.md (git clone
# https://github.com/material-foundation/material-color-utilities; git -C <dir>
# checkout <commit>). Needs node and a TypeScript compiler (tsc); the
# reference's own npm dependencies are test-only and are not needed. The
# reference is compiled into a scratch directory.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
pin=8423f34a2301508615a2e010e9f05c20bcc8d769
src=${1:?usage: gen-dynamic-ref.sh <material-color-utilities-checkout>}

head=$(git -C "$src" rev-parse HEAD)
[ "$head" = "$pin" ] || {
	echo "gen-dynamic-ref: $src is at $head, not the pinned $pin" >&2
	exit 1
}

tmp=$(mktemp -d "${TMPDIR:-/tmp}/dynamic-ref.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

# Type errors from the missing test-runner types do not stop the emit
tsc -p "$src/typescript" --outDir "$tmp/ref" --module es2020 \
	--moduleResolution node --declaration false --sourceMap false \
	--inlineSources false --importHelpers false --noEmitOnError false \
	>"$tmp/tsc.log" || true
[ -f "$tmp/ref/hct/hct.js" ] || {
	cat "$tmp/tsc.log" >&2
	echo "gen-dynamic-ref: tsc produced no output" >&2
	exit 1
}
printf '{"type":"module"}\n' >"$tmp/ref/package.json"
node "$root/scripts/gen-dynamic-ref.mjs" "$tmp/ref" >"$tmp/out.inc"
mv "$tmp/out.inc" "$root/tests/md3-dynamic-ref.inc"
echo "gen-dynamic-ref: wrote tests/md3-dynamic-ref.inc"
