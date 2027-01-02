#!/usr/bin/env bash

# Wait for the automatic Pages build of this commit to finish, so that the
# WebAssembly deployment is the last one.
#
# Usage: REPOSITORY=<owner/name> COMMIT=<sha> GH_TOKEN=<token> .ci/wait-pages.sh

set -euo pipefail

# The automatic pages-build-deployment workflow (Jekyll) runs on every push and
# renders README.md. Wait for it to finish so our WASM deployment is always the
# final one.
#
# Filter by commit SHA to wait only for the run from this push.
sleep 10
WAITED=false
for i in $(seq 1 30); do
	RUNNING=$(gh run list -R "$REPOSITORY" \
		--workflow=pages-build-deployment \
		--commit "$COMMIT" \
		--json status \
		--jq '[.[] | select(.status != "completed")] | length' \
		2>/dev/null) || RUNNING="error"
	if [ "$RUNNING" = "error" ]; then
		echo "Could not query pages-build-deployment (may be disabled)"
		WAITED=true
		break
	fi
	if [ "$RUNNING" = "0" ]; then
		echo "No competing Pages deployment running for this commit"
		WAITED=true
		break
	fi
	echo "Waiting for automatic Pages build... (${i}/30)"
	sleep 5
done
if [ "$WAITED" = false ]; then
	echo "::error::Timed out waiting for pages-build-deployment to finish"
	exit 1
fi
