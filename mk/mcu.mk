# mk/mcu.mk - The Cortex-M4 reference port (ports/mcu-m4, docs/mcu.md)
#
# Three firmware images link against one library archive built with the tiny
# preset: the full one (band renderer, command buffer, fake display), a
# framebuffer-free minimal one and the replay one (the replay scene in bands).
# tests/mcu-reference.c is the host render the full image is compared with.
# scripts/check-mcu.py runs them in QEMU.
#
#   check-mcu  run the full image, compare the frame, gate the budgets
#   size       section sizes of the images against tests/size-budget.txt
#   mcu-replay build the replay image (scripts/check-parity.py runs it)

MCU_DIR := ports/mcu-m4
MCU_INCS := include src ports $(MCU_DIR) tests
MCU_LIB_SRCS := $(filter src/%.c,$(LIB_SRCS-y))

MCU_LINK = -nostartfiles --specs=nano.specs --specs=nosys.specs \
           -T $(MCU_DIR)/link.ld -Wl,--build-id=none -Wl,-Map=$(1)

$(eval $(call build-tree,$(T),lib,$(T)/libiui.a,$(MCU_LIB_SRCS),$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),,,$(CONFIG_HEADER)))
$(eval $(call build-tree,$(T),full,$(T)/mcu-m4.elf,$(MCU_DIR)/startup.c $(MCU_DIR)/display.c $(MCU_DIR)/main.c,$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),$(call MCU_LINK,$(T)/mcu-m4.map),$(T)/libiui.a,$(CONFIG_HEADER) $(MCU_DIR)/link.ld))
# The replay image: the scene of tests/replay-scene.c formats floats with newlib's
# vsnprintf, so it links the float printf the other images do without
MCU_REPLAY_SRCS := $(MCU_DIR)/startup.c $(MCU_DIR)/replay.c tests/replay-scene.c
$(eval $(call build-tree,$(T),replay,$(T)/mcu-replay.elf,$(MCU_REPLAY_SRCS),$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),$(call MCU_LINK,$(T)/mcu-replay.map) -u _printf_float,$(T)/libiui.a,$(CONFIG_HEADER) $(MCU_DIR)/link.ld))
$(eval $(call build-tree,$(T),minimal,$(T)/mcu-minimal.elf,$(MCU_DIR)/startup.c $(MCU_DIR)/minimal.c,$(PROFILE_CFLAGS.$(PROFILE)),$(MCU_INCS),$(call MCU_LINK,$(T)/mcu-minimal.map),$(T)/libiui.a,$(CONFIG_HEADER) $(MCU_DIR)/link.ld))

# The host render: same sources and configuration, the host compiler
HOSTCC ?= cc
MCU_REF := $(T)/mcu-reference
MCU_REF_DEPS := $(wildcard include/*.h src/*.h ports/*.h $(MCU_DIR)/*.h tests/fixture-settings.h)
$(eval $(call cc-stamp,$(T),hostcc,HOSTCC,))
$(MCU_REF): tests/mcu-reference.c $(MCU_LIB_SRCS) $(MCU_REF_DEPS) $(CONFIG_HEADER) $(T)/hostcc.stamp
	@echo "  HOSTCC  $@"
	@mkdir -p $(@D)
	$(Q)$(HOSTCC) -std=c99 -O2 -Wall -Wextra -I$(T) $(addprefix -I,$(MCU_INCS)) \
	    -o $@ tests/mcu-reference.c $(MCU_LIB_SRCS) -lm

MCU_SIZE_TOOL := $(MCU_CROSS)size
MCU_IMAGES := $(T)/mcu-m4.elf $(T)/mcu-minimal.elf $(T)/mcu-replay.elf
MCU_CHECK = python3 scripts/check-mcu.py --build-dir $(T) --size-tool $(MCU_SIZE_TOOL) --qemu $(QEMU)

# The firmware that scripts/check-parity.py replays (docs/replay.md)
mcu-replay: $(T)/mcu-replay.elf

check-mcu: $(MCU_IMAGES) $(MCU_REF)
	@echo "=== Running the Cortex-M4 image in QEMU ==="
	@$(MCU_CHECK) run

size: $(MCU_IMAGES)
	@echo "=== Cortex-M4 image sizes ==="
	@$(MCU_CHECK) size

.PHONY: check-mcu size mcu-replay
