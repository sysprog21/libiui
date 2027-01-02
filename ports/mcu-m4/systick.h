/*
 * SysTick as a free-running counter
 *
 * It counts down at the core clock from a 24-bit reload and is polled, never
 * used for interrupts, so the run has no interrupt stack to measure. QEMU
 * advances it from its virtual clock; see docs/mcu.md for what that measures.
 */

#ifndef MCU_SYSTICK_H
#define MCU_SYSTICK_H

#include <stdint.h>

#define SYST_CSR (*(volatile uint32_t *) 0xE000E010u)
#define SYST_RVR (*(volatile uint32_t *) 0xE000E014u)
#define SYST_CVR (*(volatile uint32_t *) 0xE000E018u)
#define SYSTICK_MASK 0x00FFFFFFu

static inline void systick_start(void)
{
    SYST_RVR = SYSTICK_MASK;
    SYST_CVR = 0;
    SYST_CSR = 0x5; /* core clock, counter on, no interrupt */
}

static inline uint32_t systick_now(void)
{
    return SYST_CVR & SYSTICK_MASK;
}

/* Ticks from @a start to @a end, both from systick_now() (it counts down) */
static inline uint32_t systick_elapsed(uint32_t start, uint32_t end)
{
    return (start - end) & SYSTICK_MASK;
}

#endif /* MCU_SYSTICK_H */
