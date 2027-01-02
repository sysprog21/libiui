#!/bin/sh
# Print the version of the tree for libiui.pc: the newest v<number> tag as
# 'major.minor[-n-g<hash>]', else '0.0.0-g<hash>'; '-dirty' is appended when
# tracked files have changes. Prints nothing and fails outside a git tree.
#
# Usage: scripts/git-version.sh

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

# A source tree unpacked inside another checkout is not that checkout
[ "$(git rev-parse --show-toplevel 2>/dev/null)" = "$(pwd -P)" ] || exit 1

d=$(git describe --tags --match 'v[0-9]*' --always --dirty 2>/dev/null) || exit 1
# Only characters that are safe in a file and a shell word
case $d in
v[0-9]*) v=${d#v} ;;
*) v=0.0.0-g$d ;;
esac
echo "$v" | tr -c '0-9A-Za-z.+~_\n-' _
