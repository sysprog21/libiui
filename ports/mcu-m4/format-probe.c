/*
 * Formatting probe of the Cortex-M4 reference port
 *
 * Prints the same lines with one of three formatters, picked when it is built:
 * the library's own (src/format.inc), newlib-nano's integer `snprintf()`, or
 * newlib-nano's with floating point (`-u _printf_float`), so that
 * scripts/check-format-probe.py can compare what each links and prints. The
 * probe has no library and no heap of its own; the C library versions need the
 * heap that link-probe.ld defines. It is not part of any firmware image.
 */

#include "semihost.h"

#ifdef PROBE_C_LIBRARY
#include <stdio.h>
#define FORMAT snprintf
#else
#include "internal.h"
#define FORMAT iui_format
#endif

/* Arguments the compiler cannot see through, so that nothing is folded away */
static volatile int sint = -1234;
static volatile unsigned uint = 4000000000u;
static volatile long slong = -2000000000L;
static volatile char letter = 'Q';
static const char *volatile word = "probe";
#ifdef PROBE_FLOAT
static volatile float reals[] = {0.f, 1.5f, -2.25f, 3.14159f, 123456.789f};
#endif

static void emit(const char *line)
{
    semihost_puts(line);
    semihost_puts("\n");
}

int main(void)
{
    char line[96];
    const char *w = word;

    /* What every formatter prints alike */
    FORMAT(line, sizeof(line), "int %d|%5d|%-5d|%05d|%+d", sint, sint, sint,
           sint, sint);
    emit(line);
    FORMAT(line, sizeof(line), "uint %u|%x|%X|%08x", uint, uint, uint, uint);
    emit(line);
    FORMAT(line, sizeof(line), "long %ld|%lu", slong, (unsigned long) uint);
    emit(line);
    FORMAT(line, sizeof(line), "text %c|%s|%8s|%-8s|%.3s|%%", letter, w, w, w,
           w);
    emit(line);

#ifdef PROBE_FLOAT
    /* Only the builds that format floating point */
    for (unsigned i = 0; i < sizeof(reals) / sizeof(reals[0]); i++) {
        FORMAT(line, sizeof(line), "real %f|%.1f|%.3f|%8.2f", (double) reals[i],
               (double) reals[i], (double) reals[i], (double) reals[i]);
        emit(line);
    }
#endif

    semihost_puts("result=ok\n");
    return 0;
}
