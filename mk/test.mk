# mk/test.mk - Unit tests, headless harness and the checks that run on the
# test configuration (profiles test and asan)

# ============================================================================
# Test Suite Sources
# ============================================================================

# The tests of the core, of the enabled modules and of the enabled features
# come from the module table (mk/modules.mk).
TEST_SRCS := $(CORE_TESTS) $(call module-files,TESTS) $(call feature-files) \
             $(if $(filter y,$(CONFIG_DEMO_EXAMPLE)),$(EXAMPLE_TESTS)) \
             $(if $(call modules-on,$(REPLAY_NEEDS)),$(REPLAY_TESTS))

TEST_INCS := include src tests ports externals examples
SANITIZE := $(if $(findstring -fsanitize,$(PROFILE_CFLAGS.$(PROFILE))),--sanitize)

# Every demo plus the template, without the application's main.c: tests/main.c
# is the entry point of the unit test binary. The application needs six modules
# (CONFIG_DEMO_EXAMPLE): a build without one has no demos to test.
TEST_EXAMPLE_SRCS := $(if $(filter y,$(CONFIG_DEMO_EXAMPLE)),$(filter-out examples/main.c,$(EXAMPLE_SRCS-y)) examples/_template.c)

# Library with the headless port: linked into libiui_test and archived for the
# Python harness
$(eval $(call build-tree,$(T),lib,$(T)/libiui.a,$(LIB_SRCS-y),$(PROFILE_CFLAGS.$(PROFILE)),$(TEST_INCS),,,$(CONFIG_HEADER)))

$(eval $(call build-tree,$(T),test,$(T)/libiui_test,$(TEST_SRCS) $(TEST_EXAMPLE_SRCS),$(PROFILE_CFLAGS.$(PROFILE)),$(TEST_INCS),,$($(T)/lib.objs),$(CONFIG_HEADER) $(NYANCAT_DATA)))

libiui_test: $(T)/libiui_test
	@:

# Run C unit tests
check-unit: $(T)/libiui_test $(T)/vtext-scale
	@echo "=== Running C unit tests ==="
	@$(T)/libiui_test
	@$(T)/vtext-scale
	@python3 scripts/test-bench-compare.py
	@python3 scripts/test-migrate-api.py
	@sh scripts/test-install-git-hooks.sh

