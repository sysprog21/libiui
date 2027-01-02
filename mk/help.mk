# mk/help.mk - What 'make help' prints: every goal, profile and preset, each
# with one line of text. scripts/check-help.sh fails when a goal, profile or
# preset has no line here, or a line names one that does not exist.
#
#   HELP_GOALS          goals in the order printed
#   HELP.<goal>         one line for a goal
#   PROFILE_HELP.<p>    one line for a profile of mk/profiles.mk
#   PRESETS             presets: configs/<name>_defconfig, 'make <name>_defconfig'
#   PRESET_HELP.<p>     one line for a preset

HELP_GOALS := all libiui.a libiui_example install wasm-install bench \
              check check-unit check-unit-rgb565 check-headless check-visual \
              check-visual-tolerant golden-update check-dead check-capacity \
              check-api check-docs check-md3 check-modules check-module-matrix \
              check-parity check-wasm-glue check-wasm-browser check-wasm wasm-replay \
              wasm-browser check-claim check-syms check-mcu size size-cost mcu-replay check-host check-gen \
              check-help check-cc-stamp check-wasm-build check-ci check-comments check-presets check-diff-pixman \
              config defconfig oldconfig savedefconfig gen-md3 indent install-hooks uninstall-hooks \
              fuzz libiui_test clean clean-build distclean help \
              ci-format ci-test ci-headless ci-sanitize ci-modules ci-demos \
              ci-preset ci-build-time ci-scan-build ci-scan-build-alpha ci-wasm ci-wasm-browser ci-mcu ci-fuzz

HELP.all := Build the library and the example application
HELP.libiui.a := Build the static library
HELP.libiui_example := Build the example application
HELP.install := Install library, headers (with the iui_config.h it was built with) and libiui.pc (PREFIX, DESTDIR)
HELP.wasm-install := Build the WebAssembly example (wasm profile, needs emcc) and copy it into assets/web
HELP.bench := Run the render and rasterizer benchmarks
HELP.check := Run the unit, headless and source checks
HELP.check-unit := Run the C unit tests
HELP.check-unit-rgb565 := Run the C unit tests on an RGB565 headless framebuffer (own build tree)
HELP.check-headless := Run the Python headless tests
HELP.check-visual := Compare rendered scenes with tests/golden byte for byte
HELP.check-visual-tolerant := Same scenes, compared with a tolerance (diagnostic)
HELP.golden-update := Rewrite tests/golden from the current renderer
HELP.check-dead := Scan for unused code, macros, symbols and variables
HELP.check-capacity := Check that capacity macros are documented and tested
HELP.check-api := Check the public function count against its budget
HELP.check-docs := Check the generated docs (API map, config) and the customization tokens
HELP.check-md3 := Check docs/md3-coverage.md against the header, the spec, the goldens and the tests
HELP.check-modules := Check the module table against the tree
HELP.check-module-matrix := Build and run the unit tests with each module off alone
HELP.check-parity := Replay scripted input on each port (SDL2, RGB565, WebAssembly, Cortex-M4 in QEMU) and compare frames and logs
HELP.check-wasm-glue := Run the WebAssembly glue tests under node (skipped without node)
HELP.check-wasm := Replay the scenes on WebAssembly under node and check the example memory (needs emcc)
HELP.check-wasm-browser := Present the WebAssembly port in a headless Chromium and compare the canvas with headless (skipped without emcc, node or Playwright; BROWSER_REQUIRE=1 fails)
HELP.wasm-browser := Build the programs the browser check loads, the replay program and the example (needs emcc)
HELP.wasm-replay := Build the replay programs for the WebAssembly port, ARGB8888 and RGB565 (needs emcc)
HELP.check-presets := Run the unit suite on the tiny and desktop capacity presets (CHECK_PRESETS=... selects others)
HELP.check-claim := Check README claims against docs/claim-status.md
HELP.check-syms := Check the core needs no printf, fmod or double helpers
HELP.check-mcu := Run the settings fixture on a Cortex-M4 in QEMU and check its budgets
HELP.check-host := Build and run the core-only engine host, and compare its frames
HELP.mcu-replay := Build the Cortex-M4 replay firmware that check-parity runs in QEMU (needs arm-none-eabi-gcc)
HELP.size := Report flash and RAM of the Cortex-M4 images against tests/size-budget.txt and the library size per module combination
HELP.size-cost := Measure the flash and RAM cost of each module and feature into tests/size-cost.txt (arm-none-eabi or host)
HELP.check-diff-pixman := Compare blended spans with pixman and report the largest channel difference (optional, needs libpixman-1-dev)
HELP.check-gen := Check the generated MD3 files are up to date
HELP.check-help := Check this list against the goals that exist
HELP.check-cc-stamp := Check a build tree is rebuilt when the compiler changes
HELP.check-ci := Check the CI workflow (change detection, scripts it runs, actionlint when installed)
HELP.check-wasm-build := Check the WebAssembly build rules: export list, .wasm recipes, profile order under -j, find-dead (emcc for the builds)
HELP.check-comments := Check C, header and shell comments are reflowed (commentflow)
HELP.config := Edit .config in menuconfig
HELP.defconfig := Write .config for this machine (emcc: wasm, SDL2, else headless)
HELP.oldconfig := Update .config after Kconfig changed
HELP.savedefconfig := Save .config as configs/defconfig
HELP.gen-md3 := Regenerate the MD3 validation code from the DSL
HELP.indent := Reflow comments, then format the C and Python sources
HELP.install-hooks := Link the pre-commit hook (commentflow on staged files)
HELP.uninstall-hooks := Remove the pre-commit link made by install-hooks
HELP.fuzz := Fuzz the rasterizer, text editing and frame API with libFuzzer (clang)
HELP.libiui_test := Build the unit test binary
HELP.clean := Remove every build tree
HELP.clean-build := Remove the default build tree
HELP.distclean := Remove build trees, .config and the Kconfig clone
HELP.help := Print this list
HELP.ci-format := CI job: newlines, code formatting, comment reflow, generated files
HELP.ci-test := CI job: build, make check, profile and install checks
HELP.ci-headless := CI job: headless tests and exact visual comparison
HELP.ci-sanitize := CI job: make check under AddressSanitizer and UBSan
HELP.ci-modules := CI job: the library and its unit tests with each module off alone
HELP.ci-demos := CI job: the example with each demo off alone
HELP.ci-preset := CI job: unit suite on a preset (PRESET=tiny)
HELP.ci-build-time := CI job: cold, no-op, one-file and header build times (report only)
HELP.ci-scan-build := CI job: clang static analyzer, fails on findings
HELP.ci-scan-build-alpha := CI job: analyzer with alpha checkers, report only
HELP.ci-wasm := CI job: WebAssembly build, memory, parity with headless, build rules and dead code (needs emcc)
HELP.ci-wasm-browser := CI job: the WebAssembly port in a headless Chromium (needs emcc, node and Playwright)
HELP.ci-mcu := CI job: core symbol check, Cortex-M4 run in QEMU, size gate and replay parity
HELP.ci-fuzz := CI job: each fuzz harness for 60 seconds (needs clang)

