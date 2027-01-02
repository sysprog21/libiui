/* Stack measurement of the reference port (see startup.c) */

#ifndef MCU_STARTUP_H
#define MCU_STARTUP_H

#include <stddef.h>

/* Bytes of stack used at the deepest point so far, measured from the words the
 * startup code painted; call it at the end of the run
 */
size_t startup_stack_peak_bytes(void);

/* Bytes of RAM between .bss and the top of RAM: the most the stack could use */
size_t startup_stack_free_bytes(void);

#endif /* MCU_STARTUP_H */
