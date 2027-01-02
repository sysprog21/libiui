#!/bin/sh
# Check that IUI_CONFIG_SIGNATURE covers what it must (make check-capacity).
#
#   1. every iui_*_state struct of include/iui.h, the memory statistics and the
#      theme have their size in IUI_STATE_SIGNATURE; the same check on a copy of
#      the header with one size removed must fail
#   2. a client built with the library's capacities is accepted by iui_init()
#   3. the same client built with other capacities (every capacity symbol of
#      configs/Kconfig, one at a time) is refused with IUI_INIT_ERR_MISMATCH
#
# Usage: CC=cc CFLAGS="..." scripts/check-signature.sh <build-dir>
#   <build-dir> holds libiui.a and iui_config.h

set -eu

dir=${1:?usage: check-signature.sh <build-dir>}
root=$(cd "$(dirname "$0")/.." && pwd)
header=$root/include/iui.h
cc=${CC:-cc}
cflags=${CFLAGS:-}
work=$(mktemp -d "${TMPDIR:-/tmp}/signature.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' INT TERM

fail() {
	echo "check-signature: $*" >&2
	exit 1
}

# 1. Names of the structs whose size must be folded in, then those missing from
# the IUI_STATE_SIGNATURE block of the header file $1
structs() {
	sed -n 's/^[[:space:]]*}[[:space:]]*\(iui_[a-z0-9_]*_state\)[[:space:]]*;.*/\1/p' "$1"
	echo iui_memory_stats_t
	echo iui_theme_t
}

missing() {
	block=$(awk '/^#define IUI_STATE_SIGNATURE[[:space:]]*\\$/ { on = 1; next }
		on { print; if ($0 !~ /\\$/) exit }' "$1" |
		sed 's|/\*.*\*/||g; s|//.*||')
	[ -n "$block" ] || {
		echo "IUI_STATE_SIGNATURE is not defined"
		return
	}
	structs "$1" | while read -r name; do
		printf '%s\n' "$block" | grep -q "sizeof($name)" ||
			echo "IUI_STATE_SIGNATURE leaves out $name"
	done
}

found=$(structs "$header" | wc -l)
[ "$found" -gt 2 ] || fail "found no iui_*_state struct in include/iui.h"
out=$(missing "$header")
[ -z "$out" ] || fail "$out"

# The check must notice a size left out of a copy of the header
first=$(structs "$header" | head -n 1)
awk -v name="sizeof($first)" '/^#define IUI_STATE_SIGNATURE[[:space:]]*\\$/ { on = 1 }
	on { i = index($0, name); if (i) { $0 = substr($0, 1, i - 1) "0" substr($0, i + length(name)); on = 0 } }
	{ print }' "$header" >"$work/doctored-header"
cmp -s "$header" "$work/doctored-header" && fail "the self-test did not change the header"
[ -n "$(missing "$work/doctored-header")" ] ||
	fail "the state check does not notice a size left out"

# The value that differs from the library's for a symbol, and stays valid: the
# checks of include/iui.h tie the ID slots to twice the focusable widgets, and
# the cache size to a power of two no larger than 128.
other_value() {
	case $1 in
	IUI_MAX_FOCUSABLE_WIDGETS) echo "(CONFIG_$1 - 1)" ;;
	IUI_TEXT_CACHE_SIZE) echo "(CONFIG_$1 > 1 ? CONFIG_$1 / 2 : 2)" ;;
	*) echo "(CONFIG_$1 + 1)" ;;
	esac
}

# The Kconfig capacities the test failing to refuse would leave unguarded. The
# key size is only part of the signature while the cache exists.
symbols=$(sed -n 's/^config \(IUI_[A-Z0-9_]*\)$/\1/p' "$root/configs/Kconfig")
[ -n "$symbols" ] || fail "found no capacity symbol in configs/Kconfig"
if grep -q '^#define CONFIG_IUI_TEXT_CACHE_SIZE 0$' "$dir/iui_config.h"; then
	symbols=$(printf '%s\n' "$symbols" | grep -vx IUI_TEXT_CACHE_KEY_SIZE)
fi

# 2, 3. A client that initializes a context, built with the library's capacities
# (vary none) or with one capacity changed
refused=0
for vary in none $symbols; do
	{
		echo '#include <iui_config.h>'
		[ "$vary" = none ] ||
			printf '#undef %s\n#define %s %s\n' "$vary" "$vary" "$(other_value "$vary")"
		cat <<'EOF'
#include "iui.h"
#include <stdlib.h>
#include <string.h>

static void box(iui_rect_t r, float radius, uint32_t c, void *u)
{
    (void) r, (void) radius, (void) c, (void) u;
}
static void text(float x, float y, const char *t, uint32_t c, void *u)
{
    (void) x, (void) y, (void) t, (void) c, (void) u;
}
static void clip(uint16_t a, uint16_t b, uint16_t c, uint16_t d, void *u)
{
    (void) a, (void) b, (void) c, (void) d, (void) u;
}
static float width(const char *t, void *u)
{
    (void) u;
    return 8.f * (float) strlen(t);
}

int main(void)
{
    /* The library's size: a refused call never reads the buffer */
    void *buffer = malloc(iui_min_memory_size());
    iui_config_t config = {.buffer = buffer,
                           .buffer_size = iui_min_memory_size(),
                           .font_height = 16.f,
                           .renderer = {.draw_box = box,
                                        .draw_text = text,
                                        .set_clip_rect = clip,
                                        .text_width = width}};
    iui_context *ctx = iui_init(&config);
#ifdef EXPECT_MISMATCH
    int ok = !ctx && iui_init_result() == IUI_INIT_ERR_MISMATCH;
#else
    int ok = ctx != NULL;
#endif
    free(buffer);
    return ok ? 0 : 1;
}
EOF
	} >"$work/client-$vary.c"
	expect=
	[ "$vary" = none ] || expect=-DEXPECT_MISMATCH
	# shellcheck disable=SC2086
	$cc $cflags $expect -I"$root/include" -I"$dir" "$work/client-$vary.c" \
		"$dir/libiui.a" -lm -o "$work/client-$vary" ||
		fail "the client ($vary) does not build"
	"$work/client-$vary" || fail "the client ($vary) was not handled as expected"
	[ "$vary" = none ] || refused=$((refused + 1))
done

echo "check-signature: OK ($found structs folded in, $refused capacities refused)"
