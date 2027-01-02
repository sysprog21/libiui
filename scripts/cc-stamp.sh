#!/bin/sh
# Write a compiler stamp when its text changed.
#
# Usage: scripts/cc-stamp.sh <stamp> <cflags> <compiler command> <banner>
#        scripts/cc-stamp.sh --banner <compiler command>
#
# The compiler command is one string, read by the shell as a recipe reads it (a
# quoted flag stays one word). --banner prints the first line of the compiler's
# version banner, with $, # and \ replaced by ? (make reads them in a value);
# make asks for it once per compiler command and gives it to every stamp. The
# stamp holds the command, the path of each word of it, the banner and the
# compile flags (mk/common.mk, build-tree). The file is replaced only when that
# text differs, so its mtime moves with the compiler or the flags and at no
# other time. The text is built in memory and the file written with one rename,
# so that an interrupted run leaves neither a half-written stamp nor a temporary
# file behind. A stamp that replaces another waits for the next second first: a
# make that compares times in whole seconds (3.81 on macOS) would otherwise call
# an object built in the same second as the new stamp current.

set -eu

usage='usage: cc-stamp.sh <stamp> <cflags> <compiler command> <banner> | --banner <compiler command>'

if [ "${1:-}" = --banner ]; then
	eval "set -- ${2:?$usage}"
	"$@" --version 2>&1 | sed 1q | tr -d '\n' | tr '$#\\' '???'
	exit 0
fi

stamp=${1:?$usage}
flags=${2?$usage}
cc=${3:?$usage}
banner=${4?$usage}

new=$(
	printf 'CC=%s\n' "$cc"
	eval "set -- $cc"
	for w in "$@"; do command -v -- "$w" || :; done
	printf '%s\n' "$banner"
	printf 'CFLAGS=%s\n' "$flags"
)
if [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$new" ]; then
	exit 0
fi

mkdir -p "$(dirname "$stamp")"
if [ -f "$stamp" ]; then sleep 1; fi
tmp=$stamp.$$
trap 'rm -f "$tmp"' EXIT
trap 'exit 1' INT TERM HUP
printf '%s\n' "$new" >"$tmp"
mv -f "$tmp" "$stamp"
