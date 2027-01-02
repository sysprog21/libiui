#!/bin/sh
# Dead-code scanner.
#
# Reports:
#   warn:<file>:<name>  unused static function, macro or variable, from a
#                       -Wunused-function -Wunused-macros -Wunused-variable
#                       build of src/, tests/, examples/ and the headless port (and
#                       with emcc, the WebAssembly port and its replay adapter)
#   macro:<name>        IUI_* macro that nothing references outside its own
#                       #define/#ifndef/#undef line
#   kconfig:<name>      Kconfig symbol with no CONFIG_<name> user and no other
#                       Kconfig symbol that mentions it
#   make:<name>         make variable that nothing reads
#   func:<name>         function declared in include/iui.h with no caller in
#                       tests/, ports/ or examples/
#
# Every finding must be deleted or listed in scripts/dead-allow.txt as
#   <key> <one-line reason>
# Stale allow-list entries fail the scan as well.
#
# Usage: scripts/find-dead.sh [config-dir]
#   config-dir holds the generated iui_config.h (default: .build/test, made by
#   'make check-dead').
#
# Environment: CC selects the compiler (default cc). DEAD_REQUIRE_WASM=1 makes a
# missing emcc a failure (the WebAssembly job sets it); without it the
# WebAssembly port is scanned only when emcc is installed.

set -eu
export LC_ALL=C

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

cfgdir=${1:-.build/test}
allow=scripts/dead-allow.txt
[ -f "$cfgdir/iui_config.h" ] || {
	echo "find-dead: $cfgdir/iui_config.h missing; run 'make check-dead'" >&2
	exit 2
}

if [ -n "${DEAD_REQUIRE_WASM:-}" ] && ! command -v emcc >/dev/null 2>&1; then
	echo "find-dead: emcc not found, and DEAD_REQUIRE_WASM asks to scan ports/wasm.c" >&2
	exit 2
fi

tmp=$(mktemp -d "${TMPDIR:-/tmp}/find-dead.XXXXXX")
trap 'rm -rf "$tmp"' EXIT INT TERM

# Strip C comments, keeping line structure.
strip_comments() {
	awk '
    {
        out = ""; s = $0
        while (s != "") {
            if (inc) {
                i = index(s, "*/")
                if (!i) { s = ""; break }
                s = substr(s, i + 2); inc = 0
            } else {
                i = index(s, "/*"); j = index(s, "//")
                if (j && (!i || j < i)) { out = out substr(s, 1, j - 1); s = ""; break }
                if (!i) { out = out s; s = ""; break }
                out = out substr(s, 1, i - 1) " "
                s = substr(s, i + 2); inc = 1
            }
        }
        print out
    }' "$@"
}

existing() {
	for d in "$@"; do [ -e "$d" ] && echo "$d"; done
	return 0
}

# Sorted source lists (generated .inc files are untracked, so they are left out
# to keep the result identical on a clean checkout).
# shellcheck disable=SC2046
c_files=$(find include src ports tests $(existing examples) \
	\( -name '*.c' -o -name '*.h' -o -name '*.inc' \) ! -name '*-gen.inc' | sort)
other_files=$(find scripts mk assets configs -type f \
	! -name dead-allow.txt ! -name find-dead.sh ! -name Kconfig ! -name '*defconfig' 2>/dev/null |
	sort)
other_files="$other_files Makefile"

# shellcheck disable=SC2086
strip_comments $c_files >"$tmp/code"
# shellcheck disable=SC2086
cat $other_files >"$tmp/other"

: >"$tmp/found"

# unused statics from the compiler
cc=${CC:-cc}
jobs=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)
# shellcheck disable=SC2016
# diff-pixman.c needs pixman's headers, which CI does not install
find src tests examples ports/headless.c -name '*.c' ! -name replay-wasm.c ! -name diff-pixman.c | sort |
	xargs -P "$jobs" -I{} sh -c '
    if ! out=$("$1" -std=c99 -c -o /dev/null -Wunused-function \
        -Wunused-macros -Wunused-variable -DIUI_MD3_RUNTIME_VALIDATION \
        -I"$2" -Iinclude -Isrc -Itests -Iexamples -Iexamples/engine -Iports -Iexternals "$3" 2>&1); then
        echo "$3:0:0: error: compile failed"
        printf "%s\n" "$out" | grep -E "error" >&2
    fi
    printf "%s\n" "$out" | grep -E "warning: .*(unused|not used)" || true' \
		_ "$cc" "$cfgdir" {} >"$tmp/warn"

