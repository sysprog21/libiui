# mk/sources.mk - Source lists of the library and the example application,
# selected by the CONFIG_ symbols of the profile being built.

# The library sources of the core and of the enabled modules come from the
# module table (mk/modules.mk).
LIB_SRCS-y := $(CORE_SRCS) $(call module-files,SRCS)

# Backend selection
LIB_CFLAGS :=
EXAMPLE_CFLAGS :=
TARGET_LIBS :=

ifeq ($(CONFIG_PORT_SDL2),y)
    LIB_SRCS-y += ports/sdl2.c
    SDL2_CFLAGS := $(call dep,cflags,sdl2)
    LIB_CFLAGS += $(SDL2_CFLAGS)
    EXAMPLE_CFLAGS += $(SDL2_CFLAGS)
    TARGET_LIBS += $(call dep,libs,sdl2)
endif

ifeq ($(CONFIG_PORT_HEADLESS),y)
    LIB_SRCS-y += ports/headless.c
endif

# Pure WebAssembly backend (no SDL dependency)
ifeq ($(CONFIG_PORT_WASM),y)
    LIB_SRCS-y += ports/wasm.c
    # Emscripten size optimization
    ifeq ($(CC_IS_EMCC),1)
        LIB_CFLAGS += -Oz
    endif
endif

# Emscripten base flags (PORT_WASM only - SDL2+Emscripten not supported)
ifeq ($(CC_IS_EMCC),1)
    TARGET_LIBS += -sWASM=1 -sINITIAL_MEMORY=33554432
endif

comma := ,
empty :=
space := $(empty) $(empty)

# Example application: the app shell and the registry; each demo is one file,
# compiled when its Kconfig symbol is on. Keep in step with
# examples/demo-list.def.
EXAMPLE_SRCS-y := \
    examples/main.c \
    examples/registry.c \
    examples/panel.c \
    examples/overlays.c \
    examples/components.c \
    examples/components-tabs.c \
    examples/textfield.c \
    examples/appbar.c \
    examples/navigation.c
EXAMPLE_SRCS-$(CONFIG_MODULE_LIST) += examples/lists.c
EXAMPLE_SRCS-$(CONFIG_DEMO_CALCULATOR) += examples/calculator.c
EXAMPLE_SRCS-$(CONFIG_DEMO_CLOCK) += examples/clock.c
EXAMPLE_SRCS-$(CONFIG_DEMO_VECTOR) += examples/vector.c
EXAMPLE_SRCS-$(CONFIG_DEMO_NYANCAT) += examples/nyancat.c
EXAMPLE_SRCS-$(CONFIG_DEMO_THEME) += examples/theme.c
EXAMPLE_SRCS-$(CONFIG_DEMO_MOTION) += examples/motion.c
EXAMPLE_SRCS-$(CONFIG_DEMO_ACCESSIBILITY) += examples/accessibility.c
EXAMPLE_SRCS-$(CONFIG_DEMO_FONT_EDITOR) += \
    examples/font-editor.c examples/font-editor-glyph.c \
    examples/font-editor-draw.c
EXAMPLE_SRCS-$(CONFIG_DEMO_PIXELWALL) += \
    examples/pixelwall.c examples/pixelwall-snake.c \
    examples/pixelwall-pong.c examples/pixelwall-tetris.c \
    examples/pixelwall-invaders.c examples/pixelwall-pacman.c
EXAMPLE_SRCS-$(CONFIG_DEMO_FORTHSALON) += \
    examples/forthsalon.c examples/forthsalon-compile.c \
    examples/forthsalon-vm.c

# Emscripten-specific flags for WebAssembly. The exported functions are main and
# the ones ports/wasm-exports.h declares, so the header is the one list.
WASM_EXPORTS_JSON = ["$(subst $(space),"$(comma)",$(strip $(1)))"]
EXAMPLE_LIBS := $(TARGET_LIBS)
ifeq ($(CC_IS_EMCC),1)
    WASM_EXPORT_NAMES := _main $(addprefix _,$(shell sed -n 's/^[a-z][a-z0-9_ ]* \**\(iui_wasm_[a-z0-9_]*\)[^a-z0-9_].*/\1/p' ports/wasm-exports.h))
    EXAMPLE_CFLAGS += -Oz
    EXAMPLE_LIBS += \
        -sEXPORTED_FUNCTIONS='$(call WASM_EXPORTS_JSON,$(WASM_EXPORT_NAMES))' \
        -sALLOW_MEMORY_GROWTH=1 \
        -sASYNCIFY
endif
