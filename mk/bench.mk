# mk/bench.mk - Benchmarks: bench-render on a simulated backend and
# bench-raster on the software rasterizer. The library is built without
# -DIUI_MD3_RUNTIME_VALIDATION (see PROFILE_CFLAGS.bench), whose per-widget
# tracking would be timed along with it.

BENCH_INCS := include src tests ports

# Rebuild the objects when the compiler or its flags change, so the flags
# bench-raster prints are those of the code that is timed.
$(T)/cc-flags: FORCE
	@mkdir -p $(@D)
	@printf '%s\n' '$(CC) $(CFLAGS)' | cmp -s - $@ || \
	    printf '%s\n' '$(CC) $(CFLAGS)' > $@

FORCE:

BENCH_CONFIG := $(CONFIG_HEADER) $(T)/cc-flags
BENCH_CFLAGS := $(PROFILE_CFLAGS.$(PROFILE)) -DBENCH_BUILD_CFLAGS='"$(CFLAGS)"'

$(eval $(call build-tree,$(T),bench,$(T)/bench-render,$(filter src/%.c,$(LIB_SRCS-y)) tests/bench-scenes.c tests/bench-render.c,$(BENCH_CFLAGS),$(BENCH_INCS),,,$(BENCH_CONFIG)))
$(eval $(call build-tree,$(T),raster,$(T)/bench-raster,tests/bench-raster.c,$(BENCH_CFLAGS),$(BENCH_INCS),,$(filter-out %/bench-render.o,$($(T)/bench.objs)),$(BENCH_CONFIG)))

bench: $(T)/bench-render $(T)/bench-raster
	@$(T)/bench-render
	@$(T)/bench-raster

.PHONY: bench FORCE
