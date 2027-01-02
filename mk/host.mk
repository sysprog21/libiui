# mk/host.mk - The engine host (examples/engine, docs/embedding.md)
#
# The core sources of the core preset and a host program that links nothing but
# the C library: no window library, no libiui port. tests/host-compare.c draws
# the host's command stream with the shared rasterizer and compares it with a
# direct render. scripts/check-host.sh runs both and checks the link.
#
#   check-host  build, run, inspect the link, compare the framebuffer

HOST_CORE_SRCS := $(filter src/%.c,$(LIB_SRCS-y))
HOST_CFLAGS := $(PROFILE_CFLAGS.$(PROFILE))

# The host: the core, the host program and the allocation trap, with only the
# public headers (and the generated iui_config.h) on the include path
$(eval $(call build-tree,$(T),core,$(T)/engine-host,$(HOST_CORE_SRCS) examples/engine/host.c examples/engine/trap-alloc.c,$(HOST_CFLAGS),include,-lm,,$(CONFIG_HEADER)))

# The comparison draws with the shared rasterizer, so it also needs ports/
$(eval $(call build-tree,$(T),compare,$(T)/host-compare,tests/host-compare.c,$(HOST_CFLAGS),include ports examples/engine,-lm,$(filter-out %/host.o %/trap-alloc.o,$($(T)/core.objs)),$(CONFIG_HEADER)))

check-host: $(T)/engine-host $(T)/host-compare
	@echo ""
	@echo "=== Running the engine host ==="
	@sh scripts/check-host.sh $(T)

.PHONY: check-host
