#!/bin/sh
# Check that the core links without printf, fmod or soft-float double helpers.
#
# Usage: scripts/check-syms.sh [preset]      (default: tiny)
#
# Compiles every core source for the preset's configuration (it must leave
# FEATURE_PRINTF off) and fails if an object needs an undefined symbol from the
# printf family, fmod, or a double-precision routine (__aeabi_d* on ARM, or a
# double-promotion warning anywhere). With arm-none-eabi-gcc on the PATH the
# objects are built for Cortex-M4 (soft float, so every double operation is a
# library call); otherwise the host compiler is used and only the printf family
# and fmod are checked.
#
# Environment: CROSS selects the toolchain prefix (default arm-none-eabi-).

set -eu

preset=${1:-tiny}
root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

defconfig=configs/${preset}_defconfig
[ -f "$defconfig" ] || {
	echo "check-syms: $defconfig not found" >&2
	exit 2
}

dir=${O:-.build}/syms-$preset
rm -rf "$dir"
mkdir -p "$dir"
export KCONFIG_CONFIG=$dir/config
python3 tools/kconfig/defconfig.py --kconfig configs/Kconfig "$defconfig" >/dev/null
python3 tools/kconfig/genconfig.py --header-path "$dir/iui_config.h" configs/Kconfig >/dev/null
unset KCONFIG_CONFIG
if grep -q "CONFIG_FEATURE_PRINTF" "$dir/iui_config.h"; then
	echo "check-syms: $preset keeps FEATURE_PRINTF on" >&2
	exit 1
fi

cross=${CROSS-arm-none-eabi-}
# MCU_TOOLCHAIN_BIN, when set, is a bin directory to search before the PATH
[ -z "${MCU_TOOLCHAIN_BIN:-}" ] || PATH=$MCU_TOOLCHAIN_BIN:$PATH
strip=
if command -v "${cross}gcc" >/dev/null 2>&1; then
	cc=${cross}gcc
	nm=${cross}nm
	flags="-mcpu=cortex-m4 -mthumb -mfloat-abi=soft"
	forbidden='^(__aeabi_d[a-z0-9_]*|__aeabi_f2d|fmod|snprintf|vsnprintf|sprintf|vsprintf|printf|vprintf|fprintf|__v?s?n?printf_chk)$'
else
	echo "check-syms: ${cross}gcc not found, checking with the host compiler"
	cc=${CC:-cc}
	nm=nm
	flags=
	forbidden='^(fmod|snprintf|vsnprintf|sprintf|vsprintf|printf|vprintf|fprintf|__v?s?n?printf_chk)$'
	# Mach-O puts an underscore in front of every name
	if [ "$(uname -s)" = Darwin ]; then strip='s/^_//'; fi
fi

status=0
for src in src/*.c; do
	obj=$dir/$(basename "$src" .c).o
	# shellcheck disable=SC2086
	$cc -std=c99 -Os $flags -Wall -Wextra -Werror=double-promotion \
		-Iinclude -Isrc -I"$dir" -c -o "$obj" "$src"
	$nm -u "$obj" >"$dir/undefined"
	bad=$(awk '{print $NF}' "$dir/undefined" | sed "$strip" | grep -E "$forbidden" || true)
	if [ -n "$bad" ]; then
		echo "check-syms: $src needs: $(echo "$bad" | tr '\n' ' ')" >&2
		status=1
	fi
done

[ "$status" -eq 0 ] && echo "check-syms: OK ($preset, $cc)"
exit "$status"
