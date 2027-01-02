#!/bin/sh
# Run a command that needs a tool the machine may not have.
#
# Usage: scripts/ci-run.sh <tool> <job> <command> [args...]
#
# With <tool> on the PATH, run the command. Without it, a developer's machine
# skips the job with a message and succeeds; in CI (CI set and not false or 0,
# as GitHub Actions sets it) a missing tool fails the job, so a skipped check
# cannot pass there.

set -eu

tool=${1:?usage: ci-run.sh <tool> <job> <command> [args...]}
job=${2:?usage: ci-run.sh <tool> <job> <command> [args...]}
: "${3:?usage: ci-run.sh <tool> <job> <command> [args...]}"
shift 2

if command -v "$tool" >/dev/null 2>&1; then
	exec "$@"
fi
case ${CI:-} in
'' | false | 0) ;;
*)
	echo "ci-$job: $tool not found (required in CI)" >&2
	exit 1
	;;
esac
echo "ci-$job: skipped, $tool not found"
