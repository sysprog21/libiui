# mk/mcu-toolchain.mk - Select the Arm bare-metal toolchain
#
# The Cortex-M4 targets use arm-none-eabi-gcc from the PATH. Set
# MCU_TOOLCHAIN_BIN (environment or make variable) to the bin directory of
# another installation to put it ahead of the PATH.

ifndef _MK_MCU_TOOLCHAIN_INCLUDED
_MK_MCU_TOOLCHAIN_INCLUDED := 1

# The emulator that runs the images (check-mcu, check-parity)
QEMU ?= qemu-system-arm

ifneq ($(MCU_TOOLCHAIN_BIN),)
    export PATH := $(MCU_TOOLCHAIN_BIN):$(PATH)
endif

endif
