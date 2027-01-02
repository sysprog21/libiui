#!/usr/bin/env bash

# Build WebAssembly version and prepare deployment artifacts
#
# Usage: .ci/build-wasm.sh [build|deploy-prep]

set -euo pipefail

source "$(dirname "$0")/common.sh"

MODE="${1:-build}"

case "$MODE" in
build)

	# The wasm profile: the wasm preset, built with emcc in .build/wasm and
	# copied into assets/web (warnings are errors when CI is set)
	make CC=emcc $PARALLEL wasm-install
	print_success "WebAssembly build complete"
	;;
deploy-prep)
	# Prepare deployment artifacts
	mkdir -p deploy
	cp assets/web/index.html deploy/
	cp assets/web/iui-wasm.js deploy/

	# make wasm-install copies the build into assets/web
	if [ -f assets/web/libiui_example.js ]; then
		cp assets/web/libiui_example.js deploy/
		cp assets/web/libiui_example.wasm deploy/
	else
		print_error "WASM artifacts not found - build may have failed"
		exit 1
	fi

	ls -la deploy/
	print_success "Deployment artifacts prepared"
	;;
*)
	print_error "Unknown mode: $MODE"
	echo "Usage: $0 [build|deploy-prep]"
	exit 1
	;;
esac
