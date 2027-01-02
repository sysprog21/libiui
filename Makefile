# Modular build with Kconfig support

.DEFAULT_GOAL := all

# Load configuration (safe include for unconfigured builds)
-include .config

# Configuration validation

# Goals handled by mk/test.mk (they generate their own config). Add new test
# goals here only; CONFIG_TARGETS, .PHONY and the test config filter use it.
TEST_GOALS := check check-unit check-headless check-visual check-visual-tolerant golden-update \
              check-dead check-gen check-capacity check-api check-docs libiui_test .build/test/libiui.a bench

# Targets that don't require .config
# The test targets generate their own configuration under .build/test.
CONFIG_TARGETS := config defconfig oldconfig savedefconfig clean distclean indent \
                  $(TEST_GOALS) gen-md3

# Targets that generate .config (skip validation if these are in goals)
CONFIG_GENERATORS := config defconfig oldconfig

# Require .config if ANY build target is requested, unless a config generator is also present
# This allows: 'make defconfig all' to work (defconfig creates .config before all runs)
BUILD_GOALS := $(filter-out $(CONFIG_TARGETS),$(MAKECMDGOALS))
HAS_CONFIG_GEN := $(filter $(CONFIG_GENERATORS),$(MAKECMDGOALS))
ifneq ($(BUILD_GOALS),)
ifeq ($(HAS_CONFIG_GEN),)
ifneq "$(CONFIG_CONFIGURED)" "y"
    $(info )
    $(info *** Configuration file ".config" not found!)
    $(info *** Please run 'make config' or 'make defconfig' first.)
    $(info )
    $(error Configuration required)
endif
endif
endif

# Check if src/iui_config.h exists when building (after .config check passes)
ifeq ($(wildcard src/iui_config.h),)
  ifneq ($(BUILD_GOALS),)
    ifeq ($(HAS_CONFIG_GEN),)
      $(info )
      $(info *** Header file "src/iui_config.h" not found!)
      $(info *** Please run 'make config' or 'make defconfig' first to generate it.)
      $(info )
      $(error Missing configuration header)
    endif
  endif
endif

# Include build framework
# test.mk comes first: its test-mode overrides decide the toolchain.
include mk/test.mk
include mk/toolchain.mk
include mk/deps.mk

# Core Library

target.a-y := libiui.a

libiui.a_includes-y := include src
libiui.a_cflags-y :=
libiui.a_depends-y := $(MD3_GENERATED)

# Core modules (always included)
# icons.c is shared by nearly every widget module; unused objects are not
# pulled from the static archive at link time, so it costs nothing to keep.
# modal.c holds the modal owner stack that the frame hooks in layout.c and
# every overlay (menus, dialogs, sheets, drawers, pickers) rely on.
libiui.a_files-y := \
    src/core.c \
    src/event.c \
    src/layout.c \
    src/draw.c \
    src/edit.c \
    src/font.c \
    src/icons.c \
    src/modal.c

# Optional modules based on config
libiui.a_files-$(CONFIG_MODULE_BASIC)     += src/basic.c
libiui.a_files-$(CONFIG_MODULE_INPUT)     += src/input.c
libiui.a_files-$(CONFIG_MODULE_CONTAINER) += src/container.c
libiui.a_files-$(CONFIG_MODULE_LIST)      += src/list.c
# Compound widget modules (functional grouping)
libiui.a_files-$(CONFIG_MODULE_NAVIGATION) += src/appbar.c src/tabs.c src/navigation.c
libiui.a_files-$(CONFIG_MODULE_OVERLAY)    += src/menu.c src/dialog.c
libiui.a_files-$(CONFIG_MODULE_SELECTION)  += src/chips.c
libiui.a_files-$(CONFIG_MODULE_PICKER)     += src/pickers.c
libiui.a_files-$(CONFIG_MODULE_SEARCH)     += src/searchbar.c
libiui.a_files-$(CONFIG_MODULE_ACTION)     += src/fab.c

# Backend Selection

PORT := none
TARGET_LIBS :=
GLOBAL_EXTRA_CFLAGS :=

ifeq ($(CONFIG_PORT_SDL2),y)
    PORT := sdl2
    libiui.a_files-y += ports/sdl2.c
    libiui.a_cflags-y += $(call dep,cflags,sdl2)
    TARGET_LIBS += $(call dep,libs,sdl2)
    # Export SDL2 cflags globally for the example application
    GLOBAL_EXTRA_CFLAGS += $(call dep,cflags,sdl2)
