# Modular build with Kconfig support
#
# This file dispatches goals and holds the tasks that need no build tree. A
# build goal runs in a sub-make (mk/profile.mk) for the profile it belongs to;
# mk/profiles.mk lists the profiles and their goals.

.DEFAULT_GOAL := all

O ?= .build
ifeq ($(O),)
    override O := .build
endif
V ?=
# PROFILE selects a profile only when given on the command line
ifneq ($(origin PROFILE),command line)
    override PROFILE :=
endif

# Running the scripts must not leave __pycache__ in the source tree
export PYTHONDONTWRITEBYTECODE := 1

ifneq ($(V),1)
    MAKEFLAGS += --no-print-directory
endif

include mk/mcu-toolchain.mk
include mk/profiles.mk
include mk/help.mk
include mk/kconfig.mk
include mk/ci.mk

ifneq ($(PROFILE),)
ifeq ($(filter $(PROFILE),$(PROFILES)),)
    $(error unknown profile '$(PROFILE)'; choose one of: $(PROFILES))
endif
endif

# Goals handled in this file; every other goal is a build goal
MD3_GENERATED := src/md3-flags-gen.inc src/md3-validate-gen.inc tests/test-md3-gen.inc
PRESET_GOALS := $(addsuffix _defconfig,$(PRESETS))
LOCAL_GOALS := $(MD3_GENERATED) config defconfig oldconfig savedefconfig clean distclean \
               clean-build indent check-comments install-hooks uninstall-hooks gen-md3 check-gen help $(CI_GOALS) $(PRESET_GOALS)
CONFIG_GOALS := config defconfig oldconfig $(PRESET_GOALS)

GOALS := $(or $(MAKECMDGOALS),all)
BUILD_GOALS := $(filter-out $(LOCAL_GOALS),$(GOALS))

# The profile of a goal: PROFILE=, else the profile that lists the goal or owns
# the path (<O>/<profile>/...), else default
goal-profile = $(or $(PROFILE),$(firstword \
    $(foreach p,$(PROFILES),$(if $(or $(filter $(1),$(PROFILE_GOALS.$(p))),$(filter $(O)/$(p)/%,$(1))),$(p))) \
    default))

# One sub-make per profile with all of its goals: two profiles never share a
# process, and one profile never builds twice.
define run-profile
.PHONY: profile.$(1)
profile.$(1): | $(KCONFIG_DIR)/kconfiglib.py $(filter $(CONFIG_GOALS) clean distclean clean-build,$(GOALS))
	@$$(MAKE) -f mk/profile.mk PROFILE=$(1) O=$(O) $(2)
endef

define forward-goal
.PHONY: $(1)
$(1): profile.$(2)
	@:
endef

RUN_PROFILES := $(sort $(foreach g,$(BUILD_GOALS),$(call goal-profile,$(g))))
$(foreach p,$(RUN_PROFILES),$(eval $(call run-profile,$(p),$(foreach g,$(BUILD_GOALS),$(if $(filter $(p),$(call goal-profile,$(g))),$(g))))))
# A profile that builds the tree of another one (PROFILE_BUILDS) waits for that
# one when both run: -j must not make two makes write the same tree
$(foreach p,$(RUN_PROFILES),$(foreach q,$(filter $(RUN_PROFILES),$(PROFILE_BUILDS.$(p))),$(eval profile.$(p): | profile.$(q))))

$(foreach g,$(BUILD_GOALS),$(eval $(call forward-goal,$(g),$(call goal-profile,$(g)))))

# Kconfig targets

# The configuration is .config; each build derives its iui_config.h from it.

config: $(KCONFIG_DIR)/menuconfig.py
	@python3 $(KCONFIG_DIR)/menuconfig.py $(KCONFIG)
	@echo "Configuration saved to .config"

# 'make defconfig' picks a preset from the toolchain: wasm when CC is emcc,
# else the SDL2 default when SDL2 is installed, else headless. 'make
# <name>_defconfig' writes .config from configs/<name>_defconfig.
DEFCONFIG_FILE = $(if $(findstring emcc,$(notdir $(firstword $(CC)))),configs/wasm_defconfig,$(if \
    $(shell pkg-config --exists sdl2 2>/dev/null && echo y),configs/defconfig,configs/headless_defconfig))

defconfig: $(KCONFIG_DIR)/defconfig.py
	@python3 $(KCONFIG_DIR)/defconfig.py --kconfig $(KCONFIG) $(DEFCONFIG_FILE)
	@echo "Default configuration applied: $(DEFCONFIG_FILE)"

define preset-rule
$(1)_defconfig: $$(KCONFIG_DIR)/defconfig.py
	@KCONFIG_CONFIG=.config.preset python3 $$(KCONFIG_DIR)/defconfig.py --kconfig $$(KCONFIG) configs/$(1)_defconfig
	@grep '^CONFIG_[A-Z0-9_]*=y$$$$' configs/$(1)_defconfig | while read -r line; do \
		grep -qx "$$$$line" .config.preset || { echo "$(1)_defconfig: $$$${line%=y} is not available here" >&2; rm -f .config.preset; exit 1; }; \
	done
	@mv -f .config.preset .config
	@echo "Preset $(1) applied: configs/$(1)_defconfig"
