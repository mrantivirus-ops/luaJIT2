#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>

/* the only place that touches the C allocator.
 * Exhaustion terminates the process: the front end has no way to shed
 * memory.  The runtime allocator will own a soft-failure policy later. */

static void oom(void) {
    fputs("ljx: out of memory\n", stderr);
    exit(1);
}

void *ljx_mem_alloc(size_t n) {
    if (n == 0) { n = 1; }
    void *p = calloc(1, n);
    if (p == NULL) { oom(); }
    return p;
}

void *ljx_mem_realloc(void *p, size_t n) {
    if (n == 0) { n = 1; }
    void *r = realloc(p, n);
    if (r == NULL) { oom(); }
    return r;
}

void ljx_mem_free(void *p, size_t n) {
    (void)n;
    free(p);
}
