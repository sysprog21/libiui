# mk/lib.mk - The library and the example application (default profile)
#
# They are built in $(T); the goals libiui.a and libiui_example name them.

LIB_INCS := include src ports externals

$(eval $(call build-tree,$(T),lib,$(T)/libiui.a,$(LIB_SRCS-y),$(LIB_CFLAGS) $(PROFILE_CFLAGS.$(PROFILE)),$(LIB_INCS),,,$(CONFIG_HEADER)))
ALL_TARGETS := $(T)/libiui.a

ifeq ($(CONFIG_DEMO_EXAMPLE),y)
$(eval $(call build-tree,$(T),example,$(T)/libiui_example,$(EXAMPLE_SRCS-y),$(EXAMPLE_CFLAGS) $(PROFILE_CFLAGS.$(PROFILE)),include ports externals examples,$(EXAMPLE_LIBS),$(T)/libiui.a,$(CONFIG_HEADER) $(NYANCAT_DATA)))
ALL_TARGETS += $(T)/libiui_example
endif

# An Emscripten link writes <out> and <out>.wasm together (for an <out> ending
# in .js, the .wasm of the same stem). The .wasm has a
# recipe of its own, so that a tree that lost it is linked again: the output
# goes and the link runs once more. A .wasm that is there is only touched, so
# it is never older than the output it belongs to.
# A dry run (-n), a question (-q) and a touch run (-t) leave the output alone:
# the link would not run (a recipe line with $(MAKE) runs under all three).
#   $(eval $(call wasm-companion,<output>))
WASM_FLAGS := $(firstword $(filter-out -% %=%,$(MAKEFLAGS)))
WASM_DRY_RUN := $(or $(findstring n,$(WASM_FLAGS)),$(findstring q,$(WASM_FLAGS)),$(findstring t,$(WASM_FLAGS)))
define wasm-companion
$(patsubst %.js,%,$(1)).wasm: $(1)
	$$(Q)if [ -n '$$(WASM_DRY_RUN)' ]; then :; \
	elif [ -f $$@ ]; then touch $$@; \
	else rm -f $$<; $$(MAKE) -f mk/profile.mk $$<; fi
endef

all: $(ALL_TARGETS)
	@:

libiui.a: $(T)/libiui.a
	@:

libiui_example: $(T)/libiui_example
	@:

# Install the library, its headers and a pkg-config file. The file records
# PREFIX, not DESTDIR, so staged installs stay relocatable. iui_config.h is the
# configuration the library was built with: a client includes it before iui.h,
# or iui_init() refuses a client with other capacities.
PREFIX ?= /usr/local
DESTDIR ?=
LIBDIR ?= $(PREFIX)/lib
# The version is what git describes: the newest v<number> tag, else the
# commit ('0.0.0-g<hash>'); a tree without git says 0.0.0-unknown. VERSION= on
# the command line overrides it.
VERSION ?= $(or $(shell scripts/git-version.sh 2>/dev/null),0.0.0-unknown)

install: $(T)/libiui.a $(CONFIG_HEADER)
	install -d '$(DESTDIR)$(LIBDIR)/pkgconfig' '$(DESTDIR)$(PREFIX)/include'
	install -m 644 $(T)/libiui.a '$(DESTDIR)$(LIBDIR)/libiui.a'
	install -m 644 include/iui.h include/iui-spec.h ports/port.h $(CONFIG_HEADER) \
	    '$(DESTDIR)$(PREFIX)/include'
	printf '%s\n' \
	    'prefix=$(PREFIX)' \
	    'libdir=$(LIBDIR)' \
	    'includedir=$${prefix}/include' \
	    '' \
	    'Name: libiui' \
	    'Description: Material Design 3 immediate-mode GUI toolkit' \
	    'Version: $(VERSION)' \
	    'Libs: -L$${libdir} -liui' \
	    'Libs.private: -lm $(TARGET_LIBS)' \
	    'Cflags: -I$${includedir}' \
	    > '$(DESTDIR)$(LIBDIR)/pkgconfig/libiui.pc'

# WebAssembly Installation Target
wasm-install:
	@if [ "$(CC_IS_EMCC)" = "1" ]; then \
		echo "Installing WebAssembly files to assets/web/..."; \
		if [ ! -f $(T)/libiui_example ] || [ ! -f $(T)/libiui_example.wasm ]; then \
			echo "Error: WASM build artifacts not found"; \
			echo "Expected: $(T)/libiui_example and $(T)/libiui_example.wasm"; \
			exit 1; \
		fi; \
		mkdir -p assets/web; \
		cp -f $(T)/libiui_example assets/web/libiui_example.js; \
		cp -f $(T)/libiui_example.wasm assets/web/; \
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
ifeq ($(CC_IS_EMCC),1)
# The example is linked with the export list of ports/wasm-exports.h and the
# flags of mk/sources.mk
ifeq ($(CONFIG_DEMO_EXAMPLE),y)
$(T)/libiui_example: mk/sources.mk ports/wasm-exports.h
$(eval $(call wasm-companion,$(T)/libiui_example))
wasm-install: $(T)/libiui_example.wasm
wasm-install: $(filter-out $(T)/libiui.a,$(ALL_TARGETS))
all: wasm-install
endif
endif

.PHONY: all libiui.a libiui_example install wasm-install
