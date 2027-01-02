#!/bin/sh
# Check that a build tree is rebuilt when the compiler or CFLAGS change, and
# only then.
#
# The tree of mk/common.mk is built with a stand-in compiler, rebuilt with the
# same one (nothing may run), then rebuilt with a second stand-in that differs
# only in its version banner (every object must be compiled again), and with
# other CFLAGS. Besides, 'make -q' must call a built tree current, and a run
# interrupted while the compiler is asked for its version must leave no
# temporary stamp file.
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

# build <banner> [flags]: the number of objects compiled by a run with that
# banner and those CFLAGS
build() {
	echo "$1" >"$tmp/banner"
	(cd "$tmp" && make -f Makefile CC="$tmp/bin/cc \"-DQ=(1)\"" AR=ar CFLAGS="${2:-}" >"$tmp/log" 2>&1) ||
		{
			cat "$tmp/log" >&2
			echo "check-cc-stamp: make failed" >&2
			exit 1
		}
	grep -c '  CC ' "$tmp/log" || true
}

fail=0
first=$(build "stand-in 1")
same=$(build "stand-in 1")
other=$(build "stand-in 2")
back=$(build "stand-in 2")
flags=$(build "stand-in 2" -DX=1)
flagsback=$(build "stand-in 2" -DX=1)

# A current tree is current for 'make -q' (exit 0), one with other CFLAGS is not
query() { (cd "$tmp" && make -q -f Makefile CC="$tmp/bin/cc \"-DQ=(1)\"" AR=ar CFLAGS="$1" >/dev/null 2>&1); }
query -DX=1 || {
	echo "check-cc-stamp: make -q finds a current tree out of date" >&2
	fail=1
}
query -DY=1 && {
	echo "check-cc-stamp: make -q finds a tree with other CFLAGS current" >&2
	fail=1
}

# A termination while the compiler is asked for its banner (a launcher that
# takes long) leaves no stamp.* temporary
cat >"$tmp/bin/slow" <<EOM
#!/bin/sh
for a in "\$@"; do
	if [ "\$a" = "--version" ]; then sleep 5; echo slow; exit 0; fi
done
exec "$real" "\$@"
EOM
chmod +x "$tmp/bin/slow"
left=

# A session of its own (setsid), so that one signal reaches make and its
# children
if command -v setsid >/dev/null 2>&1; then

	# The shell that becomes make writes its process id, which is the id of the
	# group too
	(cd "$tmp" && exec setsid sh -c 'echo $$ >pid; exec make -f Makefile CC="$1" AR=ar CFLAGS=-DI=1' sh "$tmp/bin/slow" >/dev/null 2>&1) &
	sleep 1
	pid=$(cat "$tmp/pid" 2>/dev/null || echo 0)
	kill -TERM "-$pid" 2>/dev/null || {
		echo "check-cc-stamp: cannot signal the process group of make" >&2
		fail=1
	}
	# Look before the recipe of an old-style stamp could finish and tidy up
	sleep 1
	left=$(find "$tmp/out" -name '*.stamp.*' 2>/dev/null)
	kill -KILL "-$pid" 2>/dev/null || :
	wait 2>/dev/null || :
else
	echo "check-cc-stamp: setsid not found: not testing an interrupted run"
fi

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
[ "$flags" -eq 1 ] || {
	echo "check-cc-stamp: new CFLAGS compiled $flags objects" >&2
	fail=1
}
[ "$flagsback" -eq 0 ] || {
	echo "check-cc-stamp: unchanged CFLAGS rebuilt $flagsback objects" >&2
	fail=1
}
[ -z "$left" ] || {
	echo "check-cc-stamp: an interrupted run left $left" >&2
	fail=1
}
[ "$fail" -eq 0 ] || exit 1
echo "check-cc-stamp: OK"
