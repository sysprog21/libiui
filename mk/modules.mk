# mk/modules.mk - The module table: the one place that says which sources and
# tests belong to which optional module, and which modules it needs.
#
# Adding a module takes a Kconfig symbol MODULE_<NAME>, its entry below and a
# line in configs/test_defconfig; scripts/check-modules.sh fails on a source,
# a test or a symbol that has no entry, or a module that the tests do not
# enable. The library, test and benchmark builds derive their lists from this
# table (through mk/sources.mk and mk/test.mk).
#
#   CORE_SRCS, CORE_TESTS   always built
#   STANDALONE_TESTS        test programs that another goal builds (the replay
#                           clients of check-parity and the SDL2 texture test),
#                           outside the unit binary
#   MODULES                 names; CONFIG_MODULE_<NAME> selects each
#   MODULE_SRCS.<NAME>      library sources of the module
#   MODULE_TESTS.<NAME>     unit tests that exercise the module
#   MODULE_NEEDS.<NAME>     modules it calls into, left out when there are
#                           none; Kconfig must say 'depends on MODULE_<NEED>'
#                           for each, and the matrix check
#                           (scripts/check-module-matrix.sh) proves the list
#                           complete
#   FEATURES                features that add a test (CONFIG_FEATURE_<NAME>)
#   FEATURE_TESTS.<NAME>    tests built when the feature is on

# dynamic-color.c is empty unless CONFIG_FEATURE_DYNAMIC_COLOR is set, and
# damage.c unless CONFIG_FEATURE_DAMAGE is.
# icons.c is shared by nearly every widget module; unused objects are not
# pulled from the static archive at link time, so it costs nothing to keep.
# modal.c holds the modal owner stack that the frame hooks in layout.c and
# every overlay (menus, dialogs, sheets, drawers, pickers) rely on.
CORE_SRCS := \
    src/core.c \
    src/damage.c \
    src/dynamic-color.c \
    src/event.c \
    src/layout.c \
    src/draw.c \
    src/edit.c \
    src/font.c \
    src/icons.c \
    src/modal.c

# test-behavior.c spans modules (basic, input, overlay) and the focus feature on
# purpose: the unit tests always build with every module enabled.
CORE_TESTS := \
    tests/common.c \
    tests/test-init.c \
    tests/test-memory.c \
    tests/test-format.c \
    tests/test-layout.c \
    tests/test-box.c \
    tests/test-theme.c \
    tests/test-style.c \
    tests/test-text.c \
    tests/test-spec.c \
    tests/test-state.c \
    tests/test-demo.c \
    tests/test-examples.c \
    tests/test-panel.c \
    tests/test-clip.c \
    tests/test-tracking.c \
    tests/test-overflow.c \
    tests/test-vector.c \
    tests/test-blend.c \
    tests/test-span.c \
    tests/test-cull.c \
    tests/test-flatten.c \
    tests/test-core.c \
    tests/test-behavior.c \
    tests/test-port.c \
    tests/test-api-examples.c \
    tests/test-replay.c \
    tests/replay.c \
    tests/replay-scene.c \
    tests/replay-headless.c \
    tests/main.c

STANDALONE_TESTS := tests/replay-main.c tests/replay-sdl2.c tests/replay-wasm.c \
    tests/test-sdl2-texture.c

MODULES := BASIC INPUT CONTAINER LIST NAVIGATION OVERLAY SELECTION PICKER \
           SEARCH ACTION

MODULE_SRCS.BASIC := src/basic.c
MODULE_TESTS.BASIC := tests/test-widget.c tests/test-slider.c
MODULE_SRCS.INPUT := src/input.c
MODULE_TESTS.INPUT := tests/test-input.c
MODULE_SRCS.CONTAINER := src/container.c src/loading.c
MODULE_TESTS.CONTAINER := tests/test-component.c tests/test-scroll.c \
                          tests/test-bottomsheet.c tests/test-loading.c
MODULE_SRCS.LIST := src/list.c
MODULE_SRCS.NAVIGATION := src/appbar.c src/tabs.c src/navigation.c src/toolbar.c
MODULE_TESTS.NAVIGATION := tests/test-navigation.c tests/test-toolbar.c
MODULE_SRCS.OVERLAY := src/menu.c src/dialog.c
MODULE_TESTS.OVERLAY := tests/test-modal.c
MODULE_SRCS.SELECTION := src/chips.c
MODULE_TESTS.SELECTION := tests/test-chip.c
MODULE_SRCS.PICKER := src/pickers.c
MODULE_SRCS.SEARCH := src/searchbar.c
MODULE_SRCS.ACTION := src/fab.c src/buttongroup.c src/fabmenu.c
MODULE_TESTS.ACTION := tests/test-buttongroup.c tests/test-fabmenu.c

FEATURES := FOCUS DYNAMIC_COLOR DAMAGE RENDER_BUFFERED
FEATURE_TESTS.FOCUS := tests/test-focus.c
FEATURE_TESTS.DYNAMIC_COLOR := tests/test-dynamic-color.c
FEATURE_TESTS.DAMAGE := tests/test-damage.c
FEATURE_TESTS.RENDER_BUFFERED := tests/test-cmdbuf.c tests/test-mock-accel.c

# The entries of the enabled modules (kind: SRCS or TESTS) and features
module-files = $(foreach m,$(MODULES),$(if $(filter y,$(CONFIG_MODULE_$(m))),$(MODULE_$(1).$(m))))
feature-files = $(foreach f,$(FEATURES),$(if $(filter y,$(CONFIG_FEATURE_$(f))),$(FEATURE_TESTS.$(f))))