PROFILE_HELP.default := Library and example, from .config
PROFILE_HELP.tiny := Library and example with the tiny preset capacities (PROFILE=tiny all)
PROFILE_HELP.demo := Library and example from DEMO_DEFCONFIG=<file> (check-demo-matrix)
PROFILE_HELP.test := Unit tests, with every module on
PROFILE_HELP.rgb565 := Unit tests on an RGB565 headless framebuffer
PROFILE_HELP.bench := Benchmarks, without validation tracking
PROFILE_HELP.asan := The test profile with AddressSanitizer and UBSan
PROFILE_HELP.mcu := Cortex-M4 firmware with the tiny preset (arm-none-eabi-gcc)
PROFILE_HELP.fuzz := libFuzzer harnesses with AddressSanitizer and UBSan (clang)
PROFILE_HELP.host := Engine host: the core alone, no port, no allocation
PROFILE_HELP.wasm := WebAssembly library and example with the wasm preset (emcc)

PRESETS := tiny desktop wasm headless core no_accessibility no_animation no_shadows
PRESET_HELP.tiny := Microcontroller capacities, no printf
PRESET_HELP.desktop := SDL2 with roomy capacities
PRESET_HELP.wasm := WebAssembly build (needs emcc)
PRESET_HELP.headless := Memory-only rendering, no display library
PRESET_HELP.core := Every module, no printf, no demo: for a host with its own renderer
PRESET_HELP.no_accessibility := Headless, accessibility (contrast checks, notifications) off
PRESET_HELP.no_animation := Headless, animation system off
PRESET_HELP.no_shadows := Headless, elevation shadows off

.PHONY: help
help:
	@echo 'Usage: make [O=dir] [V=1] [PROFILE=name] [goal ...]'
	@echo
	@echo 'Goals:'
	@$(foreach g,$(HELP_GOALS),printf '  %-26s %s\n' '$(g)' '$(HELP.$(g))';)
	@echo
	@echo 'Profiles (PROFILE=name, or the profile that owns the goal):'
	@$(foreach p,$(PROFILES),printf '  %-26s %s\n' '$(p)' '$(PROFILE_HELP.$(p))';)
	@echo
	@echo 'Presets (make <name>_defconfig writes .config from configs/<name>_defconfig):'
	@$(foreach p,$(PRESETS),printf '  %-26s %s\n' '$(p)_defconfig' '$(PRESET_HELP.$(p))';)
