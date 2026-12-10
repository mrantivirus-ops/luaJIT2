#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>

/* the only place that touches the C allocator.
 * Exhaustion terminates the process: the front end has no way to shed
 * memory.  The runtime allocator will own a soft-failure policy later.
 * Pointers must stay inside the NaN-boxing payload cage (bits 47..0); the
 * clean failure for a cage violation is this diagnostic exit until the
 * runtime owns the portable-profile fallback (LJX-ARCH-001 5.1). */

static void oom(void) {
    fputs("ljx: out of memory\n", stderr);
    exit(1);
}

static void cage_violation(void) {
    fputs("ljx: allocation outside the 48-bit pointer cage\n", stderr);
    exit(1);
}

static void check_cage(const void *p) {
    if ((uintptr_t)p > 0x0000ffffffffffffULL) { cage_violation(); }
}

void *ljx_mem_alloc(size_t n) {
    if (n == 0) { n = 1; }
    void *p = calloc(1, n);
    if (p == NULL) { oom(); }
    check_cage(p);
    return p;
}

void *ljx_mem_realloc(void *p, size_t n) {
    if (n == 0) { n = 1; }
    void *r = realloc(p, n);
    if (r == NULL) { oom(); }
    check_cage(r);
    return r;
}

void ljx_mem_free(const void *p, size_t n) {
    (void)n;
    /* free() is not const-accepting, so drop the view qualifier in the one
     * place that owns allocation policy (HPCS 18.4); local, documented
     * suppression of the mandatory cast-qual diagnostic (HPCS 40.4) */
#if defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wcast-qual"
#endif
    free((void *)p);
#if defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif
}
