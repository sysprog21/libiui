# mk/wasm.mk - The WebAssembly build (ports/wasm.c, assets/web, docs/capacity.md)
#
# The library and the example application are built as in the default profile,
# from configs/wasm_defconfig with emcc, in $(O)/wasm.

include mk/lib.mk

# The example linked once more with _sbrk exported, for tests/wasm-memory.js to
# read the top of the heap, and as a module a script can create with its own
# Module object; the code is the same as the example's
WASM_PROBE := $(T)/wasm-probe.js
$(WASM_PROBE): $($(T)/example.objs) $(T)/libiui.a mk/wasm.mk mk/sources.mk ports/wasm-exports.h
	@echo "  LD      $@"
	$(Q)$(CC) $(CFLAGS) $(EXAMPLE_CFLAGS) -o $@ $($(T)/example.objs) $(T)/libiui.a \
	    $(EXAMPLE_LIBS) -sMODULARIZE=1 -sEXPORT_NAME=createIuiModule -sEXPORTED_FUNCTIONS='$(call WASM_EXPORTS_JSON,$(WASM_EXPORT_NAMES) _sbrk)' $(LDFLAGS)

$(eval $(call wasm-companion,$(WASM_PROBE)))

# Run the replay scenes on the port and the example under Node, and check the
# example's linear memory against the budget list of docs/capacity.md. Skipped
# with a message when node is missing, and a failure in CI (scripts/ci-run.sh).
# WASM_SCENES=0 leaves the scenes out, for a run that compares them with the
# other ports anyway (make ci-wasm).
WASM_SCENES ?= 1
check-wasm: wasm-replay $(WASM_PROBE) $(WASM_PROBE:.js=.wasm)
	@echo ""
	@echo "=== Replaying the scenes on WebAssembly ==="
	@sh scripts/ci-run.sh node wasm python3 scripts/check-wasm-replay.py \
	    --argb $(WASM_REPLAY_ARGB) --rgb565 $(WASM_REPLAY_RGB565) $(if $(filter 0,$(WASM_SCENES)),--flood-only)
	@echo ""
	@echo "=== Checking WebAssembly memory ==="
	@sh scripts/ci-run.sh node wasm python3 scripts/check-wasm-memory.py --probe $(WASM_PROBE)

.PHONY: check-wasm

# The replay program (tests/replay-main.c, docs/replay.md) with the adapter of
# tests/replay-wasm.c, built once per surface format of the port. The library
# objects are the wasm profile's, except the port, which each format compiles
# itself. tests/replay-wasm.js runs it under Node.
REPLAY_SRCS := tests/replay.c tests/replay-scene.c tests/replay-main.c \
               tests/common.c tests/replay-wasm.c ports/wasm.c
REPLAY_INCS := include src ports tests
REPLAY_OBJS := $(filter-out %/ports/wasm.o,$($(T)/lib.objs))
REPLAY_LIBS := -sMODULARIZE=1 -sEXPORT_NAME=createIuiModule -sENVIRONMENT=node \
               -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1 \
               -sEXPORTED_FUNCTIONS='$(call WASM_EXPORTS_JSON,$(WASM_EXPORT_NAMES))'
WASM_REPLAY_ARGB := $(T)/replay-argb.js
WASM_REPLAY_RGB565 := $(T)/replay-rgb565.js
$(eval $(call build-tree,$(T),replay-argb,$(WASM_REPLAY_ARGB),$(REPLAY_SRCS),-DREPLAY_WASM -Oz,$(REPLAY_INCS),$(REPLAY_LIBS),$(REPLAY_OBJS),$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),replay-rgb565,$(WASM_REPLAY_RGB565),$(REPLAY_SRCS),-DREPLAY_WASM -DREPLAY_WASM_RGB565 -DIUI_PORT_SURFACE_FORMAT=IUI_PIXEL_RGB565 -Oz,$(REPLAY_INCS),$(REPLAY_LIBS),$(REPLAY_OBJS),$(CONFIG_HEADER)))
$(eval $(call wasm-companion,$(WASM_REPLAY_ARGB)))
$(eval $(call wasm-companion,$(WASM_REPLAY_RGB565)))
WASM_REPLAYS := $(WASM_REPLAY_ARGB) $(WASM_REPLAY_RGB565) \
                $(WASM_REPLAY_ARGB:.js=.wasm) $(WASM_REPLAY_RGB565:.js=.wasm)

# The same replay program for a browser page (tests/wasm-browser-page.js): the
# web environment, its files in memory, the surface format of the example
WASM_REPLAY_BROWSER := $(T)/replay-browser.js
REPLAY_BROWSER_LIBS := -sMODULARIZE=1 -sEXPORT_NAME=createIuiModule -sENVIRONMENT=web \
                       -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1 \
                       -sFORCE_FILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS \
                       -sEXPORTED_FUNCTIONS='$(call WASM_EXPORTS_JSON,$(WASM_EXPORT_NAMES))'
$(eval $(call build-tree,$(T),replay-browser,$(WASM_REPLAY_BROWSER),$(REPLAY_SRCS),-DREPLAY_WASM -Oz,$(REPLAY_INCS),$(REPLAY_BROWSER_LIBS),$(REPLAY_OBJS),$(CONFIG_HEADER)))
$(eval $(call wasm-companion,$(WASM_REPLAY_BROWSER)))
WASM_REPLAY_BROWSER_RGB565 := $(T)/replay-browser-rgb565.js
$(eval $(call build-tree,$(T),replay-browser-rgb565,$(WASM_REPLAY_BROWSER_RGB565),$(REPLAY_SRCS),-DREPLAY_WASM -DREPLAY_WASM_RGB565 -DIUI_PORT_SURFACE_FORMAT=IUI_PIXEL_RGB565 -Oz,$(REPLAY_INCS),$(REPLAY_BROWSER_LIBS),$(REPLAY_OBJS),$(CONFIG_HEADER)))
$(eval $(call wasm-companion,$(WASM_REPLAY_BROWSER_RGB565)))

# What the browser check (mk/test.mk) loads: the replay programs above, one per
# surface format, and the example page
wasm-browser: $(WASM_REPLAY_BROWSER) $(WASM_REPLAY_BROWSER:.js=.wasm) \
              $(WASM_REPLAY_BROWSER_RGB565) $(WASM_REPLAY_BROWSER_RGB565:.js=.wasm) $(T)/libiui_example $(T)/libiui_example.wasm
	@:

.PHONY: wasm-browser

# The programs alone, for scripts/check-parity.py
wasm-replay: $(WASM_REPLAYS)
	@:

.PHONY: wasm-replay
