/*
 * Probe for the allocation trap (scripts/check-host.sh)
 *
 * Calls the one allocation entry point named by the first argument and returns
 * 0 if the call came back. Linked with trap-alloc.c it must abort; linked
 * without it the C library serves the call, which shows the probe does reach
 * the function.
 */

#include <stdlib.h>
#include <sys/mman.h>

int main(int argc, char **argv)
{
    void *volatile keep = NULL;
    void *out = NULL;
    void *volatile old = NULL; /* keeps realloc from becoming malloc */

    if (argc != 2)
        return 2;
    switch (argv[1][0]) {
    case 'm':
        keep = malloc(16);
        break;
    case 'c':
        keep = calloc(1, 16);
        break;
    case 'r':
        keep = realloc(old, 16);
        break;
    case 'p':
        if (posix_memalign(&out, 64, 64) != 0)
            return 3;
        keep = out;
        break;
    case 'a':
        keep = aligned_alloc(64, 64);
        break;
    case 'M':
        keep = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (keep == MAP_FAILED)
            return 3;
        break;
    default:
        return 2;
    }
    return keep ? 0 : 3;
}
