#!/bin/sh
# Check that a build tree is rebuilt when the compiler changes, and only then.
#
# The tree of mk/common.mk is built with a stand-in compiler, rebuilt with the
# same one (nothing may run), then rebuilt with a second stand-in that differs
# only in its version banner (every object must be compiled again).
#
# Usage: scripts/check-cc-stamp.sh

set -eu

unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)

tmp=$(mktemp -d "${TMPDIR:-/tmp}/ccstamp.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

real=$(command -v cc)

# A stand-in compiler: prints the banner in $tmp/banner for --version, else runs
# cc. It keeps one path, so only the banner tells two versions apart.
mkdir -p "$tmp/bin"
cat >"$tmp/bin/cc" <<EOM
#!/bin/sh
for a in "\$@"; do
	if [ "\$a" = "--version" ]; then cat "$tmp/banner"; exit 0; fi
done
exec "$real" "\$@"
EOM
chmod +x "$tmp/bin/cc"

echo 'int one(void) { return 1; }' >"$tmp/one.c"

cat >"$tmp/Makefile" <<EOM
all: $tmp/out/t.a
include $root/mk/common.mk
\$(eval \$(call build-tree,$tmp/out,t,$tmp/out/t.a,one.c,,,,,$tmp/config.h))
EOM
: >"$tmp/config.h"

# build <banner>: the number of objects compiled by a run with that banner
build() {
	echo "$1" >"$tmp/banner"
	(cd "$tmp" && make -f Makefile CC="$tmp/bin/cc \"-DQ=(1)\"" AR=ar >"$tmp/log" 2>&1) ||
		{
			cat "$tmp/log" >&2
			echo "check-cc-stamp: make failed" >&2
			exit 1
		}
	grep -c '  CC ' "$tmp/log" || true
}

first=$(build "stand-in 1")
same=$(build "stand-in 1")
other=$(build "stand-in 2")
back=$(build "stand-in 2")

fail=0
[ "$first" -eq 1 ] || {
	echo "check-cc-stamp: first build compiled $first objects" >&2
	fail=1
}
[ "$same" -eq 0 ] || {
	echo "check-cc-stamp: same compiler rebuilt $same objects" >&2
	fail=1
}
[ "$other" -eq 1 ] || {
	echo "check-cc-stamp: new compiler compiled $other objects" >&2
	fail=1
}
[ "$back" -eq 0 ] || {
	echo "check-cc-stamp: unchanged compiler rebuilt $back objects" >&2
	fail=1
}
[ "$fail" -eq 0 ] || exit 1
echo "check-cc-stamp: OK"
