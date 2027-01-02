# mk/fuzz.mk - libFuzzer harnesses (profile fuzz)
#
# The harnesses in tests/fuzz link with a library of their own, built with
# clang, coverage instrumentation, AddressSanitizer and UBSan in $(T); nothing
# is shared with the objects of the test profiles. A finding of UBSan stops the
# run like any other crash. The frame harness is built twice, with and without
# the validation define of the test profiles (the debug and the release build).
#
#   FUZZ_TIME  seconds each harness runs (default 10)
#   FUZZ_CC    the compiler (default clang)
#   FUZZ_ARGS  more libFuzzer arguments
#
# Each run keeps its working corpus in $(T)/corpus/<binary>, starting from the
# seeds of tests/fuzz/corpus/<name>, which it never writes. A crash input is
# saved in $(T)/crash; keep it out of the tree and turn it into a named
# regression test.

FUZZ_TIME ?= 10
FUZZ_CC ?= clang
FUZZ_ARGS ?=

# The fuzz profile compiles with FUZZ_CC. CC from the environment is replaced;
# CC on the command line would win over this assignment, so it is refused
# unless it names the same compiler.
ifeq ($(origin CC),command line)
    ifneq ($(CC),$(FUZZ_CC))
        $(error make fuzz: choose the compiler with FUZZ_CC, not CC)
    endif
else
    CC := $(FUZZ_CC)
endif

FUZZ_INCS := include src tests ports
FUZZ_SAN := -O1 -g -fsanitize=fuzzer-no-link,address,undefined \
            -fno-sanitize-recover=undefined -fno-omit-frame-pointer
FUZZ_LINK := -fsanitize=fuzzer,address,undefined
FUZZ_DEBUG := -DIUI_MD3_RUNTIME_VALIDATION $(FUZZ_SAN)
FUZZ_RELEASE := $(FUZZ_SAN)

# The harness binaries; fuzz-frame-rel is fuzz-frame on the release library
FUZZ_BINS := fuzz-raster fuzz-text fuzz-frame fuzz-frame-rel

# A machine without clang or libFuzzer skips with a message; in CI (CI set and
# not false or 0) it is an error, so a skipped run cannot pass there.
FUZZ_PROBE := $(shell printf 'int LLVMFuzzerTestOneInput(const unsigned char *d, unsigned long n) { (void) d; return (int) n; }\n' | $(FUZZ_CC) -x c $(FUZZ_LINK) -o /dev/null - >/dev/null 2>&1 && echo y)

.PHONY: fuzz

ifneq ($(FUZZ_PROBE),y)
ifneq ($(filter-out false 0,$(CI)),)
    $(error make fuzz: $(FUZZ_CC) with libFuzzer is required in CI)
endif
fuzz:
	@echo "fuzz: skipped, $(FUZZ_CC) with libFuzzer not found"
else
$(eval $(call build-tree,$(T),lib,$(T)/libiui.a,$(LIB_SRCS-y),$(FUZZ_DEBUG),$(FUZZ_INCS),,,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),librel,$(T)/libiui-rel.a,$(LIB_SRCS-y),$(FUZZ_RELEASE),$(FUZZ_INCS),,,$(CONFIG_HEADER)))

$(eval $(call build-tree,$(T),obj-raster,$(T)/fuzz-raster,tests/fuzz/fuzz-raster.c,$(FUZZ_DEBUG),$(FUZZ_INCS),$(FUZZ_LINK),$(T)/libiui.a,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),obj-text,$(T)/fuzz-text,tests/fuzz/fuzz-text.c,$(FUZZ_DEBUG),$(FUZZ_INCS),$(FUZZ_LINK),$(T)/libiui.a,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),obj-frame,$(T)/fuzz-frame,tests/fuzz/fuzz-frame.c,$(FUZZ_DEBUG),$(FUZZ_INCS),$(FUZZ_LINK),$(T)/libiui.a,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),obj-frame-rel,$(T)/fuzz-frame-rel,tests/fuzz/fuzz-frame.c,$(FUZZ_RELEASE),$(FUZZ_INCS),$(FUZZ_LINK),$(T)/libiui-rel.a,$(CONFIG_HEADER)))

# Working corpora are per binary: the release frame build starts from the same
# seeds as the debug one but grows its own
fuzz: $(addprefix $(T)/,$(FUZZ_BINS))
	@mkdir -p $(T)/crash
	@for bin in $(FUZZ_BINS); do \
	    seeds=tests/fuzz/corpus/$$(echo $$bin | sed 's/^fuzz-//; s/-rel$$//'); \
	    echo "=== $$bin: $(FUZZ_TIME) s ==="; \
	    mkdir -p $(T)/corpus/$$bin; \
	    $(T)/$$bin -max_total_time=$(FUZZ_TIME) -timeout=2 \
	        -artifact_prefix=$(T)/crash/$$bin- $(FUZZ_ARGS) \
	        $(T)/corpus/$$bin $$seeds || exit 1; \
	done
endif
