# mk/sources.mk - Source lists of the library and the example application,
# selected by the CONFIG_ symbols of the profile being built.

# Core modules (always included)
# icons.c is shared by nearly every widget module; unused objects are not
# pulled from the static archive at link time, so it costs nothing to keep.
# modal.c holds the modal owner stack that the frame hooks in layout.c and
# every overlay (menus, dialogs, sheets, drawers, pickers) rely on.
LIB_SRCS-y := \
    src/core.c \
    src/event.c \
    src/layout.c \
    src/draw.c \
    src/edit.c \
    src/font.c \
    src/icons.c \
    src/modal.c

# Optional modules based on config
LIB_SRCS-$(CONFIG_MODULE_BASIC)     += src/basic.c
LIB_SRCS-$(CONFIG_MODULE_INPUT)     += src/input.c
LIB_SRCS-$(CONFIG_MODULE_CONTAINER) += src/container.c
LIB_SRCS-$(CONFIG_MODULE_LIST)      += src/list.c
# Compound widget modules (functional grouping)
LIB_SRCS-$(CONFIG_MODULE_NAVIGATION) += src/appbar.c src/tabs.c src/navigation.c
LIB_SRCS-$(CONFIG_MODULE_OVERLAY)    += src/menu.c src/dialog.c
LIB_SRCS-$(CONFIG_MODULE_SELECTION)  += src/chips.c
LIB_SRCS-$(CONFIG_MODULE_PICKER)     += src/pickers.c
LIB_SRCS-$(CONFIG_MODULE_SEARCH)     += src/searchbar.c
LIB_SRCS-$(CONFIG_MODULE_ACTION)     += src/fab.c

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

# Emscripten-specific flags for WebAssembly
EXAMPLE_LIBS := $(TARGET_LIBS)
ifeq ($(CC_IS_EMCC),1)
    EXAMPLE_CFLAGS += -Oz
    EXAMPLE_LIBS += \
        -sEXPORTED_FUNCTIONS='["_main","_iui_wasm_mouse_motion","_iui_wasm_mouse_button","_iui_wasm_scroll","_iui_wasm_key","_iui_wasm_char","_iui_wasm_get_width","_iui_wasm_get_height","_iui_wasm_shutdown"]' \
        -sALLOW_MEMORY_GROWTH=1 \
        -sASYNCIFY
endif
