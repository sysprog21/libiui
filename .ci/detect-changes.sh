#!/usr/bin/env bash

# Report whether a change touches code-related files, as a step output of the
# workflow.
#
# Usage: ANY_CHANGED=<true|false> GITHUB_OUTPUT=<file> .ci/detect-changes.sh
#
# ANY_CHANGED is the any_changed output of the changed-files step. It is "true"
# only when that step said so: an empty or unexpected value counts as no change,
# and the step must never fail on it. Writes has_code_related_changes=true or
# =false to GITHUB_OUTPUT (standard output when unset).

set -euo pipefail

if [[ ${ANY_CHANGED:-} == true ]]; then
	result=true
else
	result=false
fi
echo "has_code_related_changes=$result" >>"${GITHUB_OUTPUT:-/dev/stdout}"
