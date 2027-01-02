# mk/ci.mk - One goal per CI job. The workflow calls only these, so a
# developer runs what CI runs: 'make ci-test' is the unit-tests job.
#
# A job that needs a tool the machine lacks (emcc, arm-none-eabi-gcc,
# scan-build) is skipped with a message on a developer's machine and fails in
# CI (scripts/ci-run.sh). The jobs start a make of their own for each step and
# pass -j$(CI_JOBS) to it.

CI_JOBS ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)
CI_MAKE = $(MAKE) -j$(CI_JOBS)
FUZZ_CC ?= clang
SCAN_BUILD ?= scan-build-20
SCAN_BUILD_OUT ?= /tmp/scan-build-report
SCAN_BUILD_ALPHA_OUT ?= /tmp/scan-build-alpha-report

# .config is the default profile's input. CI always starts from the default
# configuration; a developer's own .config is kept unless it is missing.
CI_CONFIG = if [ -n "$$CI" ] || [ ! -f .config ]; then $(MAKE) defconfig; fi

SCAN = sh scripts/ci-run.sh $(SCAN_BUILD)
ALPHA_CHECKERS = -enable-checker alpha.deadcode.UnreachableCode \
                 -enable-checker alpha.unix.cstring.OutOfBounds

# Formatting, comment reflow and the generated files
ci-format:
	./.ci/check-newline.sh
	./.ci/check-format.sh
	$(MAKE) check-comments
	$(MAKE) check-gen

# Build the default profile and run every check on it. The presets have a job
# of their own (ci-preset), so check skips them here.
ci-test:
	@$(CI_CONFIG)
	$(CI_MAKE) all
	$(CI_MAKE) check CHECK_PRESETS=
	$(CI_MAKE) check-host
	sh scripts/check-profiles.sh -j$(CI_JOBS)
	sh scripts/check-install.sh

# The headless port and the exact visual comparison
ci-headless:
	@$(CI_CONFIG)
	$(CI_MAKE) check-headless
	$(CI_MAKE) check-visual

# The same checks under AddressSanitizer and UBSan, with the asan profile
ci-sanitize:
	$(CI_MAKE) PROFILE=asan check CHECK_PRESETS=

# The library with each module off alone and with none
ci-modules:
	$(CI_MAKE) check-module-matrix

# The example application with each demo off alone
ci-demos:
	sh scripts/check-demo-matrix.sh -j$(CI_JOBS)

# The unit suite on a capacity preset: make ci-preset PRESET=tiny
ci-preset:
	@test -n '$(PRESET)' || { echo "ci-preset: PRESET=<name> required" >&2; exit 1; }
	sh scripts/check-preset.sh '$(PRESET)'

# Build times of the test profile, for the log (report only)
ci-build-time:
	sh scripts/build-time.sh -j$(CI_JOBS)

# The clang static analyzer; it fails on any finding
ci-scan-build:
	@$(CI_CONFIG)
	$(CI_MAKE) check-dead
	$(SCAN) scan-build $(MAKE) clean
	$(SCAN) scan-build $(SCAN_BUILD) --status-bugs -o $(SCAN_BUILD_OUT) $(CI_MAKE) all

# The analyzer with alpha checkers: reports only, with the number of warnings
ci-scan-build-alpha:
	@$(CI_CONFIG)
	$(SCAN) scan-build-alpha $(MAKE) clean
	$(SCAN) scan-build-alpha sh -c '$(SCAN_BUILD) $(ALPHA_CHECKERS) -o $(SCAN_BUILD_ALPHA_OUT) $(CI_MAKE) all >$(SCAN_BUILD_ALPHA_OUT).log 2>&1; rc=$$?; cat $(SCAN_BUILD_ALPHA_OUT).log; exit $$rc'
	@test ! -f $(SCAN_BUILD_ALPHA_OUT).log || echo "::notice::Alpha checkers found $$(grep -c 'warning:' $(SCAN_BUILD_ALPHA_OUT).log) warnings (informational only)"

# WebAssembly build of the example application, its replay and memory checks,
# and the parity of its frames with headless
ci-wasm:
	sh scripts/ci-run.sh emcc wasm ./.ci/build-wasm.sh build
	sh scripts/ci-run.sh emcc wasm $(CI_MAKE) check-wasm
	sh scripts/ci-run.sh emcc wasm $(CI_MAKE) check-parity PARITY_REQUIRE=wasm

# The core needs no printf, fmod or double helpers (checked with the Cortex-M4
# compiler, which CI requires), then the settings fixture runs on a Cortex-M4
# in QEMU against its budgets and the replay scripts run on it, compared with
# headless (needs qemu-system-arm as well)
ci-mcu: | $(KCONFIG_DIR)/defconfig.py
	sh scripts/ci-run.sh arm-none-eabi-gcc mcu sh scripts/check-syms.sh
	sh scripts/ci-run.sh arm-none-eabi-gcc mcu sh scripts/ci-run.sh qemu-system-arm mcu \
	    $(MAKE) -j$(CI_JOBS) check-mcu size
	sh scripts/ci-run.sh arm-none-eabi-gcc mcu sh scripts/ci-run.sh qemu-system-arm mcu \
	    $(CI_MAKE) check-parity PARITY_REQUIRE=m4

# Each fuzz harness for 60 seconds; the acceptance run before a release is 600
ci-fuzz:
	sh scripts/ci-run.sh $(FUZZ_CC) fuzz $(MAKE) PROFILE=fuzz FUZZ_CC=$(FUZZ_CC) FUZZ_TIME=60 fuzz

CI_GOALS := ci-format ci-test ci-headless ci-sanitize ci-modules ci-demos \
            ci-preset ci-build-time ci-scan-build ci-scan-build-alpha ci-wasm ci-mcu ci-fuzz

.PHONY: $(CI_GOALS)
