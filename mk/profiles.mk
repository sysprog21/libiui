# mk/profiles.mk - Build profiles, as data.
#
# A profile is one configuration built in its own tree, $(O)/<profile>/. Each
# profile generates its own iui_config.h there, so profiles never read or write
# each other's files. Every goal belongs to one profile; the Makefile runs one
# sub-make per profile, so 'make check bench' and 'make -j check all' keep the
# profiles apart.
#
# Adding a profile takes a defconfig and the lines below:
#   PROFILES              add its name
#   PROFILE_KIND.<p>      lib (library and example), test, bench, mcu, fuzz, host or wasm
#   PROFILE_DEFCONFIG.<p> defconfig that makes its configuration; the default
#                         profile uses .config instead
#   PROFILE_CFLAGS.<p>    flags added to its compiler and linker command lines
#   PROFILE_GOALS.<p>     goals that select it (unlisted goals use default)
#   PROFILE_BUILDS.<p>    profiles whose trees a goal of <p> also builds
#
# PROFILE=<name> on the command line selects a profile for every goal.

PROFILES := default tiny demo test rgb565 bench asan mcu fuzz host wasm

PROFILE_KIND.default := lib
PROFILE_KIND.tiny := lib
PROFILE_KIND.demo := lib
PROFILE_KIND.test := test
PROFILE_KIND.rgb565 := test
PROFILE_KIND.bench := bench
PROFILE_KIND.asan := test
PROFILE_KIND.mcu := mcu
PROFILE_KIND.fuzz := fuzz
PROFILE_KIND.host := host
PROFILE_KIND.wasm := wasm

# TEST_DEFCONFIG=configs/<preset>_defconfig runs the tests on another
# configuration (see scripts/check-preset.sh).
TEST_DEFCONFIG ?= configs/test_defconfig
PROFILE_DEFCONFIG.test := $(TEST_DEFCONFIG)
# The tiny profile is the library and example with the capacities of the tiny
# preset, for the host compiler: 'make PROFILE=tiny all'
PROFILE_DEFCONFIG.tiny := configs/tiny_defconfig
# The demo profile builds the library and example from another defconfig, given
# as DEMO_DEFCONFIG=<file>, in a tree of its own, so that
# scripts/check-demo-matrix.sh never touches .config. A tree keeps the
# configuration it was made with: use a new O for another defconfig.
DEMO_DEFCONFIG ?= configs/defconfig
PROFILE_DEFCONFIG.demo := $(DEMO_DEFCONFIG)
# The unit tests on an RGB565 headless framebuffer (make check-unit-rgb565)
PROFILE_DEFCONFIG.rgb565 := configs/test_rgb565_defconfig
PROFILE_DEFCONFIG.bench := configs/test_defconfig
PROFILE_DEFCONFIG.asan := $(TEST_DEFCONFIG)
# The Cortex-M4 image is built with the tiny capacities (mk/mcu.mk);
# scripts/size-cost.py builds the library with other configurations
MCU_DEFCONFIG ?= configs/tiny_defconfig
PROFILE_DEFCONFIG.mcu := $(MCU_DEFCONFIG)
PROFILE_DEFCONFIG.fuzz := configs/test_defconfig
# The engine host is built with the core preset (mk/host.mk)
PROFILE_DEFCONFIG.host := configs/core_defconfig
# The WebAssembly build uses the wasm preset and needs emcc (mk/wasm.mk)
PROFILE_DEFCONFIG.wasm := configs/wasm_defconfig

# The tests track rendered dimensions; the benchmark would time that tracking.
# IUI_TEST_HOOKS adds switches the tests flip (drawing what the clip hides).
PROFILE_CFLAGS.default :=
PROFILE_CFLAGS.tiny :=
PROFILE_CFLAGS.demo :=
PROFILE_CFLAGS.test := -DIUI_MD3_RUNTIME_VALIDATION -DIUI_TEST_HOOKS
PROFILE_CFLAGS.rgb565 := $(PROFILE_CFLAGS.test)
PROFILE_CFLAGS.bench :=
PROFILE_CFLAGS.asan := -DIUI_MD3_RUNTIME_VALIDATION -DIUI_TEST_HOOKS \
                       -fsanitize=address,undefined -fno-omit-frame-pointer
# Cortex-M4 with the single-precision FPU; the mcu toolchain is arm-none-eabi-
PROFILE_CFLAGS.mcu := -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16
# The fuzz flags are built in mk/fuzz.mk: it builds each library twice, with and
# without the validation define.
PROFILE_CFLAGS.fuzz :=
# Emscripten takes its own optimization flags from mk/sources.mk
PROFILE_CFLAGS.wasm :=

# check-parity and check-wasm-browser build the replay programs in the wasm and
# mcu trees themselves. When such a goal runs together with a goal of one of
# those profiles, that profile goes first (Makefile), so two makes never write
# one tree at the same time.
PROFILE_BUILDS.test := wasm mcu

PROFILE_GOALS.default :=
PROFILE_GOALS.tiny :=
PROFILE_GOALS.demo :=
PROFILE_GOALS.test := check check-unit check-headless check-visual \
                      check-visual-tolerant golden-update check-dead \
                      check-capacity check-api check-docs check-md3 check-modules \
                      check-module-matrix check-claim check-syms check-help check-cc-stamp check-wasm-build check-ci check-presets \
                      check-parity check-wasm-glue check-wasm-browser size-cost check-diff-pixman libiui_test
PROFILE_GOALS.rgb565 := check-unit-rgb565
PROFILE_GOALS.bench := bench
PROFILE_GOALS.asan :=
PROFILE_GOALS.mcu := check-mcu size mcu-replay
PROFILE_GOALS.fuzz := fuzz
PROFILE_GOALS.host := check-host
PROFILE_GOALS.wasm := wasm-install check-wasm wasm-replay wasm-browser
