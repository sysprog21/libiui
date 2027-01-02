/*
 * Allocation trap for the engine host
 *
 * Linked into the host, these definitions replace the C library's allocator
 * entry points: the first call aborts, so a host that runs to the end never
 * called them (the library and the host use static storage). Memory from mmap
 * is caught too; a call made inside the C library itself, which does not go
 * through these symbols, is not. The program must not use stdio.
 */

#include <stddef.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

/* The definitions below replace library functions, which the C99 headers do not
 * declare (posix_memalign, aligned_alloc), so they have no prototype.
 */
#pragma GCC diagnostic ignored "-Wmissing-prototypes"

static void trap(void)
{
    static const char msg[] = "engine-host: allocation attempted\n";
    (void) !write(2, msg, sizeof(msg) - 1);
    abort();
}

void *malloc(size_t size)
{
    (void) size;
    trap();
    return NULL;
}

void *calloc(size_t count, size_t size)
{
    (void) count, (void) size;
    trap();
    return NULL;
}

void *realloc(void *ptr, size_t size)
{
    (void) ptr, (void) size;
    trap();
    return NULL;
}

int posix_memalign(void **out, size_t align, size_t size)
{
    (void) out, (void) align, (void) size;
    trap();
    return 0;
}

void *aligned_alloc(size_t align, size_t size)
{
    (void) align, (void) size;
    trap();
    return NULL;
}

void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    (void) addr, (void) len, (void) prot, (void) flags, (void) fd, (void) off;
    trap();
    return MAP_FAILED;
}

void free(void *ptr)
{
    if (ptr)
        trap();
}
