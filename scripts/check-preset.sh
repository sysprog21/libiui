#!/bin/sh
# Run the C unit suite against a capacity preset.
#
# Usage: scripts/check-preset.sh <preset>     (tiny, desktop, ...)
#
# The preset is configs/<preset>_defconfig. Its configuration header is
# generated into .build/test-<preset>, which the test goals then use instead of
# the default one, so the library and every test are built with the preset's
# capacities. The headless and visual suites build their clients with the
# default capacities, which iui_init() refuses against a library built with
# other ones, so they are not run here.

set -eu

preset=${1:?usage: check-preset.sh <preset>}
root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

defconfig=configs/${preset}_defconfig
[ -f "$defconfig" ] || {
	echo "check-preset: $defconfig not found" >&2
	exit 2
}

dir=.build/test-$preset
mkdir -p "$dir"
cfg=$dir/config
export KCONFIG_CONFIG=$cfg
python3 tools/kconfig/defconfig.py --kconfig configs/Kconfig "$defconfig" >/dev/null
python3 tools/kconfig/genconfig.py --header-path "$dir/iui_config.h" configs/Kconfig >/dev/null
unset KCONFIG_CONFIG

echo "=== Running the unit suite on the $preset preset ==="
# libiui_test is linked into the tree root whatever the build directory: drop
# it before and after, so no goal runs a binary built for another preset.
rm -f libiui_test
trap 'rm -f libiui_test' EXIT
make check-unit TEST_BUILD_DIR="$dir"
