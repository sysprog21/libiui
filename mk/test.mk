# Test build rules for libiui
# Builds and runs the test suite independently of user .config
# Tests use isolated build directory (.build/test) and do NOT produce libiui.a
# to avoid interference with port-specific builds.

# ============================================================================
# Test-mode override: enable ALL modules regardless of .config
# This ensures 'make check' tests the complete API surface
# ============================================================================

ifneq ($(filter $(TEST_GOALS),$(MAKECMDGOALS)),)
    # Force all modules enabled for comprehensive testing
    CONFIG_MODULE_BASIC := y
    CONFIG_MODULE_INPUT := y
    CONFIG_MODULE_CONTAINER := y
    CONFIG_MODULE_NAVIGATION := y
    CONFIG_MODULE_OVERLAY := y
    CONFIG_MODULE_SELECTION := y
    CONFIG_MODULE_PICKER := y
    CONFIG_MODULE_SEARCH := y
    CONFIG_MODULE_ACTION := y
    CONFIG_MODULE_LIST := y
    CONFIG_FEATURE_ACCESSIBILITY := y
    CONFIG_FEATURE_FOCUS := y
    CONFIG_PORT_HEADLESS := y
    # Tests run natively on the headless port: ignore the configured display
    # backend, so a WebAssembly .config does not switch CC to emcc.
    CONFIG_PORT_SDL2 :=
    CONFIG_PORT_WASM :=
    # Build every demo, so each one is compiled and smoke-tested
    CONFIG_DEMO_EXAMPLE := y
    CONFIG_DEMO_CALCULATOR := y
    CONFIG_DEMO_CLOCK := y
    CONFIG_DEMO_VECTOR := y
    CONFIG_DEMO_NYANCAT := y
    CONFIG_DEMO_MOTION := y
    CONFIG_DEMO_ACCESSIBILITY := y
    CONFIG_DEMO_FONT_EDITOR := y
    CONFIG_DEMO_THEME := y
    CONFIG_DEMO_PIXELWALL := y
    CONFIG_DEMO_FORTHSALON := y
    CONFIG_CONFIGURED := y

    # Use isolated build directory for tests
    TEST_BUILD_DIR := .build/test
    TEST_CONFIG_HEADER := $(TEST_BUILD_DIR)/iui_config.h
    BENCH_BUILD_DIR := .build/bench
endif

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
    tests/main.c

# Module-dependent tests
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

# ============================================================================
# Test Build Rules (uses isolated TEST_BUILD_DIR)
# ============================================================================

# Benchmark object rule for the sources in directory $(1)
define BENCH_OBJ_RULE
$$(BENCH_BUILD_DIR)/%.o: $(1)/%.c $$(TEST_CONFIG_HEADER) $$(BENCH_BUILD_DIR)/cc-flags | $$(BENCH_BUILD_DIR) $$(MD3_GENERATED)
	@echo "  CC      $$< (bench)"
	$$(Q)$$(CC) $$(CFLAGS) -MMD -MP -MF $$(BENCH_BUILD_DIR)/$$(notdir $$*).d \
	    -DBENCH_BUILD_CFLAGS='"$$(CFLAGS)"' \
	    -I$$(TEST_BUILD_DIR) -Iinclude -Isrc -Itests -Iports -c -o $$@ $$<
endef

# These rules are evaluated after common.mk sets BUILD_DIR
define TEST_RULES

# Create isolated test build directory
$$(TEST_BUILD_DIR):
	@mkdir -p $$@

# Library object files for test build
# Reuses libiui.a_files-y from Makefile for src/ files, but forces headless port
LIBIUI_TEST_OBJS := $$(patsubst src/%.c,$$(TEST_BUILD_DIR)/%.o,$$(filter src/%.c,$$(libiui.a_files-y)))
LIBIUI_TEST_OBJS += $$(TEST_BUILD_DIR)/headless.o

# Test object files
TEST_OBJS := $$(patsubst tests/%.c,$$(TEST_BUILD_DIR)/%.o,$$(TEST_SRCS))

# Example application: every demo plus the template, without its main.c
# (tests/main.c is the entry point), built in $(TEST_BUILD_DIR)/examples
EXAMPLE_TEST_SRCS := $$(filter-out examples/main.c,$$(libiui_example_files-y)) examples/_template.c
EXAMPLE_TEST_OBJS := $$(patsubst examples/%.c,$$(TEST_BUILD_DIR)/examples/%.o,$$(EXAMPLE_TEST_SRCS))

