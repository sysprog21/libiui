#!/bin/sh
# Check that a build tree is rebuilt when the compiler or CFLAGS change, and
# only then.
#
# The tree of mk/common.mk is built with a stand-in compiler, rebuilt with the
# same one (nothing may run), then rebuilt with a second stand-in that differs
# only in its version banner (every object must be compiled again), and with
# other CFLAGS; the flags of a tree itself and LDFLAGS rebuild or relink it the
# same way. Besides, 'make -q' must call a built tree current, and a run
# interrupted while the compiler is asked for its version must leave no
# temporary stamp file. Several trees built with one compiler command ask it for
# its version once (a banner with a $ or a # in it included), and a stamp that
# cannot be written stops make.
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
	if [ "\$a" = "--version" ]; then echo x >>"$tmp/calls"; cat "$tmp/banner"; exit 0; fi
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

# The flags of the tree itself (its cflags and libs) and LDFLAGS are part of the
# state too: another value rebuilds the tree or relinks its output, the same
# value does nothing. The output here is a program, so the link step runs.
echo 'int main(void) { return 0; }' >"$tmp/main.c"
cat >"$tmp/Makefile5" <<EOM
all: $tmp/o5/prog
include $root/mk/common.mk
\$(eval \$(call build-tree,$tmp/o5,p,$tmp/o5/prog,main.c,\$(TREEFLAGS),,\$(TREELIBS),,$tmp/config.h))
EOM
echo 'stand-in 5' >"$tmp/banner"
# flagbuild <make variables>: the number of objects compiled and links run
flagbuild() {
	(cd "$tmp" && make -f Makefile5 CC="$tmp/bin/cc" AR=ar CFLAGS= "$@" >"$tmp/log" 2>&1) ||
		{
			cat "$tmp/log" >&2
			echo "check-cc-stamp: make failed on a tree with its own flags" >&2
			exit 1
		}
	echo "$(grep -c '  CC ' "$tmp/log" || true) $(grep -c '  LD ' "$tmp/log" || true)"
}
flagbuild >/dev/null
[ "$(flagbuild)" = "0 0" ] || {
	echo "check-cc-stamp: an unchanged tree was built again" >&2
	fail=1
}
[ "$(flagbuild TREEFLAGS=-DT=1)" = "1 1" ] || {
	echo "check-cc-stamp: other flags of the tree did not rebuild it" >&2
	fail=1
}
[ "$(flagbuild TREEFLAGS=-DT=1)" = "0 0" ] || {
	echo "check-cc-stamp: the same flags of the tree built it again" >&2
	fail=1
}
[ "$(flagbuild TREEFLAGS=-DT=1 LDFLAGS=-lm)" = "1 1" ] || {
	echo "check-cc-stamp: other LDFLAGS did not relink the tree" >&2
	fail=1
}
[ "$(flagbuild TREEFLAGS=-DT=1 LDFLAGS=-lm TREELIBS=-lm)" = "1 1" ] || {
	echo "check-cc-stamp: other libs did not relink the tree" >&2
	fail=1
}

# Three trees, two roots apart, one compiler command: one version request per
# make run, and another command is another request. Both the command and the
# banner hold characters make treats as its own.
cat >"$tmp/Makefile3" <<EOM
all: $tmp/o1/t.a $tmp/o2/t.a $tmp/o3/t.a
include $root/mk/common.mk
\$(eval \$(call build-tree,$tmp/o1,t,$tmp/o1/t.a,one.c,,,,,$tmp/config.h))
\$(eval \$(call build-tree,$tmp/o2,t,$tmp/o2/t.a,one.c,,,,,$tmp/config.h))
\$(eval \$(call build-tree,$tmp/o3,t,$tmp/o3/t.a,one.c,,,,,$tmp/config.h))
EOM
echo 'stand-in $(x) # 1' >"$tmp/banner"
: >"$tmp/calls"
(cd "$tmp" && make -f Makefile3 CC="$tmp/bin/cc '-DQ=a#b%c' -DQ2=1" AR=ar CFLAGS= >"$tmp/log" 2>&1) || {
	cat "$tmp/log" >&2
	echo "check-cc-stamp: make failed on three trees" >&2
	exit 1
}
calls=$(wc -l <"$tmp/calls")
[ "$calls" -eq 1 ] || {
	echo "check-cc-stamp: three trees asked the compiler for its version $calls times" >&2
	fail=1
}
grep -q 'stand-in ?(x) ? 1' "$tmp/o2/cc.stamp" || {
	echo "check-cc-stamp: the stamp lost the banner: $(cat "$tmp/o2/cc.stamp")" >&2
	fail=1
}
: >"$tmp/calls"
(cd "$tmp" && make -f Makefile3 CC="$tmp/bin/cc -DQ=2" AR=ar CFLAGS= >"$tmp/log" 2>&1) || {
	cat "$tmp/log" >&2
	echo "check-cc-stamp: make failed on a second compiler command" >&2
	exit 1
}
calls=$(wc -l <"$tmp/calls")
[ "$calls" -eq 1 ] || {
	echo "check-cc-stamp: another command asked for its version $calls times" >&2
	fail=1
}

# A stamp that cannot be written (its directory would sit under a file) is an
# error of make, not a silent pass
: >"$tmp/blocked"
cat >"$tmp/Makefile4" <<EOM
all: $tmp/blocked/o/t.a
include $root/mk/common.mk
\$(eval \$(call build-tree,$tmp/blocked/o,t,$tmp/blocked/o/t.a,one.c,,,,,$tmp/config.h))
EOM
if (cd "$tmp" && make -f Makefile4 CC="$tmp/bin/cc" AR=ar CFLAGS= >"$tmp/log" 2>&1); then
	echo "check-cc-stamp: make passed although the stamp could not be written" >&2
	fail=1
elif ! grep -q 'cannot write' "$tmp/log"; then
	echo "check-cc-stamp: make failed without naming the stamp: $(cat "$tmp/log")" >&2
	fail=1
fi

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
