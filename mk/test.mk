# mk/test.mk - Unit tests, headless harness and the checks that run on the
# test configuration (profiles test and asan)

# ============================================================================
# Test Suite Sources
# ============================================================================

# Core tests (always included)
TEST_SRCS := \
    tests/common.c \
    tests/test-init.c \
    tests/test-memory.c \
    tests/test-format.c \
    tests/test-layout.c \
    tests/test-box.c \
    tests/test-theme.c \
    tests/test-state.c \
    tests/test-demo.c \
    tests/test-examples.c \
    tests/test-clip.c \
    tests/test-tracking.c \
    tests/test-overflow.c \
    tests/test-vector.c \
    tests/test-blend.c \
    tests/test-core.c \
    tests/test-port.c \
    tests/test-api-examples.c \
    tests/test-replay.c \
    tests/replay.c \
    tests/replay-scene.c \
    tests/replay-headless.c \
    tests/main.c

# Module-dependent tests
TEST_SRCS-y :=
TEST_SRCS-$(CONFIG_MODULE_BASIC)         += tests/test-widget.c tests/test-slider.c
TEST_SRCS-$(CONFIG_MODULE_INPUT)         += tests/test-input.c
TEST_SRCS-$(CONFIG_MODULE_CONTAINER)     += tests/test-component.c tests/test-scroll.c tests/test-bottomsheet.c
TEST_SRCS-$(CONFIG_MODULE_SELECTION)     += tests/test-chip.c
TEST_SRCS-$(CONFIG_MODULE_OVERLAY)       += tests/test-modal.c
TEST_SRCS-$(CONFIG_MODULE_NAVIGATION)    += tests/test-navigation.c

# Feature-dependent tests
TEST_SRCS-$(CONFIG_FEATURE_ACCESSIBILITY) += tests/test-spec.c
TEST_SRCS-$(CONFIG_FEATURE_FOCUS)        += tests/test-focus.c

# Combine all test sources
TEST_SRCS += $(TEST_SRCS-y)

TEST_INCS := include src tests ports externals examples
SANITIZE := $(if $(findstring -fsanitize,$(PROFILE_CFLAGS.$(PROFILE))),--sanitize)

# Every demo plus the template, without the application's main.c: tests/main.c
# is the entry point of the unit test binary.
TEST_EXAMPLE_SRCS := $(filter-out examples/main.c,$(EXAMPLE_SRCS-y)) examples/_template.c

# Library with the headless port: linked into libiui_test and archived for the
# Python harness
$(eval $(call build-tree,$(T),lib,$(T)/libiui.a,$(LIB_SRCS-y),$(PROFILE_CFLAGS.$(PROFILE)),$(TEST_INCS),,,$(CONFIG_HEADER)))

$(eval $(call build-tree,$(T),test,$(T)/libiui_test,$(TEST_SRCS) $(TEST_EXAMPLE_SRCS),$(PROFILE_CFLAGS.$(PROFILE)),$(TEST_INCS),,$($(T)/lib.objs),$(CONFIG_HEADER) $(NYANCAT_DATA)))

libiui_test: $(T)/libiui_test
	@:

# Run C unit tests
check-unit: $(T)/libiui_test
	@echo "=== Running C unit tests ==="
	@$(T)/libiui_test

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

# Every capacity macro is in docs/capacity.md and every row has its test
check-capacity:
	@python3 scripts/check-capacity.py

# The public function count stays within tests/api-budget.txt
check-api:
	@sh scripts/api-count.sh --check

# Every public function is in docs/api-map.md with an example, and the generated
# docs are current (the examples are compiled and run by check-unit)
check-docs:
	@python3 scripts/gen-api-map.py --check

# Replay scripted input on every available port and compare the frames and the
# action logs (tests/replay, docs/replay.md). PARITY_REQUIRE="sdl2" makes a
# missing port a failure.
PARITY_REQUIRE ?=
check-parity: $(T)/libiui.a
	@echo ""
	@echo "=== Running replay parity ==="
	@python3 scripts/test-check-parity.py
	@python3 scripts/check-parity.py --build-dir $(T) --cc '$(CC)' \
	    --cflags '$(CFLAGS) $(PROFILE_CFLAGS.$(PROFILE))' --require '$(PARITY_REQUIRE)'

# Combined check target: run all tests
check: check-unit check-headless check-dead check-capacity check-api check-docs \
        check-parity
	@echo ""
	@echo "=== All tests passed ==="

.PHONY: libiui_test check check-unit check-headless check-visual \
        check-visual-tolerant golden-update check-dead check-capacity \
        check-api check-docs check-parity
