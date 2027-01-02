#!/bin/sh
# Check that the allocation probes of make check-host are built with the
# compiler and the flags make was given, compile and link alike.
#
# A stand-in compiler logs its arguments and runs cc. make builds both probes
# with it and a CFLAGS that holds a marker; the marker and the flag that turns
# the compiler's allocation builtins off must be on every command line that
# touches a probe, and a probe link must have been seen for each.
#
# Usage: scripts/check-host-flags.sh

set -eu

unset MAKEFLAGS MAKELEVEL MFLAGS

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)

tmp=$(mktemp -d "${TMPDIR:-/tmp}/hostflags.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

fail() {
	echo "check-host-flags: $*" >&2
	exit 1
}

real=${CC:-cc}
make=${MAKE:-make}
cat >"$tmp/cc" <<EOM
#!/bin/sh
echo "\$*" >>"$tmp/log"
exec $real "\$@"
EOM
chmod +x "$tmp/cc"
: >"$tmp/log"

out=$tmp/out
(cd "$root" && $make O="$out" CC="$tmp/cc" CFLAGS="-std=c99 -Iinclude -DHOST_FLAGS_MARKER=1" \
	"$out/host/trap-probe-plain" "$out/host/trap-probe-trapped") >"$tmp/make.log" 2>&1 || {
	cat "$tmp/make.log" >&2
	fail "make could not build the probes"
}

for probe in trap-probe-plain trap-probe-trapped; do
	links=$(grep -e "-o $out/host/$probe\$" -e "-o $out/host/$probe " "$tmp/log" || true)
	[ -n "$links" ] || fail "no link of $probe went through the compiler given to make"
	printf '%s\n' "$links" | grep -q -e -DHOST_FLAGS_MARKER=1 ||
		fail "the link of $probe did not receive CFLAGS"
	printf '%s\n' "$links" | grep -q -e -fno-builtin ||
		fail "the link of $probe lacks -fno-builtin"
done
# Every compile of a probe source carries the flags as well
probe_cc=$(grep -e ' -c ' "$tmp/log" | grep -e "/probe-" || true)
[ -n "$probe_cc" ] || fail "no probe source was compiled by the compiler given to make"
printf '%s\n' "$probe_cc" | while read -r line; do
	case $line in *-DHOST_FLAGS_MARKER=1*) ;; *) fail "a probe compile lacks CFLAGS: $line" ;; esac
	case $line in *-fno-builtin*) ;; *) fail "a probe compile lacks -fno-builtin: $line" ;; esac
done
echo "check-host-flags: OK"
