#!/bin/sh
# Install the library into a scratch prefix, then build and run a small program
# against it through pkg-config.
#
# Usage: scripts/check-install.sh [make-args...] Needs a .config (run 'make
# defconfig' first); leaves the source tree alone.

set -eu

unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/install.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' INT TERM

# The scratch paths come after the caller's arguments, so that an O=, DESTDIR=
# or PREFIX= among them cannot move the install out of the scratch directory
make "$@" O="$tmp/build" DESTDIR="$tmp/stage" PREFIX=/opt/iui install >/dev/null

# The version in libiui.pc is the one git describes, not a fixed number
want=$(sh scripts/git-version.sh 2>/dev/null || echo 0.0.0-unknown)
for a in "$@"; do
	case $a in VERSION=*) want=${a#VERSION=} ;; esac
done
got=$(sed -n 's/^Version: //p' "$tmp/stage/opt/iui/lib/pkgconfig/libiui.pc")
if [ "$got" != "$want" ]; then
	echo "check-install: libiui.pc says version '$got', git says '$want'" >&2
	exit 1
fi

# An untagged tree says 0.0.0-g<hash> (and -dirty with changes), a tagged one
# its tag, and a tree outside git 0.0.0-unknown. The script is run in scratch
# repositories, so the answers do not depend on the tags of this checkout.
repo=$tmp/repo
scratch_git() {
	git -C "$repo" -c user.email=check@example.invalid -c user.name=check \
		-c commit.gpgsign=false -c tag.gpgsign=false "$@"
}
version_in_repo() { sh "$repo/scripts/git-version.sh" 2>/dev/null; }
expect_version() { # <regex> <what>
	v=$(version_in_repo) || v=
	printf '%s\n' "$v" | grep -Eq "^$1\$" || {
		echo "check-install: $2 says '$v', not $1" >&2
		exit 1
	}
}
mkdir -p "$repo/scripts"
cp scripts/git-version.sh "$repo/scripts/"
scratch_git init -q
scratch_git add scripts
scratch_git commit -q -m one
expect_version '0\.0\.0-g[0-9a-f]+' "an untagged tree"
echo two >"$repo/scripts/extra"
scratch_git add scripts/extra
expect_version '0\.0\.0-g[0-9a-f]+-dirty' "a changed untagged tree"
scratch_git commit -q -m two
scratch_git tag v1.2
expect_version '1\.2' "a tagged tree"
scratch_git commit -q --allow-empty -m three
expect_version '1\.2-1-g[0-9a-f]+' "a commit after the tag"
mkdir -p "$tmp/plain/scripts"
cp scripts/git-version.sh "$tmp/plain/scripts/"
out=$(sh "$tmp/plain/scripts/git-version.sh" 2>/dev/null) && status=0 || status=$?
if [ "$status" -eq 0 ] || [ -n "$out" ]; then
	echo "check-install: a tree outside git gave '$out' (status $status)" >&2
	exit 1
fi

# A copy of the tracked files outside git installs as 0.0.0-unknown (the
# fallback of mk/lib.mk)
mkdir -p "$tmp/archive"
git ls-files -z | xargs -0 tar -cf - .config | tar -xf - -C "$tmp/archive"
# the caller's VERSION= would hide the fallback
for a in "$@"; do
	shift
	case $a in VERSION=*) ;; *) set -- "$@" "$a" ;; esac
done
make -C "$tmp/archive" "$@" O="$tmp/build-archive" DESTDIR="$tmp/stage3" PREFIX=/opt/iui install >/dev/null
got=$(sed -n 's/^Version: //p' "$tmp/stage3/opt/iui/lib/pkgconfig/libiui.pc")
[ "$got" = 0.0.0-unknown ] || {
	echo "check-install: a tree outside git says '$got', not 0.0.0-unknown" >&2
	exit 1
}

# VERSION= replaces whatever git says (after the arguments, so it also wins over
# one the caller passed)
make "$@" O="$tmp/build" DESTDIR="$tmp/stage2" PREFIX=/opt/iui VERSION=7.8.9-test install >/dev/null
got=$(sed -n 's/^Version: //p' "$tmp/stage2/opt/iui/lib/pkgconfig/libiui.pc")
[ "$got" = 7.8.9-test ] || {
	echo "check-install: VERSION=7.8.9-test gave '$got'" >&2
	exit 1
}

# pkg-config finds the staged files; PKG_CONFIG_SYSROOT_DIR maps the recorded
# /opt/iui prefix to the stage.
cat >"$tmp/main.c" <<'EOC'
#include <iui.h>
#include <stdio.h>

int main(void)
{
    printf("%zu\n", iui_min_memory_size());
    return iui_min_memory_size() > 0 ? 0 : 1;
}
EOC

export PKG_CONFIG_PATH="$tmp/stage/opt/iui/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$tmp/stage"
# shellcheck disable=SC2046
cc -std=c99 -o "$tmp/main" "$tmp/main.c" $(pkg-config --cflags --libs --static libiui)
"$tmp/main" >/dev/null
echo "check-install: OK"