# Generate test config header into isolated build directory
# This avoids conflicts with user's src/iui_config.h from their .config.
# Regenerate when the Kconfig schema or the default configuration changes.
$$(TEST_CONFIG_HEADER): $$(KCONFIG) configs/defconfig $$(KCONFIG_DIR)/defconfig.py $$(KCONFIG_DIR)/genconfig.py | $$(TEST_BUILD_DIR)
	@echo "  GEN     $$@ (test configuration)"
	@KCONFIG_CONFIG=.config.test python3 $$(KCONFIG_DIR)/defconfig.py --kconfig $$(KCONFIG) configs/defconfig
	@KCONFIG_CONFIG=.config.test python3 $$(KCONFIG_DIR)/genconfig.py --header-path $$@ $$(KCONFIG)
	@rm -f .config.test

# Compile rules for test build directory (isolated from main build)
# -I$$(TEST_BUILD_DIR) first ensures test config header takes priority
# -DIUI_MD3_RUNTIME_VALIDATION enables runtime validation of rendered dimensions
TEST_CFLAGS := $$(CFLAGS) -DIUI_MD3_RUNTIME_VALIDATION

$$(TEST_BUILD_DIR)/%.o: src/%.c $$(TEST_CONFIG_HEADER) | $$(TEST_BUILD_DIR) $$(MD3_GENERATED)
	@echo "  CC      $$< (test)"
	$$(Q)$$(CC) $$(TEST_CFLAGS) -MMD -MP -MF $$(TEST_BUILD_DIR)/$$(notdir $$*).d \
	    -I$$(TEST_BUILD_DIR) -Iinclude -Isrc -Itests -Iports -Iexternals \
	    -c -o $$@ $$<

$$(TEST_BUILD_DIR)/%.o: ports/%.c $$(TEST_CONFIG_HEADER) | $$(TEST_BUILD_DIR) $$(MD3_GENERATED)
	@echo "  CC      $$< (test)"
	$$(Q)$$(CC) $$(TEST_CFLAGS) -MMD -MP -MF $$(TEST_BUILD_DIR)/$$(notdir $$*).d \
	    -I$$(TEST_BUILD_DIR) -Iinclude -Isrc -Itests -Iports -Iexternals \
	    -c -o $$@ $$<

$$(TEST_BUILD_DIR)/%.o: tests/%.c $$(TEST_CONFIG_HEADER) | $$(TEST_BUILD_DIR) $$(MD3_GENERATED)
	@echo "  CC      $$< (test)"
	$$(Q)$$(CC) $$(TEST_CFLAGS) -MMD -MP -MF $$(TEST_BUILD_DIR)/$$(notdir $$*).d \
	    -I$$(TEST_BUILD_DIR) -Iinclude -Isrc -Itests -Iports -Iexternals \
	    -c -o $$@ $$<

$$(TEST_BUILD_DIR)/examples:
	@mkdir -p $$@

$$(TEST_BUILD_DIR)/examples/%.o: examples/%.c $$(TEST_CONFIG_HEADER) $$(NYANCAT_DATA) | $$(TEST_BUILD_DIR)/examples $$(MD3_GENERATED)
	@echo "  CC      $$< (test)"
	$$(Q)$$(CC) $$(TEST_CFLAGS) -MMD -MP -MF $$(TEST_BUILD_DIR)/examples/$$(notdir $$*).d \
	    -I$$(TEST_BUILD_DIR) -Iinclude -Isrc -Itests -Iports -Iexternals -Iexamples \
	    -c -o $$@ $$<

# Link test executable directly from objects (no libiui.a produced)
libiui_test: $$(TEST_CONFIG_HEADER) $$(MD3_GENERATED) $$(LIBIUI_TEST_OBJS) $$(TEST_OBJS) $$(EXAMPLE_TEST_OBJS)
	@echo "  LD      $$@"
	$$(Q)$$(CC) $$(CFLAGS) -o $$@ $$(LIBIUI_TEST_OBJS) $$(TEST_OBJS) $$(EXAMPLE_TEST_OBJS) $$(LDFLAGS)

# Build libiui.a with headless port for Python test harness
# Uses same test config as libiui_test for consistency
$$(TEST_BUILD_DIR)/libiui.a: $$(LIBIUI_TEST_OBJS)
	@echo "  AR      $$@"
	$$(Q)$$(AR) rcs $$@ $$^

# Run C unit tests
check-unit: libiui_test
	@echo "=== Running C unit tests ==="
	@./libiui_test

