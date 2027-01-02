#!/bin/sh
# Check the engine host built in <dir> (make check-host).
#
#   1. the link needs the C and math libraries and nothing else: the shared
#      libraries are on an allow list, and no symbol is one of a window system
#      or a graphics API
#   2. the host runs its script to the end with an allocator that aborts, and
#      every edit and action it checks holds
#   3. the command stream it wrote, drawn with the shared rasterizer, equals
#      the direct render of the same script, frame by frame
#   4. the comparison does fail on a stream that is wrong
#   5. the allocation trap aborts on each allocating entry point it replaces,
#      and a probe that calls the same entry point without it runs to the end
#
# Usage: scripts/check-host.sh <build-dir>

set -eu

dir=${1:?usage: check-host.sh <build-dir>}
host=$dir/engine-host
compare=$dir/host-compare
stream=$dir/host-stream.txt
bad=$dir/host-stream-bad.txt
plain=$dir/trap-probe-plain
trapped=$dir/trap-probe-trapped
trap 'rm -f "$stream" "$bad" "$plain" "$trapped"' EXIT INT TERM

fail() {
	echo "check-host: $*" >&2
	exit 1
}

# 1. The link: undefined symbols, then the shared libraries
forbidden='SDL_|glfw|^gl[A-Z]|^egl|^wl_|^X[A-Z][a-z]|^xcb_|^vk[A-Z]|^CG[A-Z]|^NS[A-Z]'
symbols=$(nm -u "$host") || fail "nm failed on the host"
if printf '%s\n' "$symbols" | sed 's/^ *[A-Za-z] //; s/^ *//; s/^_//' |
	grep -E "$forbidden" >&2; then
	fail "the host needs a window or graphics symbol"
fi
if libs=$(ldd "$host" 2>/dev/null); then
	libs=$(printf '%s\n' "$libs" | awk '{ print ($3 ~ /^\// ? $3 : $1) }')
elif libs=$(otool -L "$host" 2>/dev/null); then
	libs=$(printf '%s\n' "$libs" | awk 'NR > 1 { print $1 }')
else
	fail "neither ldd nor otool is available to list the libraries"
fi
allowed='(^|/)(linux-vdso\.so|ld-linux[^/]*\.so|libc\.so|libm\.so|libSystem\.B\.dylib)'
other=$(printf '%s\n' "$libs" | grep -Ev "$allowed" || true)
[ -z "$other" ] || fail "the host links libraries beyond libc and libm: $other"

# 2. Run under the allocation trap
out=$("$host" --dump "$stream" 2>&1) || fail "the host failed: $out"
[ "$out" = "engine-host: ok" ] || fail "unexpected output: $out"

# 3. The stream against the direct render
"$compare" "$stream"

# 4. A wrong stream must fail the comparison (exit status 1, not an error of its
# own): give the first box another color
awk '!done && $1 == "B" { $7 = "ff00ff00"; done = 1 } { print }' "$stream" >"$bad"
if cmp -s "$stream" "$bad"; then
	fail "could not corrupt the stream"
fi
status=0
"$compare" "$bad" >/dev/null 2>&1 || status=$?
[ "$status" -eq 1 ] || fail "the comparison gave status $status on a corrupt stream, not 1"

# 5. The trap on each entry point, through a probe that calls one of them
here=$(dirname "$0")
src=$here/../examples/engine
cc=${CC:-cc}
$cc -O0 -o "$plain" "$here/trap-probe.c" || fail "could not build the allocation probe"
$cc -O0 -o "$trapped" "$here/trap-probe.c" "$src/trap-alloc.c" ||
	fail "could not build the allocation probe with the trap"
for fn in m:malloc c:calloc r:realloc p:posix_memalign a:aligned_alloc M:mmap; do
	key=${fn%%:*}
	name=${fn#*:}
	"$plain" "$key" || fail "the probe for $name fails without the trap"
	status=0
	{ msg=$(sh -c 'exec "$0" "$1" 2>&1' "$trapped" "$key") || status=$?; } 2>/dev/null
	[ "$status" -eq 134 ] && [ "$msg" = "engine-host: allocation attempted" ] ||
		fail "the trap did not abort on $name (status $status: $msg)"
done
echo "check-host: OK"
