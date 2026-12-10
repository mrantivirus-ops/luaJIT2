/* narrow down which fragment of a source line fails to compile;
 * -f FILE... mode reads files instead of taking sources as argv */
#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static lua_State *mkstate(void) {
    lua_State *L = (lua_State *)ljx_mem_alloc(sizeof *L);
    L->stacksize = 256;
    L->stack = (Value *)ljx_mem_alloc((size_t)L->stacksize * sizeof(Value));
    L->top = 0;
    L->base = 0;
    return L;
}

static char *slurp(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) { return NULL; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    char *b = (char *)ljx_mem_alloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        return NULL;
    }
    fclose(f);
    *len = (size_t)n;
    return b;
}

static int file_mode(lua_State *L, int start, char **argv, int argc) {
    int ok = 0, bad = 0;
    for (int i = start; i < argc; i++) {
        size_t len = 0;
        char *src = slurp(argv[i], &len);
        if (src == NULL) {
            printf("SKIP %s\n", argv[i]);
            continue;
        }
        char *err = NULL;
        Proto *p = ljx_compile(L, src, len, argv[i], &err);
        if (p != NULL) {
            ok++;
        } else {
            bad++;
            printf("ERR  %s: %s\n", argv[i], err != NULL ? err : "?");
        }
    }
    printf("compiled: %d ok, %d failed\n", ok, bad);
    return bad != 0;
}

int main(int argc, char **argv) {
    lua_State *L = mkstate();
    if (argc > 2 && strcmp(argv[1], "-f") == 0) {
        return file_mode(L, 2, argv, argc);
    }
    for (int i = 1; i < argc; i++) {
        char *err = NULL;
        Proto *p = ljx_compile(L, argv[i], strlen(argv[i]), "probe", &err);
        printf("%-60s -> %s%s\n", argv[i], p != NULL ? "OK" : "ERR",
               p != NULL ? "" : (err != NULL ? err : " (null)"));
    }
    return 0;
}
