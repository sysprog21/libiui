/*
 * ARM semihosting calls (Cortex-M: bkpt 0xAB)
 *
 * The reference port has no UART driver: QEMU started with
 * -semihosting-config enable=on serves these requests on the host. A part
 * without a debugger attached must not call them.
 */

#ifndef MCU_SEMIHOST_H
#define MCU_SEMIHOST_H

#include <stddef.h>
#include <stdint.h>

#define SEMIHOST_OPEN 0x01
#define SEMIHOST_CLOSE 0x02
#define SEMIHOST_WRITE0 0x04
#define SEMIHOST_WRITE 0x05
#define SEMIHOST_EXIT_EXTENDED 0x20

#define SEMIHOST_MODE_WB 5 /* "wb" */

static inline intptr_t semihost_call(uintptr_t op, const void *arg)
{
    register uintptr_t r0 __asm__("r0") = op;
    register const void *r1 __asm__("r1") = arg;
    __asm__ volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
    return (intptr_t) r0;
}

/* Print a NUL-terminated string on the host console */
static inline void semihost_puts(const char *s)
{
    semihost_call(SEMIHOST_WRITE0, s);
}

/* Open a host file for writing; a negative result is an error */
static inline int semihost_open_write(const char *path, size_t len)
{
    uintptr_t args[3] = {(uintptr_t) path, SEMIHOST_MODE_WB, len};
    return (int) semihost_call(SEMIHOST_OPEN, args);
}

/* Write @a len bytes; returns the number of bytes that were not written */
static inline size_t semihost_write(int handle, const void *data, size_t len)
{
    uintptr_t args[3] = {(uintptr_t) handle, (uintptr_t) data, len};
    return (size_t) semihost_call(SEMIHOST_WRITE, args);
}

static inline void semihost_close(int handle)
{
    uintptr_t args[1] = {(uintptr_t) handle};
    semihost_call(SEMIHOST_CLOSE, args);
}

/* Stop the machine; QEMU exits with @a code */
static inline void semihost_exit(int code)
{
    /* ADP_Stopped_ApplicationExit, with the exit status as second word */
    uintptr_t args[2] = {0x20026, (uintptr_t) code};
    semihost_call(SEMIHOST_EXIT_EXTENDED, args);
    for (;;)
        ;
}

#endif /* MCU_SEMIHOST_H */
