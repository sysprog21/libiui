/*
 * Probe for the allocation trap (scripts/check-host.sh)
 *
 * Calls the one allocation entry point named by the first argument and returns
 * 0 if the call came back. Linked with trap-alloc.c it must abort; linked
 * without it the C library serves the call, which shows the probe does reach
 * the function. With -l it prints each entry point it has, as "<key> <name>",
 * and returns 0. The optional ones (IUI_TRAP_*) are those the build found in
 * the C library.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
/* mmap and mmap64 are two symbols here, never one through a redirection */
#undef _FILE_OFFSET_BITS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#ifdef IUI_TRAP_MEMALIGN
#include <malloc.h>
#endif

static void list(void)
{
    puts("m malloc\nc calloc\nr realloc\np posix_memalign\na aligned_alloc\nM mmap");
#ifdef IUI_TRAP_MEMALIGN
    puts("e memalign");
#endif
#ifdef IUI_TRAP_VALLOC
    puts("v valloc");
#endif
#if defined(IUI_TRAP_MMAP64) && !defined(mmap64)
    puts("N mmap64");
#endif
}

int main(int argc, char **argv)
{
    void *volatile keep = NULL;
    void *out = NULL;
    void *volatile old = NULL; /* keeps realloc from becoming malloc */

    if (argc != 2)
        return 2;
    if (strcmp(argv[1], "-l") == 0) {
        list();
        return 0;
    }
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
#ifdef IUI_TRAP_MEMALIGN
    case 'e':
        keep = memalign(64, 64);
        break;
#endif
#ifdef IUI_TRAP_VALLOC
    case 'v':
        keep = valloc(64);
        break;
#endif
#if defined(IUI_TRAP_MMAP64) && !defined(mmap64)
    case 'N':
        keep = mmap64(NULL, 4096, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (keep == MAP_FAILED)
            return 3;
        break;
#endif
    default:
        return 2;
    }
    return keep ? 0 : 3;
}