endif

ifeq ($(CONFIG_PORT_HEADLESS),y)
    PORT := headless
    libiui.a_files-y += ports/headless.c
endif

# Pure WebAssembly backend (no SDL dependency)
ifeq ($(CONFIG_PORT_WASM),y)
    PORT := wasm
    libiui.a_files-y += ports/wasm.c
    # Emscripten size optimization
    libiui.a_cflags-$(CC_IS_EMCC) += -Oz
endif

# Emscripten base flags (PORT_WASM only - SDL2+Emscripten not supported)
ifeq ($(CC_IS_EMCC),1)
    TARGET_LIBS += -sWASM=1 -sINITIAL_MEMORY=33554432
endif

# Demo Application

# Nyancat animation data is generated from upstream when the demo is enabled
ifeq ($(CONFIG_DEMO_NYANCAT),y)
NYANCAT_DATA := examples/nyancat-data.h
$(NYANCAT_DATA):
	@echo "  GEN     $@"
	@python3 scripts/gen-nyancat-data.py -o $@
endif

# MD3 validation code generation from DSL
MD3_GEN_FLAGS := src/md3-flags-gen.inc
MD3_GEN_HEADER := src/md3-validate-gen.inc
MD3_GEN_TESTS := tests/test-md3-gen.inc
MD3_DSL := src/md3-spec.dsl
MD3_GEN_SCRIPT := scripts/gen-md3-validate.py
MD3_GENERATED := $(MD3_GEN_FLAGS) $(MD3_GEN_HEADER) $(MD3_GEN_TESTS)

.PHONY: gen-md3 check-gen
# Always regenerate, even when the outputs look newer than the DSL.
gen-md3:
	$(md3-gen)

# Regenerate into a scratch tree and diff against the committed outputs.
# The outputs stay committed so MCU builds need no Python.
check-gen:
	@tmp=$$(mktemp -d) || exit 1; \
	trap 'rm -rf "$$tmp"' EXIT; \
	python3 $(MD3_GEN_SCRIPT) --outdir "$$tmp" >/dev/null || exit 1; \
	rc=0; \
	for f in $(MD3_GENERATED); do \
		diff -u "$$f" "$$tmp/$$f" || rc=1; \
	done; \
	if [ $$rc -ne 0 ]; then \
		echo "check-gen: generated files are stale; run 'make gen-md3'" >&2; \
		exit 1; \
	fi; \
	echo "check-gen: generated files are up to date"

define md3-gen
@echo "  GEN     MD3 validation (from DSL)"
@python3 $(MD3_GEN_SCRIPT)
endef

# One generator run writes all three files. GNU Make 4.3 and later know that
# from a grouped target; older ones run the recipe once per stale file, which
# is safe because the generator replaces each file atomically.
ifneq ($(filter grouped-target,$(.FEATURES)),)
$(MD3_GENERATED) &: $(MD3_DSL) $(MD3_GEN_SCRIPT)
	$(md3-gen)
else
$(MD3_GENERATED): $(MD3_DSL) $(MD3_GEN_SCRIPT)
	$(md3-gen)
endif

