/* dump ljx_trace ring buffer at SIGSEGV; symbols found via link map */
#define _GNU_SIZE_T
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <link.h>
static unsigned long *tr, *trn;
static int cb(struct dl_phdr_info *info, size_t size, void *data) {
    /* ljx_trace at offset 0x1e3c0 in the exe (nm), exe base = info->dlpi_addr */
    if (info->dlpi_addr == 0) { /* keep first entry */ }
    return 0;
}
static void handler(int sig, siginfo_t *si, void *uc) {
    fprintf(stderr, "CRASH addr=%p\n", si->si_addr);
    /* executable is a PIE: find load base via dl_iterate_phdr first entry */
    struct dl_phdr_info first;
    memset(&first, 0, sizeof first);
    dl_iterate_phdr(cb, &first);
    /* fallback: use /proc/self/maps head */
    FILE *f = fopen("/proc/self/maps", "r");
    unsigned long base = 0;
    if (f) {
        char line[256];
        if (fgets(line, sizeof line, f)) {
            sscanf(line, "%lx-", &base);
        }
        fclose(f);
    }
    ucontext_t *u = (ucontext_t *)uc;
    unsigned long rsp = u->uc_mcontext.gregs[REG_RSP];
    fprintf(stderr, "RIP=%#lx RSP=%#lx RBP=%#lx R13=%#lx R12=%#lx RBX=%#lx R15=%#lx\n",
        u->uc_mcontext.gregs[REG_RIP], rsp,
        u->uc_mcontext.gregs[REG_RBP], u->uc_mcontext.gregs[REG_R13],
        u->uc_mcontext.gregs[REG_R12], u->uc_mcontext.gregs[REG_RBX],
        u->uc_mcontext.gregs[REG_R15]);
    unsigned long r13 = u->uc_mcontext.gregs[REG_R13];
    if (r13 > 0x10000) {
        unsigned long *ins = (unsigned long *)r13;
        fprintf(stderr, "words at R13 (6): ");
        for (int k = 0; k < 6; k++) fprintf(stderr, "%016lx ", ins[k]);
        fprintf(stderr, "\nR13=%#lx (op would be %lu)\n", r13, ins[0] >> 26);
    }
    unsigned long ctxp = u->uc_mcontext.gregs[REG_RBX];
    fprintf(stderr, "ctx at RBX:\n");
    unsigned long *cq = (unsigned long *)ctxp;
    for (int k = 0; k < 13; k++) fprintf(stderr, "  +%d: %#lx\n", k*8, cq[k]);
    fprintf(stderr, "stack at RSP (0..12 qwords up):\n");
    unsigned long *sp = (unsigned long *)rsp;
    for (int k = 0; k < 13; k++) {
        fprintf(stderr, "  +%d: %#lx\n", k*8, sp[k]);
    }
    fprintf(stderr, "exe base=%#lx\n", base);
    tr = (unsigned long *)(base + 0x1e3c0);
    trn = (unsigned long *)(base + 0x2e3c0);
    unsigned long n = *trn;
    fprintf(stderr, "trace n=%lu last 24 (word,pc):\n", n);
    for (unsigned long i = n >= 24 ? n - 24 : 0; i < n; i++) {
        fprintf(stderr, "  [%lu] w=0x%08lx op=%lu pc=%#lx\n",
            i, (unsigned)tr[i*2], tr[i*2] >> 26, tr[i*2+1]);
    }
    (void)uc;
    _exit(139);
}
__attribute__((constructor)) static void init(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
}
