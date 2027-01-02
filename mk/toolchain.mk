# mk/toolchain.mk - Compiler and toolchain detection
#
# Auto-selects Emscripten when CONFIG_PORT_WASM is enabled in .config.
# After running 'make wasmconfig' or selecting WASM in 'make config',
# simply run 'make' without needing 'CC=emcc make'.

ifndef _MK_TOOLCHAIN_INCLUDED
_MK_TOOLCHAIN_INCLUDED := 1

# Cross-compilation support
CROSS_COMPILE ?=
SYSROOT ?=

# ============================================================================
# Auto-select Emscripten when CONFIG_PORT_WASM=y
# ============================================================================
#
# If PORT_WASM is selected in .config AND user didn't explicitly set CC,
# automatically switch to emcc.

ifeq ($(CONFIG_PORT_WASM),y)
    ifeq ($(origin CC),default)
        # Check if emcc is available
        EMCC_PATH := $(shell which emcc 2>/dev/null)
        ifneq ($(EMCC_PATH),)
            CC := emcc
            $(info [libiui] Auto-selecting Emscripten for WebAssembly build)
        else
            $(error CONFIG_PORT_WASM requires Emscripten. Please install emcc or run 'make config' to select a different backend.)
        endif
    endif
endif

# The Cortex-M4 profile builds with the Arm bare-metal toolchain
include mk/mcu-toolchain.mk
MCU_CROSS ?= arm-none-eabi-
ifeq ($(KIND),mcu)
    ifeq ($(origin CC),default)
        CC := $(MCU_CROSS)gcc
    endif
    ifeq ($(origin AR),default)
        AR := $(MCU_CROSS)ar
    endif
endif

# Set defaults and apply CROSS_COMPILE prefix if not user-specified.
# Use ifeq/endif instead of ?= because --no-builtin-variables (set in common.mk)
# affects recipe execution but not parsing. With ?=, the builtin CC=cc is seen
# during parsing (so ?= does nothing), but at runtime the builtin is gone.
ifeq ($(origin CC),default)
    CC := $(CROSS_COMPILE)cc
endif
ifeq ($(origin AR),default)
    AR := $(CROSS_COMPILE)ar
endif

# Detect compiler type from version string
CC_VERSION := $(shell $(CC) --version 2>&1)

CC_IS_EMCC  := $(if $(findstring emcc,$(CC_VERSION)),1,0)

# Emscripten overrides
ifeq ($(CC_IS_EMCC),1)
    AR := emar
endif

# ============================================================================
# Kconfig-derived build flags
# ============================================================================

KCONFIG_CFLAGS :=
KCONFIG_LDFLAGS :=

# Optimization
ifeq ($(CONFIG_OPTIMIZE_SIZE),y)
    KCONFIG_CFLAGS += -Os
else
    KCONFIG_CFLAGS += -O2
endif

# Debug symbols
ifeq ($(CONFIG_DEBUG_SYMBOLS),y)
    KCONFIG_CFLAGS += -g
endif

# Link-time optimization
ifeq ($(CONFIG_LTO),y)
    KCONFIG_CFLAGS += -flto
    KCONFIG_LDFLAGS += -flto
endif

# Sanitizers
ifeq ($(CONFIG_SANITIZERS),y)
    KCONFIG_CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
    KCONFIG_LDFLAGS += -fsanitize=address,undefined
endif

# ============================================================================
# Sysroot support for cross-compilation
# ============================================================================

ifneq ($(SYSROOT),)
    KCONFIG_CFLAGS += --sysroot=$(SYSROOT)
    KCONFIG_LDFLAGS += --sysroot=$(SYSROOT)
endif

# ============================================================================
# Final flag assembly (preserves user-supplied flags)
# ============================================================================

# Warnings: the one definition, shared by every profile. The set is what the
# tree compiles without a warning on GCC and Clang; a warning that a new change
# raises is fixed or suppressed for that construct, not dropped from here.
#   -Wshadow                  an inner declaration hides an outer one
#   -Wstrict-prototypes       f() is not a prototype in C99
#   -Wold-style-definition    same, for a definition
#   -Wmissing-prototypes      an external function needs a declaration in a header
#   -Wredundant-decls         a declaration repeated
#   -Wundef                   #if on a macro that does not exist (a mistyped CONFIG_)
#   -Wvla                     variable-length arrays are not C99-portable to the MCU
#   -Wcast-qual               a cast must not drop const or volatile
#   -Wwrite-strings           a string literal is const
# No -Wno- option is needed. Add one only with a comment that gives the reason
# and the compiler that needs it. -Wpedantic stays off: the tree uses _Alignof
# (C11) in two checked places.
WARN_FLAGS := -Wall -Wextra -Wshadow -Wstrict-prototypes -Wold-style-definition \
              -Wmissing-prototypes -Wredundant-decls -Wundef -Wvla -Wcast-qual \
              -Wwrite-strings

# Emscripten: the JavaScript exports of ports/wasm.c (EMSCRIPTEN_KEEPALIVE)
# have no prototype, because no C code calls them, so -Wmissing-prototypes
# would reject them; its builds are not failed on warnings either, since a
# newer Emscripten release can add some that a developer did not see.
ifeq ($(CC_IS_EMCC),1)
    WARN_FLAGS := $(filter-out -Wmissing-prototypes,$(WARN_FLAGS))
# CI (set, and not 0 or false) turns warnings into errors
else ifneq ($(filter-out 0 false,$(CI)),)
    WARN_FLAGS += -Werror
endif

# Unused functions and data leave the image: each goes in its own section and
# the linker drops the unreferenced ones. The benchmark keeps the code it
# times as compiled; Emscripten runs its own dead-code pass.
SECTION_CFLAGS :=
ifneq ($(PROFILE),bench)
ifneq ($(CC_IS_EMCC),1)
    SECTION_CFLAGS := -ffunction-sections -fdata-sections
    # The Mach-O linker has -dead_strip
    ifneq ($(findstring Apple,$(CC_VERSION)),)
        KCONFIG_LDFLAGS += -Wl,-dead_strip
    else
        KCONFIG_LDFLAGS += -Wl,--gc-sections
    endif
endif
endif

# Use -std=gnu99 for Emscripten (required by EM_ASM macros)
# Use -std=c99 for native builds
ifeq ($(CC_IS_EMCC),1)
    CFLAGS_BASE := $(WARN_FLAGS) -std=gnu99 -Iinclude
else
    CFLAGS_BASE := $(WARN_FLAGS) -std=c99 -Iinclude
endif
CFLAGS_BASE += $(SECTION_CFLAGS)

# ccache in front of the compiler when it is installed (NO_CCACHE=1 turns it
# off, for timing a cold build); not with Emscripten, which has its own cache,
# and not under scan-build, where a cache hit would skip the analysis
CCACHE :=
ifneq ($(NO_CCACHE),1)
ifneq ($(CC_IS_EMCC),1)
ifeq ($(findstring ccc-analyzer,$(CC)),)
    CCACHE := $(shell command -v ccache 2>/dev/null)
endif
endif
endif

# Use override to preserve user-supplied CFLAGS/LDFLAGS
CFLAGS ?=
LDFLAGS ?=
override CFLAGS := $(CFLAGS_BASE) $(KCONFIG_CFLAGS) $(CFLAGS)
override LDFLAGS := -lm $(KCONFIG_LDFLAGS) $(LDFLAGS)

endif # _MK_TOOLCHAIN_INCLUDED
