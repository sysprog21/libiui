# mk/host.mk - The engine host (examples/engine, docs/embedding.md)
#
# The core sources of the core preset and a host program that links nothing but
# the C library: no window library, no libiui port. tests/host-compare.c draws
# the host's command stream with the shared rasterizer and compares it with a
# direct render. scripts/check-host.sh runs both and checks the link.
#
#   check-host  build, run, inspect the link, compare the framebuffer
#
# The allocation probes of scripts/trap-probe.c are built here too, with the
# compiler and flags of the tree (make does not export CC to a script), and with
# the compiler's allocation builtins off so a call is not folded away.

HOST_CORE_SRCS := $(filter src/%.c,$(LIB_SRCS-y))
HOST_CFLAGS := $(PROFILE_CFLAGS.$(PROFILE))

# An entry point is wrapped, and probed, only where the C library links it
# (memalign, valloc and mmap64 are not in every one): link a program that calls
# it. The result is taken from the first recipe that needs it.
host-has-symbol = $(shell printf 'char $(1)(void);\nint main(void) { return $(1)(); }\n' | \
    $(CC) $(CFLAGS) -fno-builtin -x c - -o /dev/null $(LDFLAGS) >/dev/null 2>&1 && echo 1)
HOST_TRAP_DEFS = $(eval HOST_TRAP_DEFS := $(if $(call host-has-symbol,memalign),-DIUI_TRAP_MEMALIGN) \
    $(if $(call host-has-symbol,valloc),-DIUI_TRAP_VALLOC) \
    $(if $(call host-has-symbol,mmap64),-DIUI_TRAP_MMAP64))$(HOST_TRAP_DEFS)
HOST_PROBE_CFLAGS := $(HOST_CFLAGS) -fno-builtin $$(HOST_TRAP_DEFS)

# The host: the core, the host program and the allocation trap, with only the
# public headers (and the generated iui_config.h) on the include path
$(eval $(call build-tree,$(T),core,$(T)/engine-host,$(HOST_CORE_SRCS) examples/engine/host.c examples/engine/trap-alloc.c,$(HOST_CFLAGS) $$(HOST_TRAP_DEFS),include,-lm,,$(CONFIG_HEADER)))

# The comparison draws with the shared rasterizer, so it also needs ports/
$(eval $(call build-tree,$(T),compare,$(T)/host-compare,tests/host-compare.c,$(HOST_CFLAGS),include ports examples/engine,-lm,$(filter-out %/host.o %/trap-alloc.o,$($(T)/core.objs)),$(CONFIG_HEADER)))

# The trap's own probes: one calls an entry point with the trap linked in, one
# without
$(eval $(call build-tree,$(T),probe-plain,$(T)/trap-probe-plain,scripts/trap-probe.c,$(HOST_PROBE_CFLAGS),include,,,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),probe-trapped,$(T)/trap-probe-trapped,scripts/trap-probe.c examples/engine/trap-alloc.c,$(HOST_PROBE_CFLAGS),include,,,$(CONFIG_HEADER)))

check-host: $(T)/engine-host $(T)/host-compare $(T)/trap-probe-plain $(T)/trap-probe-trapped
	@echo ""
	@echo "=== Running the engine host ==="
	@sh scripts/check-host.sh $(T)
	@MAKE="$(MAKE)" CC="$(CC)" sh scripts/check-host-flags.sh

.PHONY: check-host
