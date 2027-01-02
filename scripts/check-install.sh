#!/bin/sh
# Install the library into a scratch prefix, then build and run a small program
# against it through pkg-config.
#
# Usage: scripts/check-install.sh [make-args...] Needs a .config (run 'make
# defconfig' first); leaves the source tree alone.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/install.XXXXXX")
trap 'rm -rf "$tmp"' EXIT INT TERM

make O="$tmp/build" DESTDIR="$tmp/stage" PREFIX=/opt/iui "$@" install >/dev/null

# pkg-config finds the staged files; PKG_CONFIG_SYSROOT_DIR maps the recorded
# /opt/iui prefix to the stage.
cat >"$tmp/main.c" <<'EOC'
#include <iui.h>
#include <stdio.h>

int main(void)
{
    printf("%zu\n", iui_min_memory_size());
    return iui_min_memory_size() > 0 ? 0 : 1;
}
EOC

export PKG_CONFIG_PATH="$tmp/stage/opt/iui/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$tmp/stage"
# shellcheck disable=SC2046
cc -std=c99 -o "$tmp/main" "$tmp/main.c" $(pkg-config --cflags --libs --static libiui)
"$tmp/main" >/dev/null
echo "check-install: OK"