ifeq ($(CONFIG_DEMO_EXAMPLE),y)
    target-y += libiui_example

    # The app shell and the registry; each demo is one file, compiled when
    # its Kconfig symbol is on. Keep in step with examples/demo-list.def.
    libiui_example_files-y := \
        examples/main.c \
        examples/registry.c \
        examples/panel.c \
        examples/overlays.c \
        examples/components.c \
        examples/components-tabs.c \
        examples/textfield.c \
        examples/appbar.c \
        examples/navigation.c
    libiui_example_files-$(CONFIG_MODULE_LIST) += examples/lists.c
    libiui_example_files-$(CONFIG_DEMO_CALCULATOR) += examples/calculator.c
    libiui_example_files-$(CONFIG_DEMO_CLOCK) += examples/clock.c
    libiui_example_files-$(CONFIG_DEMO_VECTOR) += examples/vector.c
    libiui_example_files-$(CONFIG_DEMO_NYANCAT) += examples/nyancat.c
    libiui_example_files-$(CONFIG_DEMO_THEME) += examples/theme.c
    libiui_example_files-$(CONFIG_DEMO_MOTION) += examples/motion.c
    libiui_example_files-$(CONFIG_DEMO_ACCESSIBILITY) += examples/accessibility.c
    libiui_example_files-$(CONFIG_DEMO_FONT_EDITOR) += \
        examples/font-editor.c examples/font-editor-glyph.c \
        examples/font-editor-draw.c
    libiui_example_files-$(CONFIG_DEMO_PIXELWALL) += \
        examples/pixelwall.c examples/pixelwall-snake.c \
        examples/pixelwall-pong.c examples/pixelwall-tetris.c \
        examples/pixelwall-invaders.c examples/pixelwall-pacman.c
    libiui_example_files-$(CONFIG_DEMO_FORTHSALON) += \
        examples/forthsalon.c examples/forthsalon-compile.c \
        examples/forthsalon-vm.c
    libiui_example_includes-y := include ports externals examples
    libiui_example_depends-y := libiui.a $(NYANCAT_DATA)
    libiui_example_ldflags-y := libiui.a $(TARGET_LIBS)

    # Backend-specific flags for example
    ifeq ($(CONFIG_PORT_SDL2),y)
        libiui_example_cflags-y := $(call dep,cflags,sdl2)
    endif

    # Emscripten-specific linker flags for WebAssembly
    ifeq ($(CC_IS_EMCC),1)
        libiui_example_cflags-y += -Oz
        libiui_example_ldflags-y += \
            -sEXPORTED_FUNCTIONS='["_main","_iui_wasm_mouse_motion","_iui_wasm_mouse_button","_iui_wasm_scroll","_iui_wasm_key","_iui_wasm_char","_iui_wasm_get_width","_iui_wasm_get_height","_iui_wasm_shutdown"]' \
            -sALLOW_MEMORY_GROWTH=1 \
            -sASYNCIFY
    endif
endif

# Set generated file prerequisites for compilation rules
PREREQ_GENERATED := $(MD3_GENERATED)

# Include generic build rules
include mk/common.mk

# Kconfig targets

KCONFIG_DIR := tools/kconfig
KCONFIG := configs/Kconfig
CONFIG_HEADER := src/iui_config.h

# Kconfig tool source (kconfiglib)
KCONFIGLIB_REPO := https://github.com/sysprog21/Kconfiglib

# Download and setup Kconfig tools if missing
$(KCONFIG_DIR)/kconfiglib.py:
	@echo "  CLONE   Kconfiglib"
	@git clone --depth=1 -q $(KCONFIGLIB_REPO) $(KCONFIG_DIR)
	@echo "Kconfig tools installed to $(KCONFIG_DIR)"

# Ensure all Kconfig tools exist
$(KCONFIG_DIR)/menuconfig.py $(KCONFIG_DIR)/defconfig.py $(KCONFIG_DIR)/genconfig.py \
$(KCONFIG_DIR)/oldconfig.py $(KCONFIG_DIR)/savedefconfig.py: $(KCONFIG_DIR)/kconfiglib.py

# Detect library availability for Kconfig
export HAVE_SDL2 := $(call pkg-exists,sdl2)

config: $(KCONFIG_DIR)/menuconfig.py
	@python3 $(KCONFIG_DIR)/menuconfig.py $(KCONFIG)
	@python3 $(KCONFIG_DIR)/genconfig.py --header-path $(CONFIG_HEADER) $(KCONFIG)
	@echo "Configuration saved to .config and $(CONFIG_HEADER)"

defconfig: $(KCONFIG_DIR)/defconfig.py
	@python3 $(KCONFIG_DIR)/defconfig.py --kconfig $(KCONFIG) configs/defconfig
	@python3 $(KCONFIG_DIR)/genconfig.py --header-path $(CONFIG_HEADER) $(KCONFIG)
	@echo "Default configuration applied (SDL2, all features)"
ifneq ($(BUILD_GOALS),)
	@echo "Rebuilding with new configuration..."
	@$(MAKE) $(BUILD_GOALS)
endif

oldconfig: $(KCONFIG_DIR)/oldconfig.py
	@python3 $(KCONFIG_DIR)/oldconfig.py $(KCONFIG)
	@python3 $(KCONFIG_DIR)/genconfig.py --header-path $(CONFIG_HEADER) $(KCONFIG)

