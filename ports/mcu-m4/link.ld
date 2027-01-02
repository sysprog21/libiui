/*
 * Memory map of the reference port: QEMU machine mps2-an386 (Cortex-M4).
 *
 * Code and constants live in the ZBT SSRAM1 window at 0x00000000 (the part's
 * flash). All RAM is the 64 KiB window at 0x20000000: the static data, then
 * the stack, which grows down from the end. The window is the budget, so a
 * build whose .data and .bss do not fit fails to link.
 */

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

ENTRY(Reset_Handler)

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .ARM.exidx :
    {
        *(.ARM.exidx*)
    } > FLASH

    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(8);
        _sdata = .;
        *(.data*)
        . = ALIGN(8);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        . = ALIGN(8);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(8);
        _ebss = .;
    } > RAM

    /* What is left of RAM is the stack; startup paints it to measure its use */
    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
