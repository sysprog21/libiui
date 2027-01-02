/*
 * Startup for the Cortex-M4 reference port: vector table, C runtime setup and
 * stack measurement. Nothing runs before main() but this file.
 */

#include <stddef.h>
#include <stdint.h>

#include "semihost.h"
#include "startup.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
extern int main(void);

#define STACK_PAINT 0xA5A5A5A5u
/* Words left unpainted below the stack pointer when the paint runs */
#define STACK_PAINT_GAP 16

/* Coprocessor access control: full access to CP10 and CP11 (the FPU) */
#define SCB_CPACR (*(volatile uint32_t *) 0xE000ED88u)

void Reset_Handler(void);

/* Any exception other than reset is a failure of the port */
static void fault_handler(void)
{
    semihost_puts("fault: unexpected exception\n");
    semihost_exit(3);
}

__attribute__((section(".vectors"),
               used)) static void (*const vectors[16])(void) = {
    (void (*)(void)) &_estack, /* initial stack pointer */
    Reset_Handler,
    fault_handler, /* NMI */
    fault_handler, /* HardFault */
    fault_handler, /* MemManage */
    fault_handler, /* BusFault */
    fault_handler, /* UsageFault */
};

void Reset_Handler(void)
{
    /* First, before any code that the compiler may give a VFP instruction */
    SCB_CPACR |= 0xFu << 20;
    __asm__ volatile("dsb\n\tisb" ::: "memory");

    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;)
        *dst++ = *src++;
    for (uint32_t *dst = &_sbss; dst < &_ebss;)
        *dst++ = 0;

    /* Paint the free RAM below the stack pointer, so that the words main()
     * touches show how deep the stack went
     */
    uint32_t *sp;
    __asm__ volatile("mov %0, sp" : "=r"(sp));
    for (uint32_t *p = &_ebss; p < sp - STACK_PAINT_GAP; p++)
        *p = STACK_PAINT;

    semihost_exit(main());
}

size_t startup_stack_peak_bytes(void)
{
    const uint32_t *p = &_ebss;
    while (p < &_estack && *p == STACK_PAINT)
        p++;
    return (size_t) ((const uint8_t *) &_estack - (const uint8_t *) p);
}

size_t startup_stack_free_bytes(void)
{
    return (size_t) ((const uint8_t *) &_estack - (const uint8_t *) &_ebss);
}
