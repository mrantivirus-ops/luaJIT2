#include "ljx.h"
#include "vm.h"
#include "interpreter/interp_asm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* command-line driver: ljx [file] [--dump]
 * compiles the file, verifies the bytecode (always, while the serialized
 * loader does not exist yet), and runs it through the interpreter. */

static lua_State *mkstate(void) {
    lua_State *L = (lua_State *)ljx_mem_alloc(sizeof *L);
    L->stacksize = 1u << 16;
    L->stack = (Value *)ljx_mem_alloc((size_t)L->stacksize * sizeof(Value));
    L->top = 0;
    L->base = 0;
    L->gtab = NULL;
    L->errval = LJX_NIL;
    L->openupval = NULL;
    L->strtab = NULL;
    L->all = NULL;
    L->bytes = 0;
    L->threshold = 1u << 20;
    return L;
}

static char *slurp(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) { return NULL; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    char *b = (char *)ljx_mem_alloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        ljx_mem_free(b, (size_t)n + 1);
        return NULL;
    }
    fclose(f);
    b[n] = '\0';
    *len = (size_t)n;
    return b;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s file.lua\n", argv[0]);
        return 2;
    }
    size_t len = 0;
    char *src = slurp(argv[1], &len);
    if (src == NULL) {
        fprintf(stderr, "ljx: cannot open %s\n", argv[1]);
        return 2;
    }
    lua_State *L = mkstate();
    L->gtab = ljx_tab_new(L, 0, 16);
    ljx_lib_init(L);

    char *err = NULL;
    Proto *p = ljx_compile(L, src, len, argv[1], &err);
    ljx_mem_free(src, len + 1); /* the source buffer is dead after parse */
    if (p == NULL) {
        fprintf(stderr, "ljx: %s\n", err ? err : "compile error");
        return 1;
    }
    char verr[160];
    if (!ljx_verify(p, verr, sizeof verr)) {
        fprintf(stderr, "ljx: verify: %s\n", verr);
        return 1;
    }
    Closure *cl = ljx_closure_new(L, p);
    int rc;
    if (argc >= 3 && strcmp(argv[2], "--asm") == 0) {
        rc = ljx_exec_asm(L, cl);  /* x86-64 table-dispatch tier */
    } else {
        rc = ljx_exec(L, cl);     /* portable C23 switch tier */
    }
    fflush(stdout);
    return rc;
}