# The WebAssembly port and its replay adapter need Emscripten's headers: the
# same scan with emcc when it is installed (the WebAssembly CI job requires it)
if command -v emcc >/dev/null 2>&1; then
	for f in ports/wasm.c tests/replay-wasm.c; do
		if ! out=$(emcc -std=gnu99 -c -o /dev/null -Wunused-function \
			-Wunused-macros -Wunused-variable -DREPLAY_WASM -I"$cfgdir" -Iinclude \
			-Isrc -Itests -Iports "$f" 2>&1); then
			echo "$f:0:0: error: compile failed" >>"$tmp/warn"
			printf "%s\n" "$out" | grep -E "error" >&2
		fi
		printf "%s\n" "$out" | grep -E "warning: .*(unused|not used)" >>"$tmp/warn" || true
	done
fi
if grep -q ': error: compile failed' "$tmp/warn"; then
	grep ': error: compile failed' "$tmp/warn" | head -n 5 | sed 's/:0:0:.*//; s/^/find-dead: cannot compile /' >&2
	exit 2
fi

# GCC names the symbol; clang's unused-macro warning does not, so read the name
# from the #define on the reported line.
while IFS= read -r w; do
	file=${w%%:*}
	rest=${w#*:}
	line=${rest%%:*}
	name=$(printf '%s\n' "$w" | sed -nE "s/^[^:]*:[0-9]+:[0-9]+: warning: .*[\"']([A-Za-z_][A-Za-z0-9_]*)[\"'].*/\1/p")
	[ -n "$name" ] || name=$(sed -n "${line}p" "$file" |
		sed -nE 's/^[[:space:]]*#[[:space:]]*define[[:space:]]+([A-Za-z_][A-Za-z0-9_]*).*/\1/p')
	echo "warn:$file:${name:-line$line}"
done <"$tmp/warn" >>"$tmp/found"

# macros
# References: every IUI_* token outside the '#define|#ifndef|#undef NAME' head.
sed -E 's/^[[:space:]]*#[[:space:]]*(define|ifndef|undef)[[:space:]]+IUI_[A-Za-z0-9_]*//' \
	"$tmp/code" "$tmp/other" |
	grep -aoE 'IUI_[A-Za-z0-9_]+' | sort -u >"$tmp/macro-refs"
sed -nE 's/^[[:space:]]*#[[:space:]]*define[[:space:]]+(IUI_[A-Za-z0-9_]*).*/\1/p' \
	"$tmp/code" | sort -u >"$tmp/macro-defs"
# Include guards (the first #ifndef of a header) are defined and never used.
for f in $(echo "$c_files" | grep '\.h$'); do
	sed -nE 's/^[[:space:]]*#[[:space:]]*ifndef[[:space:]]+(IUI_[A-Za-z0-9_]*).*/\1/p' "$f" | head -n 1
done | sort -u >"$tmp/guards"
comm -23 "$tmp/macro-defs" "$tmp/macro-refs" | comm -23 - "$tmp/guards" |
	sed 's/^/macro:/' >>"$tmp/found"

# Kconfig symbols
sed -nE 's/^(menu)?config[[:space:]]+([A-Za-z0-9_]+).*/\2/p' configs/Kconfig |
	sort -u >"$tmp/kc-defs"
# Users: CONFIG_<name> outside Kconfig/defconfigs, or the bare name on any
# Kconfig line that does not define it.
{
	grep -aoE 'CONFIG_[A-Za-z0-9_]+' "$tmp/code" "$tmp/other" |
		sed 's/^[^:]*://; s/^CONFIG_//'
	grep -vE '^[[:space:]]*(menu)?config[[:space:]]' configs/Kconfig |
		grep -oE '[A-Z][A-Z0-9_]+'
} | sort -u >"$tmp/kc-refs"
comm -23 "$tmp/kc-defs" "$tmp/kc-refs" | sed 's/^/kconfig:/' >>"$tmp/found"

# public functions Declarations start in column 0 with a type; typedefs and
# directives do not.
strip_comments include/iui.h |
	sed -nE '/^(typedef|#)/d; s/^[A-Za-z_][^(]*[ *](iui_[a-z0-9_]+)\(.*/\1/p' |
	sort -u >"$tmp/fn-defs"
# shellcheck disable=SC2046
strip_comments $(find ports tests $(existing examples) \
	\( -name '*.c' -o -name '*.h' -o -name '*.inc' \) ! -name '*-gen.inc' | sort) |
	grep -oE '(^|[^A-Za-z0-9_])iui_[a-z0-9_]+' | sed 's/^[^i]*//' |
	sort -u >"$tmp/fn-refs"
comm -23 "$tmp/fn-defs" "$tmp/fn-refs" | sed 's/^/func:/' >>"$tmp/found"

# make variables Defined in Makefile or mk/*.mk (assignment or define) but named
# nowhere else in the build files, scripts or CI.
mkfiles="Makefile $(find mk -name '*.mk' | sort | tr '\n' ' ')"
# shellcheck disable=SC2086
cat $mkfiles >"$tmp/mk-all"
sed -nE 's/^[[:space:]]*(override[[:space:]]+|export[[:space:]]+)*([A-Za-z_][A-Za-z0-9_.-]*)[[:space:]]*[:+?!]*=.*/\2/p;
    s/^[[:space:]]*define[[:space:]]+([A-Za-z_][A-Za-z0-9_.-]*).*/\1/p' \
	"$tmp/mk-all" | sort -u >"$tmp/mk-defs"
# Text in which a name counts as used: everything but the left-hand sides.
# shellcheck disable=SC2086
{
	sed -E 's/^[[:space:]]*(override[[:space:]]+|export[[:space:]]+)*[A-Za-z_][A-Za-z0-9_.-]*[[:space:]]*[:+?!]*=//;
	    s/^[[:space:]]*define[[:space:]]+[A-Za-z_][A-Za-z0-9_.-]*//' "$tmp/mk-all"
	cat $(find scripts .ci .github -type f ! -name dead-allow.txt ! -name find-dead.sh 2>/dev/null)
	cat README.md CONTRIBUTING.md
} >"$tmp/mk-uses"
while IFS= read -r v; do
	case $v in CONFIG_*) continue ;; esac
	# Used by name, or one of a family read as PREFIX.$(key)
	esc=$(printf '%s' "$v" | sed 's/[.]/[.]/g')
	grep -qE "(^|[^A-Za-z0-9_.-])$esc([^A-Za-z0-9_-]|\$)" "$tmp/mk-uses" && continue
	case $v in
	*.*)
		fam=$(printf '%s' "${v%%.*}" | sed 's/[.]/[.]/g')
		grep -qE "(^|[^A-Za-z0-9_.-])$fam[.][\$][({]" "$tmp/mk-uses" && continue
		;;
	esac
	echo "make:$v"