savedefconfig: $(KCONFIG_DIR)/savedefconfig.py
	@python3 $(KCONFIG_DIR)/savedefconfig.py --kconfig $(KCONFIG) --out configs/defconfig
	@echo "Configuration saved to configs/defconfig"

# ============================================================================
# Standard targets
# ============================================================================

# Check if configuration header exists before building
config-checked:
	@if [ ! -f src/iui_config.h ]; then \
		echo ""; \
		echo "*** Header file \"src/iui_config.h\" not found!"; \
		echo "*** Please run 'make config' or 'make defconfig' first to generate it."; \
		echo ""; \
		exit 1; \
	fi

# When config generator handles BUILD_GOALS via recursive make, skip here
ifneq ($(HAS_CONFIG_GEN),)
ifneq ($(BUILD_GOALS),)
all: config-checked
	@: # Already built by recursive make in config generator
else
all: config-checked $(target.a-y) $(target-y)
	@echo "Build complete: $(target.a-y) $(target-y)"
endif
else
all: config-checked $(target.a-y) $(target-y)
	@echo "Build complete: $(target.a-y) $(target-y)"
endif

# Explicit dependency: nyancat.o requires nyancat-data.h if enabled
ifdef NYANCAT_DATA
$(BUILD_DIR)/examples/nyancat.o: $(NYANCAT_DATA)
endif

# Test target (built on demand, via 'make check')
# Rules defined in mk/test.mk, evaluated here after BUILD_DIR is set

$(eval $(TEST_RULES))

# Prefer clang-format-20, the version CI checks with
CLANG_FORMAT ?= $(shell command -v clang-format-20 2>/dev/null || \
	echo clang-format)

indent:
	@echo "Formatting C source files..."
	@$(CLANG_FORMAT) -i include/*.h
	@$(CLANG_FORMAT) -i src/*.c src/*.h
	@$(CLANG_FORMAT) -i ports/*.c ports/*.h
	@$(CLANG_FORMAT) -i tests/*.c tests/*.h
	@$(CLANG_FORMAT) -i $(filter-out examples/nyancat-data.h,$(wildcard examples/*.c examples/*.h))
	@echo "Formatting Python scripts..."
	@case "$$(black --version 2>/dev/null)" in \
		"black, 26."* | "black 26."*) ;; \
		*) echo "black 26.x required for Python scripts" >&2; exit 1 ;; \
	esac
	@black -q $$(git ls-files '*.py')
	@echo "Done."

clean: clean-build
	rm -rf .build/test .build/bench
	rm -f libiui_test
	rm -f src/*.o tests/*.o ports/*.o examples/*.o

distclean: clean
	rm -f .config $(CONFIG_HEADER) libiui.a libiui_example libiui_test
	rm -f examples/nyancat-data.h
	rm -rf $(KCONFIG_DIR)

# WebAssembly Installation Target

.PHONY: wasm-install
wasm-install:
	@if [ "$(CC_IS_EMCC)" = "1" ]; then \
		echo "Installing WebAssembly files to assets/web/..."; \
		if [ ! -f libiui_example ] || [ ! -f libiui_example.wasm ]; then \
			echo "Error: WASM build artifacts not found"; \
			echo "Expected: libiui_example and libiui_example.wasm"; \
			exit 1; \
		fi; \
		mkdir -p assets/web; \
		cp -f libiui_example assets/web/libiui_example.js; \
		cp -f libiui_example.wasm assets/web/; \
		echo ""; \
		echo "WebAssembly build installed to assets/web/"; \
		echo "To test, run:"; \
		echo "  \033[1;34mpython3 scripts/serve-wasm.py\033[0m"; \
		echo "Then open http://localhost:8000 in your browser."; \
	else \
		echo "wasm-install requires Emscripten toolchain."; \
		echo "Build with: make"; \
	fi

# Add wasm-install as post-build step for Emscripten
# wasm-install depends on the actual build targets to avoid race conditions
ifeq ($(CC_IS_EMCC), 1)
wasm-install: $(target-y)
all: wasm-install
endif

.PHONY: all config defconfig oldconfig savedefconfig \
        $(filter-out libiui_test .build/test/libiui.a,$(TEST_GOALS)) indent clean distclean gen-md3 wasm-install
