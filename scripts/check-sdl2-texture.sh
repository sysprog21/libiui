#!/bin/sh
# Fail the first texture the SDL2 port makes, under SDL's dummy video driver,
# and check that the next frame makes one and presents
# (tests/test-sdl2-texture.c).
#
# Usage: scripts/check-sdl2-texture.sh <build-dir> [cc] [cflags]
#   build-dir holds libiui.a and iui_config.h of the test configuration.
#
# Skipped with a message when the SDL2 development files are missing, unless
# SDL2_REQUIRE is set. The dummy video driver is part of SDL: a window that
# cannot be opened fails the test.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

build=${1:?usage: check-sdl2-texture.sh <build-dir> [cc] [cflags]}
cc=${2:-cc}
cflags=${3:-}

# The flags come from sdl2-config or pkg-config, as in scripts/check-parity.py
if command -v sdl2-config >/dev/null 2>&1; then
	sdl_cflags=$(sdl2-config --cflags) || sdl_cflags=
	sdl_libs=$(sdl2-config --libs) || sdl_libs=
elif pkg-config --exists sdl2 2>/dev/null; then
	sdl_cflags=$(pkg-config --cflags sdl2)
	sdl_libs=$(pkg-config --libs sdl2)
else
	sdl_libs=
fi
if [ -z "$sdl_libs" ]; then
	if [ -n "${SDL2_REQUIRE:-}" ]; then
		echo "check-sdl2-texture: SDL2 development files not found" >&2
		exit 1
	fi
	echo "check-sdl2-texture: skipped, SDL2 development files not found"
	exit 0
fi

tmp=$(mktemp -d "${TMPDIR:-/tmp}/sdl2-texture.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

# The library holds the headless port; the SDL2 port replaces it
mkdir "$tmp/objects"
lib=$(CDPATH="" cd -- "$build" && pwd)/libiui.a
(cd "$tmp/objects" && ar x "$lib" && rm -f headless.o)

# shellcheck disable=SC2086
$cc $cflags $sdl_cflags -Iinclude -I"$build" -Isrc -Iports -Itests \
	tests/test-sdl2-texture.c "$tmp"/objects/*.o $sdl_libs -lm -o "$tmp/test"

"$tmp/test"
