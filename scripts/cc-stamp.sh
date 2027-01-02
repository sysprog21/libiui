#!/bin/sh
# Write a compiler stamp when its text changed.
#
# Usage: scripts/cc-stamp.sh <stamp> <cflags> <compiler command>
#
# The compiler command is one string, read by the shell as a recipe reads it (a
# quoted flag stays one word). The stamp holds the command, the path of each
# word of it, the first line of its version banner and the compile flags
# (mk/common.mk, build-tree). The file is replaced only when that text differs,
# so its mtime moves with the compiler or the flags and at no other time. The
# text is built in memory and the file written with one rename, so that an
# interrupted run leaves neither a half-written stamp nor a temporary file
# behind.

set -eu

stamp=${1:?usage: cc-stamp.sh <stamp> <cflags> <compiler command>}
flags=${2?usage: cc-stamp.sh <stamp> <cflags> <compiler command>}
cc=${3:?usage: cc-stamp.sh <stamp> <cflags> <compiler command>}

# shellcheck disable=SC2086
new=$(
	printf 'CC=%s\n' "$cc"
	eval "set -- $cc"
	for w in "$@"; do command -v -- "$w" || :; done
	"$@" --version 2>&1 | sed 1q || :
	printf 'CFLAGS=%s\n' "$flags"
)
if [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$new" ]; then
	exit 0
fi

mkdir -p "$(dirname "$stamp")"
tmp=$stamp.$$
trap 'rm -f "$tmp"' EXIT
trap 'exit 1' INT TERM HUP
printf '%s\n' "$new" >"$tmp"
mv -f "$tmp" "$stamp"