done <"$tmp/mk-defs" >>"$tmp/found"

sort -u "$tmp/found" -o "$tmp/found"

# allow-list
status=0
: >"$tmp/allowed"
if [ -f "$allow" ]; then
	while IFS= read -r line || [ -n "$line" ]; do
		case $line in '' | '#'*) continue ;; esac
		key=${line%%[[:space:]]*}
		reason=${line#"$key"}
		reason=$(printf '%s' "$reason" | tr -d '[:space:]')
		if [ -z "$reason" ]; then
			echo "find-dead: $allow: '$key' has no reason" >&2
			status=1
		fi
		echo "$key" >>"$tmp/allowed"
	done <"$allow"
	sort -u "$tmp/allowed" -o "$tmp/allowed"
fi

new=$(comm -23 "$tmp/found" "$tmp/allowed")
stale=$(comm -13 "$tmp/found" "$tmp/allowed")

if [ -n "$new" ]; then
	echo "find-dead: unused, not in $allow:" >&2
	echo "$new" | sed 's/^/  /' >&2
	status=1
fi
if [ -n "$stale" ]; then
	echo "find-dead: stale entries in $allow:" >&2
	echo "$stale" | sed 's/^/  /' >&2
	status=1
fi
[ "$status" -eq 0 ] && echo "find-dead: OK"
exit "$status"
