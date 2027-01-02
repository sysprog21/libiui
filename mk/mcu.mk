# mk/mcu.mk - The Cortex-M4 reference port (ports/mcu-m4, docs/mcu.md)
#
# Three firmware images link against one library archive built with the tiny
# preset: the full one (band renderer, command buffer, fake display), a
# framebuffer-free minimal one and the replay one (the replay scene in bands).
# ports/mcu-m4/fixture/reference.c is the host render the full image is
# compared with.
# scripts/check-mcu.py runs them in QEMU.
#
#   check-mcu  run the full image, compare the frame, gate the budgets
#              and the formatting probe (scripts/check-format-probe.py)
#   size       section sizes of the images against tests/size-budget.txt, then
#              the library per module combination (scripts/size-cost.py)
#   mcu-replay build the replay image (scripts/check-parity.py runs it)

MCU_DIR := ports/mcu-m4
MCU_INCS := include src ports $(MCU_DIR) tests
MCU_LIB_SRCS := $(filter src/%.c,$(LIB_SRCS-y))

MCU_LINK = -nostartfiles --specs=nano.specs --specs=nosys.specs \
           -T $(MCU_DIR)/link.ld -Wl,--build-id=none -Wl,-Map=$(1)

$(eval $(call build-tree,$(T),lib,$(T)/libiui.a,$(MCU_LIB_SRCS),$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),,,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),full,$(T)/mcu-m4.elf,$(MCU_DIR)/startup.c $(MCU_DIR)/display.c $(MCU_DIR)/main.c,$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),$(call MCU_LINK,$(T)/mcu-m4.map),$(T)/libiui.a,$(CONFIG_HEADER) $(MCU_DIR)/link.ld))
# The replay image: the scene of tests/replay-scene.c formats its log line with
# the library's own formatter, so it links no printf
MCU_REPLAY_SRCS := $(MCU_DIR)/startup.c $(MCU_DIR)/replay.c tests/replay-scene.c
$(eval $(call build-tree,$(T),replay,$(T)/mcu-replay.elf,$(MCU_REPLAY_SRCS),$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),$(call MCU_LINK,$(T)/mcu-replay.map),$(T)/libiui.a,$(CONFIG_HEADER) $(MCU_DIR)/link.ld))
$(eval $(call build-tree,$(T),minimal,$(T)/mcu-minimal.elf,$(MCU_DIR)/startup.c $(MCU_DIR)/minimal.c,$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),$(call MCU_LINK,$(T)/mcu-minimal.map),$(T)/libiui.a,$(CONFIG_HEADER) $(MCU_DIR)/link.ld))

# The formatting probe (scripts/check-format-probe.py): one program printed with
# the library's formatter, newlib-nano's integer one and its floating-point one.
# The images above link no C library formatter, so the probes use a linker
# script with a heap (ports/mcu-m4/link-probe.ld); link.ld stays as it is.
MCU_PROBE_SRCS := $(MCU_DIR)/startup.c $(MCU_DIR)/format-probe.c
MCU_PROBE_LINK = $(subst $(MCU_DIR)/link.ld,$(MCU_DIR)/link-probe.ld,$(MCU_LINK))
MCU_PROBE_DEPS := $(CONFIG_HEADER) $(MCU_DIR)/link-probe.ld
$(eval $(call build-tree,$(T),probe-builtin,$(T)/probe-builtin.elf,$(MCU_PROBE_SRCS),$(PROFILE_CFLAGS.$(PROFILE)) -DPROBE_FLOAT,$(MCU_INCS),$(call MCU_PROBE_LINK,$(T)/probe-builtin.map),$(T)/libiui.a,$(MCU_PROBE_DEPS)))
$(eval $(call build-tree,$(T),probe-newlib,$(T)/probe-newlib.elf,$(MCU_PROBE_SRCS),$(PROFILE_CFLAGS.$(PROFILE)) -DPROBE_C_LIBRARY,$(MCU_INCS),$(call MCU_PROBE_LINK,$(T)/probe-newlib.map),$(T)/libiui.a,$(MCU_PROBE_DEPS)))
$(eval $(call build-tree,$(T),probe-newlib-float,$(T)/probe-newlib-float.elf,$(MCU_PROBE_SRCS),$(PROFILE_CFLAGS.$(PROFILE)) -DPROBE_C_LIBRARY -DPROBE_FLOAT,$(MCU_INCS),$(call MCU_PROBE_LINK,$(T)/probe-newlib-float.map) -Wl$(comma)-u$(comma)_printf_float,$(T)/libiui.a,$(MCU_PROBE_DEPS)))
MCU_PROBES := $(T)/probe-builtin.elf $(T)/probe-newlib.elf $(T)/probe-newlib-float.elf

# The host render: same sources and configuration, the host compiler
HOSTCC ?= cc
MCU_REF := $(T)/mcu-reference
MCU_REF_DEPS := $(wildcard include/*.h src/*.h src/*.inc ports/*.h $(MCU_DIR)/*.h $(MCU_DIR)/fixture/*.h)
$(eval $(call cc-stamp,$(T),hostcc,HOSTCC,))
$(MCU_REF): $(MCU_DIR)/fixture/reference.c $(MCU_LIB_SRCS) $(MCU_REF_DEPS) $(CONFIG_HEADER) $(T)/hostcc.stamp
	@echo "  HOSTCC  $@"
	@mkdir -p $(@D)
	$(Q)$(HOSTCC) -std=c99 -O2 -Wall -Wextra -I$(T) $(addprefix -I,$(MCU_INCS)) \
	    -o $@ $(MCU_DIR)/fixture/reference.c $(MCU_LIB_SRCS) -lm

MCU_SIZE_TOOL := $(MCU_CROSS)size
MCU_IMAGES := $(T)/mcu-m4.elf $(T)/mcu-minimal.elf $(T)/mcu-replay.elf
MCU_CHECK = python3 scripts/check-mcu.py --build-dir $(T) --size-tool $(MCU_SIZE_TOOL) --qemu $(QEMU)

# The firmware that scripts/check-parity.py replays (docs/replay.md)
mcu-replay: $(T)/mcu-replay.elf

# The size tables: the images against the budget, then the library per module
# combination. check-mcu prints them too and checks every row of them
# (scripts/test-check-mcu.py).
MCU_SIZE_TABLES = { echo "=== Cortex-M4 image sizes ===" && $(MCU_CHECK) size && \
    echo "=== Library size per module combination ===" && \
    MCU_CROSS=$(MCU_CROSS) python3 scripts/size-cost.py --combinations --toolchain arm; }

check-mcu: $(MCU_IMAGES) $(MCU_PROBES) $(MCU_REF)
	@echo "=== Running the Cortex-M4 image in QEMU ==="
	@$(MCU_CHECK) run
	@python3 scripts/test-check-mcu.py
	@echo "=== Formatting probe ==="
	@python3 scripts/check-format-probe.py --build-dir $(T) --tool-prefix $(MCU_CROSS) --qemu $(QEMU)
	@$(MCU_SIZE_TABLES) > $(T)/size-tables.txt || { cat $(T)/size-tables.txt; exit 1; }
	@cat $(T)/size-tables.txt
	@python3 scripts/test-check-mcu.py $(T)/size-tables.txt

size: $(MCU_IMAGES)
	@$(MCU_SIZE_TABLES)

.PHONY: check-mcu size mcu-replay
