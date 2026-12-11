#define _GNU_SOURCE
#include <signal.h>
#include <setjmp.h>
#include <sys/time.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static sigjmp_buf guard_env;
static volatile sig_atomic_t armed = 0;
static void trap(int sig, siginfo_t *si, void *uc) {
    (void)sig; (void)si; (void)uc;
    if (armed) { armed = 0; siglongjmp(guard_env, 1); }
    return;
}
uint64_t guarded_call(uint64_t (*fn)(void*, uint32_t, void*, void*, void*, void*),
                      void *a, uint32_t b, void *c, void *d, void *e, void *f,
                      uint32_t *faulted) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = trap;
    sa.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGALRM, &sa, NULL);
    struct itimerval it = {{0, 0}, {0, 20000}};  /* 20ms one-shot */
    *faulted = 0;
    setitimer(ITIMER_REAL, &it, NULL);
    if (sigsetjmp(guard_env, 1) == 0) {
        armed = 1;
        uint64_t r = fn(a, b, c, d, e, f);
        armed = 0;
        struct itimerval off = {{0, 0}, {0, 0}};
        setitimer(ITIMER_REAL, &off, NULL);
        return r;
    }
    struct itimerval off = {{0, 0}, {0, 0}};
    setitimer(ITIMER_REAL, &off, NULL);
    *faulted = 1;
    return 0;
}
