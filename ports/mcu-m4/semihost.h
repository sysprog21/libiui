/*
 * ARM semihosting calls (Cortex-M: bkpt 0xAB)
 *
 * The reference port has no UART driver: QEMU started with -semihosting-config
 * enable=on serves these requests on the host. A part without a debugger
 * attached must not call them.
 */

#ifndef MCU_SEMIHOST_H
#define MCU_SEMIHOST_H

#include <stddef.h>
#include <stdint.h>

#define SEMIHOST_OPEN 0x01
#define SEMIHOST_CLOSE 0x02
#define SEMIHOST_WRITE0 0x04
#define SEMIHOST_WRITE 0x05
#define SEMIHOST_READ 0x06
#define SEMIHOST_EXIT_EXTENDED 0x20

#define SEMIHOST_MODE_RB 1 /* "rb" */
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

static inline int semihost_open(const char *path, size_t len, uintptr_t mode)
{
    uintptr_t args[3] = {(uintptr_t) path, mode, len};
    return (int) semihost_call(SEMIHOST_OPEN, args);
}

/* Open a host file for writing; a negative result is an error */
static inline int semihost_open_write(const char *path, size_t len)
{
    return semihost_open(path, len, SEMIHOST_MODE_WB);
}

/* Open a host file for reading; a negative result is an error */
static inline int semihost_open_read(const char *path, size_t len)
{
    return semihost_open(path, len, SEMIHOST_MODE_RB);
}

/* Read @a len bytes; returns the number of bytes that were not read */
static inline size_t semihost_read(int handle, void *data, size_t len)
{
    uintptr_t args[3] = {(uintptr_t) handle, (uintptr_t) data, len};
    return (size_t) semihost_call(SEMIHOST_READ, args);
}

/* Write @a len bytes; returns the number of bytes that were not written */
static inline size_t semihost_write(int handle, const void *data, size_t len)
{
    uintptr_t args[3] = {(uintptr_t) handle, (uintptr_t) data, len};
    return (size_t) semihost_call(SEMIHOST_WRITE, args);
}

/* Returns nonzero when the host failed to close the file, which is when a
 * delayed write error shows up
 */
static inline int semihost_close(int handle)
{
    uintptr_t args[1] = {(uintptr_t) handle};
    return (int) semihost_call(SEMIHOST_CLOSE, args) != 0;
}

/* Write @a value in decimal to @a out (11 bytes at most, no terminator);
 * returns the number of characters
 */
static inline size_t semihost_utoa(char *out, uint32_t value)
{
    char digits[10];
    size_t n = 0, len = 0;
    do {
        digits[n++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value);
    while (n)
        out[len++] = digits[--n];
    return len;
}

/* Print "key=value" on the host console, the line scripts/check-mcu.py reads */
static inline void semihost_put_number(const char *key, uint32_t value)
{
    char line[48];
    size_t len = 0;
    while (key[len] && len < 30)
        line[len] = key[len], len++;
    line[len++] = '=';
    len += semihost_utoa(line + len, value);
    line[len++] = '\n';
    line[len] = '\0';
    semihost_puts(line);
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
