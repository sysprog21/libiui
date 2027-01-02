#!/bin/sh
# Fixtures for scripts/find-dead.sh: each case builds a small tree around a copy
# of the scanner and checks what it reports.
#
#   string     a comment opener inside a string literal must not hide the rest
#              of the line from the macro scan
#   continued  a string continued with a backslash holds a comment opener in its
#              second line
#   kconfig    a symbol named only in the help text of another is still unused
#   indented   a property indented deeper than the help keyword, but not as
#              deep as the help text, is a reference
#   sdl2       an unused static of ports/sdl2.c is found (needs pkg-config sdl2)
#
# Usage: scripts/test-find-dead.sh

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cc=${CC:-cc}

tmp=$(mktemp -d "${TMPDIR:-/tmp}/test-find-dead.XXXXXX")
trap 'rm -rf "$tmp"' EXIT INT TERM

failures=0
fail() {
	echo "test-find-dead: FAIL: $*" >&2
	failures=$((failures + 1))
}

# A tree with nothing in it that the scanner would report
fresh() { # fresh <name>
	dir=$tmp/$1
	mkdir -p "$dir/scripts" "$dir/include" "$dir/src" "$dir/ports" "$dir/tests" \
		"$dir/configs" "$dir/mk" "$dir/cfg"
	cp "$root/scripts/find-dead.sh" "$dir/scripts/"
	: >"$dir/include/iui.h"
	: >"$dir/ports/headless.c"
	: >"$dir/Makefile"
	: >"$dir/README.md"
	: >"$dir/CONTRIBUTING.md"
	: >"$dir/cfg/iui_config.h"
	: >"$dir/configs/Kconfig"
	: >"$dir/scripts/dead-allow.txt"
	echo "# a build script" >"$dir/scripts/build.sh"
}

scan() { # scan <dir>: the report of the scanner, on stderr and stdout
	(cd "$1" && CC=$cc sh scripts/find-dead.sh cfg 2>&1 </dev/null || true)
}

# string: the reference to IUI_AFTER_URL follows a "//" inside a string
fresh string
cat >"$dir/src/a.c" <<'EOT'
#define IUI_AFTER_URL 1
const char *url = "http://example.org"; int v = IUI_AFTER_URL;
EOT
scan "$dir" | grep -q '^find-dead: OK$' ||
	fail "string: a // inside a string hid a reference"

# continued: the second line of the string starts with "//"
fresh continued
cat >"$dir/src/a.c" <<'EOT'
#define IUI_AFTER_CONTINUED 1
const char *s = "first \
// second"; int v = IUI_AFTER_CONTINUED;
const char *t = "third \\
n// fourth"; int w = IUI_AFTER_CONTINUED;
EOT
scan "$dir" | grep -q '^find-dead: OK$' ||
	fail "continued: a // in a continued string hid a reference"

# comment: a comment still hides what it holds
fresh comment
cat >"$dir/src/a.c" <<'EOT'
#define IUI_IN_COMMENT 1
int v; /* IUI_IN_COMMENT */ // IUI_IN_COMMENT
EOT
scan "$dir" | grep -q 'macro:IUI_IN_COMMENT' ||
	fail "comment: a reference inside a comment was counted"

# kconfig: FOO is in the help text of BAR and nowhere else
fresh kconfig
cat >"$dir/configs/Kconfig" <<'EOT'
config FOO
	bool "Foo"

config BAR
	bool "Bar"
	help
	  Works with FOO when both are on.

config BAZ
	bool "Baz"
	depends on BAR
EOT
out=$(scan "$dir")
echo "$out" | grep -q 'kconfig:FOO' ||
	fail "kconfig: a name in help text counted as a reference"
echo "$out" | grep -q 'kconfig:BAR' &&
	fail "kconfig: a dependency was not counted as a reference"

# indented: BAR is named by a depends line two columns deeper than help, and the
# help text is four deeper
fresh indented
cat >"$dir/configs/Kconfig" <<'EOT'
config BAR
	bool "Bar"

config QUX
	bool "Qux"
	help
	    Text that does not name the symbol.
	  depends on BAR
EOT
out=$(scan "$dir")
echo "$out" | grep -q 'kconfig:QUX' ||
	fail "indented: the scan did not report the unused symbol"
echo "$out" | grep -q 'kconfig:BAR' &&
	fail "indented: a line between the help and its text was skipped"

# sdl2: an unused static in the SDL2 port
if pkg-config --exists sdl2 2>/dev/null; then
	fresh sdl2
	cat >"$dir/ports/sdl2.c" <<'EOT'
#include <SDL.h>
static int unused_sdl_helper(void) { return SDL_INIT_VIDEO; }
EOT
	scan "$dir" | grep -q 'warn:ports/sdl2.c:unused_sdl_helper' ||
		fail "sdl2: an unused static of ports/sdl2.c was not found"
elif [ -n "${DEAD_REQUIRE_SDL2:-}" ]; then
	fail "sdl2: SDL2 development files not found"
else
	echo "test-find-dead: sdl2 case skipped, SDL2 development files not found"
fi

[ "$failures" -eq 0 ] || exit 1
echo "test-find-dead: OK"