# The extent of a recorded vector text with a font scale other than the default
# (libiui_test checks the default one), built from the library sources
$(T)/vtext-scale: tests/vtext-scale.c tests/vtext-bound.h ports/port-cmd.h \
                  $(filter src/%.c,$(LIB_SRCS-y)) $(wildcard src/*.h) \
                  src/glyphs-data.inc $(CONFIG_HEADER)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS_BASE) $(PROFILE_CFLAGS.$(PROFILE)) \
	    -DIUI_FONT_UNITS_PER_EM=32.f $(addprefix -I,$(TEST_INCS) $(T)) \
	    -o $@ tests/vtext-scale.c $(filter src/%.c,$(LIB_SRCS-y)) -lm

# The same unit tests in the rgb565 profile, whose tree is built with
# CONFIG_PORT_SW_RGB565=y (configs/test_rgb565_defconfig)
check-unit-rgb565: check-unit
	@grep -q "CONFIG_PORT_SW_RGB565 1" $(CONFIG_HEADER) || \
	    { echo "check-unit-rgb565: PROFILE=$(PROFILE) is not an RGB565 build" >&2; exit 1; }

# Run Python headless tests (widget, interaction, MD3)
check-headless: $(T)/libiui.a
	@echo ""
	@echo "=== Running headless tests ==="
	@python3 scripts/headless-test.py --lib $(T)/libiui.a $(SANITIZE)
	@python3 scripts/test-headless-golden.py

# Visual regression: exact byte equality against tests/golden (canonical gate).
# Fails when tests/golden holds no PNG. See check-visual-tolerant for a relaxed
# comparison.
check-visual: $(T)/libiui.a
	@echo ""
	@echo "=== Running visual regression (exact) ==="
	@python3 scripts/headless-test.py --lib $(T)/libiui.a $(SANITIZE) --visual --exact

# Same scenes as check-visual, compared with the tolerance of --tolerant instead
# of byte equality. Diagnostic only; check-visual is the gate.
check-visual-tolerant: $(T)/libiui.a
	@echo ""
	@echo "=== Running visual regression (tolerant) ==="
	@python3 scripts/headless-test.py --lib $(T)/libiui.a $(SANITIZE) --visual --tolerant

# Regenerate tests/golden from the current software rasterizer
golden-update: $(T)/libiui.a
	@python3 scripts/headless-test.py --lib $(T)/libiui.a $(SANITIZE) --golden

# Dead-code scan: unused statics, macros, Kconfig symbols and public functions
check-dead: $(CONFIG_HEADER) $(NYANCAT_DATA)
	@echo "=== Scanning for dead code ==="
	@sh scripts/find-dead.sh $(T)
	@sh scripts/test-find-dead.sh

# Every capacity macro is in docs/capacity.md and every row has its test
check-capacity: $(T)/libiui.a
	@python3 scripts/check-capacity.py
	@CC='$(CC)' CFLAGS='$(CFLAGS) $(PROFILE_CFLAGS.$(PROFILE))' sh scripts/check-signature.sh $(T)

# The public function count stays within tests/api-budget.txt
check-api:
	@sh scripts/api-count.sh --check

# Every public function is in docs/api-map.md with an example, and the generated
# docs are current (the examples and recipes are compiled and run by check-unit);
# docs/config.md is current, docs/customization.md names every token, and the
# image sizes docs/mcu.md quotes agree with tests/size-budget.txt
check-docs:
	@python3 scripts/gen-api-map.py --check
	@python3 scripts/gen-config-doc.py --check
	@python3 scripts/test-check-size-doc.py
	@python3 scripts/test-size-cost.py
	@python3 scripts/check-size-doc.py

# Measure the flash and RAM cost of each module and feature (scripts/size-cost.py)
# into tests/size-cost.txt, which docs/config.md shows. Not part of check: the
# numbers depend on the toolchain, and check-docs reads only what this writes.
# SIZE_COST_ARGS=--toolchain host|arm picks the toolchain (default: arm if found).
size-cost:
	@python3 scripts/size-cost.py $(SIZE_COST_ARGS)

# docs/md3-coverage.md agrees with the public header, the spec DSL, the goldens
# and the tests it names
check-md3:
	@python3 scripts/md3-coverage.py

# Replay scripted input on every available port and compare the frames and the
# action logs (tests/replay, docs/replay.md). PARITY_REQUIRE="sdl2 wasm" makes a
# missing port a failure.
PARITY_REQUIRE ?=
# WebAssembly is replayed when emcc and node are installed: its programs are
# built in the wasm profile first (CC, AR and the flags named, so that those given here
# do not reach it). "wasm" in PARITY_REQUIRE makes their absence a failure. The
# Cortex-M4 firmware is replayed in QEMU when qemu-system-arm and the Arm
# compiler are installed, built the same way; "m4" makes their absence a failure.
check-parity: $(T)/libiui.a
	@if command -v emcc >/dev/null 2>&1 && command -v node >/dev/null 2>&1; then \
	    $(MAKE) -f mk/profile.mk PROFILE=wasm O=$(O) CC=emcc AR=emar CFLAGS= LDFLAGS= wasm-replay || exit 1; \
	fi
	@if command -v '$(QEMU)' >/dev/null 2>&1 && command -v $(MCU_CROSS)gcc >/dev/null 2>&1; then \
	    $(MAKE) -f mk/profile.mk PROFILE=mcu O=$(O) CC=$(MCU_CROSS)gcc AR=$(MCU_CROSS)ar CFLAGS= LDFLAGS= mcu-replay || exit 1; \
	fi
	@echo ""
	@echo "=== Running replay parity ==="
	@python3 scripts/test-check-parity.py
	@python3 scripts/check-parity.py --build-dir $(T) --cc '$(CC)' \
	    --cflags '$(CFLAGS) $(PROFILE_CFLAGS.$(PROFILE))' --require '$(PARITY_REQUIRE)' \
	    --wasm-dir $(O)/wasm --m4-dir $(O)/mcu --qemu '$(QEMU)' --m4-cc $(MCU_CROSS)gcc --size-tool $(MCU_CROSS)size
	@echo ""
	@echo "=== Failing an SDL2 texture ==="
	@SDL2_REQUIRE='$(findstring sdl2,$(PARITY_REQUIRE))' sh scripts/check-sdl2-texture.sh $(T) '$(CC)' '$(CFLAGS) $(PROFILE_CFLAGS.$(PROFILE))'

# The WebAssembly port in a headless Chromium (Playwright, see docs/replay.md):
# the replay scene presented on a canvas and compared with the headless port,
# and the example page through changes of the device pixel ratio. Skipped with
# a message when emcc, node, Playwright or its Chromium is missing;
# BROWSER_REQUIRE=1 makes that a failure.
BROWSER_REQUIRE ?=
# Both goals build the wasm tree themselves: given together, the browser check
# waits for the parity run
ifneq ($(filter check-parity,$(MAKECMDGOALS)),)
check-wasm-browser: | check-parity
endif
check-wasm-browser: $(T)/libiui.a
	@echo ""
	@echo "=== Presenting WebAssembly in a browser ==="
	@if command -v emcc >/dev/null 2>&1 && command -v node >/dev/null 2>&1; then \
	    $(MAKE) -f mk/profile.mk PROFILE=wasm O=$(O) CC=emcc AR=emar CFLAGS= LDFLAGS= wasm-browser || exit 1; \
	fi
	@python3 scripts/check-wasm-browser.py --wasm-dir $(O)/wasm --build-dir $(T) \
	    --cc '$(CC)' --cflags '$(CFLAGS) $(PROFILE_CFLAGS.$(PROFILE))' \
	    $(if $(BROWSER_REQUIRE),--require)

# The browser glue of assets/web/iui-wasm.js, run under node without a browser.
# Skipped with a message when node is not installed.
check-wasm-glue:
	@echo ""
	@echo "=== Running WebAssembly glue tests ==="
	@if command -v node >/dev/null 2>&1; then \
	    node tests/test-wasm-glue.js; \
	else \
	    echo "node not found: skipping the WebAssembly glue tests"; \
	fi

# Every source and test is in the module table, every module has its symbol
check-modules:
	@sh scripts/check-modules.sh

# The library and the unit tests build, and the tests pass, with each module off
# alone and with none; the library calls only the modules it lists as needs. Not
# part of check: it builds twelve libraries and test binaries.
check-module-matrix:
	@sh scripts/check-module-matrix.sh

# Every goal, profile and preset has a line in 'make help', and the reverse
check-help:
	@sh scripts/check-help.sh

# Each claim the README makes has a row in docs/claim-status.md
check-claim:
	@sh scripts/check-claim.sh
	@sh scripts/test-check-claim.sh

# The core needs no printf, fmod or soft-float double helpers (tiny preset)
check-syms:
	@sh scripts/check-syms.sh

# The workflow's change detection behaves, it names only scripts that exist, and
# actionlint accepts it
check-ci:
	@sh scripts/check-ci.sh

# The build rules of the WebAssembly port (export list, .wasm recipes, profile
# order under -j); the Emscripten part needs emcc
check-wasm-build:
	@sh scripts/check-wasm-build.sh

# A build tree is rebuilt when the compiler changes, and not otherwise
check-cc-stamp:
	@sh scripts/check-cc-stamp.sh

# The unit suite on the smallest and on the default-size capacity presets, each
# in its own tree (scripts/check-preset.sh). The '+' lets each build share the
# job slots of a parallel make.
CHECK_PRESETS ?= tiny desktop
check-preset-targets := $(addprefix check-preset-,$(CHECK_PRESETS))
check-presets: $(check-preset-targets)

# The per-preset goals belong to check-presets: give that one, not these
ifneq ($(strip $(CHECK_PRESETS)),)
$(check-preset-targets): check-preset-%:
	+@sh scripts/check-preset.sh $*
endif

# Optional: blended spans against pixman (libpixman-1-dev), not part of check
PIXMAN_CFLAGS := $(shell $(PKG_CONFIG) --cflags pixman-1 2>/dev/null)
PIXMAN_LIBS := $(shell $(PKG_CONFIG) --libs pixman-1 2>/dev/null)

ifeq ($(PIXMAN_LIBS),)
check-diff-pixman:
	@echo "check-diff-pixman: needs libpixman-1-dev" >&2; exit 1
else
$(eval $(call build-tree,$(T),pixman,$(T)/diff-pixman,tests/diff-pixman.c,$(PROFILE_CFLAGS.$(PROFILE)) $(PIXMAN_CFLAGS),include ports,$(PIXMAN_LIBS),,$(CONFIG_HEADER)))

check-diff-pixman: $(T)/diff-pixman
	@$(T)/diff-pixman
endif

# Combined check target: run all tests
check: check-unit check-headless check-dead check-capacity check-api check-docs check-md3 \
       check-modules check-claim check-syms check-help check-cc-stamp check-wasm-build check-ci check-parity \
       check-wasm-glue check-presets
	@echo ""
	@echo "=== All tests passed ==="

.PHONY: libiui_test check check-unit check-unit-rgb565 check-headless check-visual \
        check-visual-tolerant golden-update check-dead check-capacity \
        check-api check-docs check-md3 check-parity check-modules check-claim \
        check-syms check-help check-cc-stamp check-wasm-build check-ci check-module-matrix check-wasm-glue \
        size-cost check-presets $(check-preset-targets) check-diff-pixman
