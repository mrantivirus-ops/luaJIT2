/* crash-context dumper: install SIGSEGV handler, print VM regs */
#define _GNU_SOURCE
#include <signal.h>
#include <ucontext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void handler(int sig, siginfo_t *si, void *uc) {
    ucontext_t *u = (ucontext_t *)uc;
    fprintf(stderr, "CRASH addr=%p\n", si->si_addr);
    fprintf(stderr, "RAX=%llx RBX=%llx RCX=%llx RDX=%llx\n",
        (unsigned long long)u->uc_mcontext.gregs[REG_RAX],
        (unsigned long long)u->uc_mcontext.gregs[REG_RBX],
        (unsigned long long)u->uc_mcontext.gregs[REG_RCX],
        (unsigned long long)u->uc_mcontext.gregs[REG_RDX]);
    fprintf(stderr, "R13=%llx R12=%llx R11=%llx R10=%llx RBP=%llx R15=%llx R14=%llx RIP=%llx\n",
        (unsigned long long)u->uc_mcontext.gregs[REG_R13],
        (unsigned long long)u->uc_mcontext.gregs[REG_R12],
        (unsigned long long)u->uc_mcontext.gregs[REG_R11],
        (unsigned long long)u->uc_mcontext.gregs[REG_R10],
        (unsigned long long)u->uc_mcontext.gregs[REG_RBP],
        (unsigned long long)u->uc_mcontext.gregs[REG_R15],
        (unsigned long long)u->uc_mcontext.gregs[REG_R14],
        (unsigned long long)u->uc_mcontext.gregs[REG_RIP]);
    _exit(139);
}
__attribute__((constructor)) static void init(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
}