# Run Python headless tests (widget, interaction, MD3)
check-headless: $$(TEST_BUILD_DIR)/libiui.a
	@echo ""
	@echo "=== Running headless tests ==="
	@python3 scripts/headless-test.py --lib $$(TEST_BUILD_DIR)/libiui.a
	@python3 scripts/test-headless-golden.py

# Visual regression: exact byte equality against tests/golden (canonical gate).
# Fails when tests/golden holds no PNG. See check-visual-tolerant for a relaxed
# comparison.
check-visual: $$(TEST_BUILD_DIR)/libiui.a
	@echo ""
	@echo "=== Running visual regression (exact) ==="
	@python3 scripts/headless-test.py --lib $$(TEST_BUILD_DIR)/libiui.a --visual --exact

# Same scenes as check-visual, compared with the tolerance of --tolerant instead
# of byte equality. Diagnostic only; check-visual is the gate.
check-visual-tolerant: $$(TEST_BUILD_DIR)/libiui.a
	@echo ""
	@echo "=== Running visual regression (tolerant) ==="
	@python3 scripts/headless-test.py --lib $$(TEST_BUILD_DIR)/libiui.a --visual --tolerant

# Regenerate tests/golden from the current software rasterizer
golden-update: $$(TEST_BUILD_DIR)/libiui.a
	@python3 scripts/headless-test.py --lib $$(TEST_BUILD_DIR)/libiui.a --golden

# Dead-code scan: unused statics, macros, Kconfig symbols and public functions
check-dead: $$(TEST_CONFIG_HEADER) $$(MD3_GENERATED) $$(NYANCAT_DATA)
	@echo "=== Scanning for dead code ==="
	@sh scripts/find-dead.sh $$(TEST_BUILD_DIR)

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

# Combined check target: run all tests
check: check-unit check-headless check-dead check-capacity check-api check-docs
	@echo ""
	@echo "=== All tests passed ==="

# Benchmarks (via 'make bench'): bench-render on a simulated backend and
# bench-raster on the software rasterizer. It shares the test configuration
# but is built without -DIUI_MD3_RUNTIME_VALIDATION, whose per-widget tracking
# would be timed along with the library.
$$(BENCH_BUILD_DIR):
	@mkdir -p $$@

# Rebuild the benchmark objects when the compiler or its flags change, so the
# flags bench-raster prints are those of the code that is timed
$$(BENCH_BUILD_DIR)/cc-flags: FORCE | $$(BENCH_BUILD_DIR)
	@printf '%s\n' '$$(CC) $$(CFLAGS)' | cmp -s - $$@ || \
	    printf '%s\n' '$$(CC) $$(CFLAGS)' > $$@

FORCE:

BENCH_OBJS := $$(patsubst src/%.c,$$(BENCH_BUILD_DIR)/%.o,$$(filter src/%.c,$$(libiui.a_files-y)))
BENCH_SCENE_OBJS := $$(BENCH_BUILD_DIR)/bench-scenes.o
BENCH_RENDER_OBJS := $$(BENCH_OBJS) $$(BENCH_SCENE_OBJS) $$(BENCH_BUILD_DIR)/bench-render.o
BENCH_RASTER_OBJS := $$(BENCH_OBJS) $$(BENCH_SCENE_OBJS) $$(BENCH_BUILD_DIR)/bench-raster.o

$$(foreach dir,src tests,$$(eval $$(call BENCH_OBJ_RULE,$$(dir))))

$$(BENCH_BUILD_DIR)/bench-render: $$(BENCH_RENDER_OBJS)
	@echo "  LD      $$@"
	$$(Q)$$(CC) $$(CFLAGS) -o $$@ $$^ $$(LDFLAGS)

$$(BENCH_BUILD_DIR)/bench-raster: $$(BENCH_RASTER_OBJS)
	@echo "  LD      $$@"
	$$(Q)$$(CC) $$(CFLAGS) -o $$@ $$^ $$(LDFLAGS)

bench: $$(BENCH_BUILD_DIR)/bench-render $$(BENCH_BUILD_DIR)/bench-raster
	@$$(BENCH_BUILD_DIR)/bench-render
	@$$(BENCH_BUILD_DIR)/bench-raster

# Include test and benchmark dependency files
-include $$(wildcard $$(TEST_BUILD_DIR)/*.d $$(TEST_BUILD_DIR)/examples/*.d)
-include $$(wildcard $$(BENCH_BUILD_DIR)/*.d)

endef