endef
$(foreach p,$(PRESETS),$(eval $(call preset-rule,$(p))))

oldconfig: $(KCONFIG_DIR)/oldconfig.py
	@python3 $(KCONFIG_DIR)/oldconfig.py $(KCONFIG)

savedefconfig: $(KCONFIG_DIR)/savedefconfig.py
	@python3 $(KCONFIG_DIR)/savedefconfig.py --kconfig $(KCONFIG) --out configs/defconfig
	@echo "Configuration saved to configs/defconfig"

# MD3 validation code generation from DSL. The three outputs are committed and
# no build rule depends on the DSL or the generator, so building never runs
# Python for them (an MCU build needs none), whatever the file times say, for
# example after a checkout. Regeneration is explicit:
#   make gen-md3    rewrite the outputs from src/md3-spec.dsl
#   make check-gen  fail if the outputs differ from what the generator writes;
#                   it compares the working tree, so CI runs it on a clean
#                   checkout
MD3_GEN_SCRIPT := scripts/gen-md3-validate.py
# Builds never write them: asking for one by name points at the goal that does
$(MD3_GENERATED):
	@echo "$@ is committed; run 'make gen-md3' to regenerate it" >&2; exit 1

.PHONY: gen-md3 check-gen
gen-md3:
	@echo "  GEN     MD3 validation (from DSL)"
	@python3 $(MD3_GEN_SCRIPT)

check-gen:
	@tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/libiui-check-gen.XXXXXX") || exit 1; \
	trap 'rm -rf "$$tmp"' EXIT; \
	python3 $(MD3_GEN_SCRIPT) --outdir "$$tmp" >/dev/null || exit 1; \
	rc=0; \
	for f in $(MD3_GENERATED); do \
		diff -u "$$f" "$$tmp/$$f" || rc=1; \
	done; \
	python3 scripts/gen-loading-contours.py --check || rc=1; \
	if [ $$rc -ne 0 ]; then \
		echo "check-gen: generated files are stale; run 'make gen-md3' or scripts/gen-loading-contours.py" >&2; \
		exit 1; \
	fi; \
	echo "check-gen: generated files are up to date"

# Prefer clang-format-20, the version CI checks with
CLANG_FORMAT ?= $(shell command -v clang-format-20 2>/dev/null || \
	echo clang-format)

# commentflow reflows C, header and shell comments (.clang-format sets
# ReflowComments: Never, so clang-format leaves them alone)
COMMENTFLOW ?= commentflow

# Comment blocks are wrapped to the column limit; run 'make indent' to fix
check-comments:
	@COMMENTFLOW=$(COMMENTFLOW) .ci/check-commentflow.sh

indent:
	@echo "Reflowing comments..."
	@COMMENTFLOW=$(COMMENTFLOW) .ci/check-commentflow.sh --write
	@echo "Formatting C source files..."
	@$(CLANG_FORMAT) -i include/*.h
	@$(CLANG_FORMAT) -i src/*.c src/*.h
	@$(CLANG_FORMAT) -i ports/*.c ports/*.h
	@$(CLANG_FORMAT) -i tests/*.c tests/*.h
	@$(CLANG_FORMAT) -i $(wildcard examples/*.c examples/*.h examples/engine/*.c examples/engine/*.h)
	@echo "Formatting Python scripts..."
	@case "$$(black --version 2>/dev/null)" in \
		"black, 26."* | "black 26."*) ;; \
		*) echo "black 26.x required for Python scripts" >&2; exit 1 ;; \
	esac
	@black -q $$(git ls-files '*.py')
	@echo "Done."

# Link scripts/git-pre-commit.sh as the pre-commit hook, or remove that link
install-hooks:
	@scripts/install-git-hooks.sh

uninstall-hooks:
	@scripts/install-git-hooks.sh --uninstall

# Remove the build tree of the default profile
clean-build:
	rm -rf $(O)/default

# Remove every profile's tree; the directory O itself may hold other things
clean: clean-build
	rm -rf $(addprefix $(O)/,$(filter-out default,$(PROFILES))) $(O)/headless \
	    $(O)/preset-* $(O)/syms-*
	-rmdir $(O) 2>/dev/null

# Also remove what earlier layouts left in the source tree
distclean: clean
	rm -rf $(KCONFIG_DIR)
	rm -f .config .config.old src/iui_config.h libiui.a libiui_example libiui_test

.PHONY: config defconfig oldconfig savedefconfig indent check-comments \
        install-hooks uninstall-hooks clean distclean clean-build gen-md3 check-gen $(PRESET_GOALS)
