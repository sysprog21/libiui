#!/bin/sh
# Count the public functions declared in include/iui.h and hold the count to a
# budget.
#
# Usage: scripts/api-count.sh            print the count
#        scripts/api-count.sh --list     print the function names, one per line
#        scripts/api-count.sh --check    fail if the count exceeds the budget
#                                        in tests/api-budget.txt
#
# A function is any iui_* name followed by a parameter list and ';' outside
# comments and preprocessor lines; macros (such as iui_init) and inline
# functions with a body are not counted. Lowering the budget file's
# "budget" value is how consolidation is locked in: growth needs an explicit
# edit of that file.

set -eu

root=$(CDPATH="" cd -- "$(dirname -- "$0")/.." && pwd)
header=$root/include/iui.h
budget_file=$root/tests/api-budget.txt

list() {
	perl -0777 -ne '
		s{/\*.*?\*/}{}gs;
		s{//[^\n]*}{}g;
		s{^[ \t]*#(?:[^\n]*\\\n)*[^\n]*}{}gm;
		print "$1\n" while /\b(iui_\w+)\s*\([^;{}]*?\)\s*;/gs;
	' "$header"
}

case ${1:-} in
--list)
	list
	;;
--check)
	count=$(list | wc -l | tr -d ' ')
	budget=$(sed -n 's/^budget[[:space:]]\{1,\}\([0-9]\{1,\}\).*/\1/p' "$budget_file")
	[ -n "$budget" ] || {
		echo "api-count: no 'budget N' line in $budget_file" >&2
		exit 2
	}
	if [ "$count" -gt "$budget" ]; then
		echo "api-count: $count public functions exceed the budget of $budget" >&2
		echo "api-count: fold the new function into an existing family," >&2
		echo "api-count: or raise 'budget' in tests/api-budget.txt on purpose" >&2
		exit 1
	fi
	echo "api-count: $count public functions (budget $budget)"
	;;
'')
	list | wc -l | tr -d ' '
	;;
*)
	echo "usage: $0 [--list|--check]" >&2
	exit 2
	;;
esac
