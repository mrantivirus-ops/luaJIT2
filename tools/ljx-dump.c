/* bytecode dumper: ljx-dump file.lua -> instruction listing of every proto */
#include "ljx.h"
#include "vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* stub VM entries: the dumper never executes */
int ljx_pcall(lua_State *L, Value *win, uint32_t narg, uint32_t *got) {
    (void)L; (void)win; (void)narg; (void)got;
    return 1;
}
void ljx_throw(lua_State *L, Value v) { (void)L; (void)v; }
int ljx_exec(lua_State *L, Closure *cl) { (void)L; (void)cl; return 1; }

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
    L->threshold = ~(uint64_t)0;
    return L;
}

static const char *opname[64] = {
    "MOVE", "LOADK", "LOADKX", "LOADNIL", "LOADBOOL", "ADD", "SUB", "MUL",
    "DIV", "MOD", "POW", "UNM", "NOT", "EQ", "LT", "LE", "TEST", "TESTSET",
    "JMP", "FORPREP", "FORLOOP", "TFORCALL", "TFORLOOP", "NEWTABLE",
    "GETTABLE", "SETTABLE", "SELF", "SETLIST", "GETGLOBAL", "SETGLOBAL",
    "GETUPVAL", "SETUPVAL", "CALL", "TAILCALL", "RETURN", "VARARG",
    "CLOSURE", "CLOSE", "CONCAT", "LEN", "EXTRAARG"
};

static void dump_proto(const Proto *p, int depth) {
    printf("proto %.*s fs=%u nparam=%u nup=%u\n",
           p->dbgname && p->dbgname->len ? (int)p->dbgname->len : 4,
           p->dbgname && p->dbgname->len ? p->dbgname->data : "main",
           p->framesize, p->nparams, p->nupvals);
    for (uint32_t i = 0; i < p->nins; i++) {
        uint32_t w = p->insns[i];
        uint32_t op = insn_op(w);
        printf("  %4u: %-10s A=%-3u B=%-4u C=%-4u", i,
               op < 42 ? opname[op] : "?", insn_a(w), insn_b(w), insn_c(w));
        if (op == OP_JMP || op == OP_FORPREP || op == OP_FORLOOP ||
            op == OP_TFORLOOP) {
            printf(" sbx=%d", insn_sbx(w));
        }
        printf("\n");
    }
    for (uint32_t k = 0; k < p->nprotos; k++) {
        dump_proto(p->protos[k], depth + 1);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s file.lua\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) { fprintf(stderr, "cannot open\n"); return 2; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *src = (char *)malloc((size_t)n + 1);
    fread(src, 1, (size_t)n, f);
    fclose(f);
    src[n] = '\0';
    lua_State *L = mkstate();
    L->gtab = ljx_tab_new(L, 0, 16);
    char *err = NULL;
    Proto *p = ljx_compile(L, src, (size_t)n, argv[1], &err);
    if (p == NULL) {
        fprintf(stderr, "compile: %s\n", err ? err : "?");
        return 1;
    }
    char verr[160];
    if (!ljx_verify(p, verr, sizeof verr)) {
        printf("verify failed: %s\n", verr);
        /* dump anyway for debugging */
    }
    dump_proto(p, 0);
    return 0;
}
