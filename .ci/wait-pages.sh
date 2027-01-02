#!/usr/bin/env bash

# Wait for the automatic Pages build of this commit to finish, so that the
# WebAssembly deployment is the last one.
#
# Usage: REPOSITORY=<owner/name> COMMIT=<sha> GH_TOKEN=<token> .ci/wait-pages.sh
#
# A repository whose Pages source is a workflow has no automatic build, and
# nothing is waited for. Otherwise the run of this commit must be seen and
# finished: a list that is empty (GitHub has not created the run yet) or a query
# that fails (a transient API or authentication error) is polled again, and the
# script fails when the time is up, so the deployment never races the build.
# POLL_SECONDS (default 5) is the pause between two queries.

set -euo pipefail

POLL=${POLL_SECONDS:-5}
TRIES=30

# The Pages source decides whether the automatic build exists at all
BUILD_TYPE=
for i in $(seq 1 "$TRIES"); do
	if BUILD_TYPE=$(gh api "repos/$REPOSITORY/pages" --jq '.build_type' 2>/dev/null); then
		break
	fi
	BUILD_TYPE=
	echo "Could not read the Pages settings, retrying... (${i}/${TRIES})"
	sleep "$POLL"
done
if [ -z "$BUILD_TYPE" ]; then
	echo "::error::Could not read the Pages settings of $REPOSITORY"
	exit 1
fi
if [ "$BUILD_TYPE" != legacy ]; then
	echo "Pages is built by a workflow: no automatic build to wait for"
	exit 0
fi

# The automatic pages-build-deployment workflow (Jekyll) runs on every push and
# renders README.md. Wait for it to finish so our WASM deployment is always the
# final one. Filter by commit SHA to wait only for the run from this push.
for i in $(seq 1 "$TRIES"); do
	if STATE=$(gh run list -R "$REPOSITORY" \
		--workflow=pages-build-deployment \
		--commit "$COMMIT" \
		--json status \
		--jq '"\(length) \([.[] | select(.status != "completed")] | length)"' \
		2>/dev/null); then
		case "$STATE" in
		"0 0")
			echo "No Pages build of this commit yet... (${i}/${TRIES})"
			;;
		*" 0")
			echo "The automatic Pages build of this commit has finished"
			exit 0
			;;
		*)
			echo "Waiting for automatic Pages build... (${i}/${TRIES})"
			;;
		esac
	else
		echo "Could not query pages-build-deployment, retrying... (${i}/${TRIES})"
	fi
	sleep "$POLL"
done
echo "::error::Timed out waiting for pages-build-deployment to finish"
exit 1
