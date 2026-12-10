/* smoke driver: compiles sample programs through ljx_compile and dumps the
 * encoded bytecode; checks structural invariants and expected failures */
#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

static const char *const opname[OP__COUNT] = {
    "MOVE", "LOADK", "LOADKX", "LOADNIL", "LOADBOOL",
    "ADD", "SUB", "MUL", "DIV", "MOD", "POW", "UNM",
    "NOT", "EQ", "LT", "LE", "TEST", "TESTSET",
    "JMP", "FORPREP", "FORLOOP", "TFORCALL", "TFORLOOP",
    "NEWTABLE", "GETTABLE", "SETTABLE", "SELF", "SETLIST",
    "GETGLOBAL", "SETGLOBAL", "GETUPVAL", "SETUPVAL",
    "CALL", "TAILCALL", "RETURN", "VARARG",
    "CLOSURE", "CLOSE", "CONCAT", "LEN", "EXTRAARG"
};

enum { FMT_ABC, FMT_ABX, FMT_ASBX, FMT_AX, FMT_AB, FMT_A, FMT_AC };
static const uint8_t opfmt[OP__COUNT] = {
    FMT_AB, FMT_ABX, FMT_A, FMT_AB, FMT_ABC,
    FMT_ABC, FMT_ABC, FMT_ABC, FMT_ABC, FMT_ABC, FMT_ABC, FMT_AB,
    FMT_AB, FMT_ABC, FMT_ABC, FMT_ABC, FMT_AC, FMT_ABC,
    FMT_ASBX, FMT_ASBX, FMT_ASBX, FMT_AC, FMT_ASBX,
    FMT_ABC, FMT_ABC, FMT_ABC, FMT_ABC, FMT_ABC,
    FMT_ABX, FMT_ABX, FMT_AB, FMT_AB,
    FMT_ABC, FMT_AB, FMT_AB, FMT_AB,
    FMT_ABX, FMT_A, FMT_ABC, FMT_AB, FMT_AX
};

/* ops whose B/C fields are RK operands (bit 8 = K selector) */
static bool op_rkb[OP__COUNT];  /* ADD..POW, EQ, LT, LE, SETTABLE */
static bool op_rkc[OP__COUNT];  /* ADD..POW, EQ, LT, LE, GETTABLE, SETTABLE, SELF */

static void rk_init(void) {
    const uint32_t rkb_ops[] = { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_POW,
                                OP_EQ, OP_LT, OP_LE, OP_SETTABLE };
    const uint32_t rkc_ops[] = { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_POW,
                                OP_EQ, OP_LT, OP_LE, OP_SETTABLE,
                                OP_GETTABLE, OP_SELF };
    for (size_t i = 0; i < sizeof rkb_ops / sizeof rkb_ops[0]; i++) {
        op_rkb[rkb_ops[i]] = true;
    }
    for (size_t i = 0; i < sizeof rkc_ops / sizeof rkc_ops[0]; i++) {
        op_rkc[rkc_ops[i]] = true;
    }
}

static void print_rk(const Proto *p, uint32_t x) {
    if (ISK(x)) {
        uint32_t k = RK_INDEX(x);
        if (k < p->nconst) {
            Value v = p->consts[k];
            if (val_isnum(v)) {
                printf("K%" PRIu32 "(%.14g)", k, val_num(v));
            } else if (val_tag(v) == LJX_TAG_STR) {
                String *s = (String *)unbox_ptr(v);
                printf("K%" PRIu32 "(\"%.*s\")", k,
                       (int)(s->len < 24u ? s->len : 24u), s->data);
            } else {
                printf("K%" PRIu32, k);
            }
        } else {
            printf("K%" PRIu32 "!", k);
        }
    } else {
        printf("R%" PRIu32, x);
    }
}

static int check_proto(const Proto *p, const char *name, int depth) {
    int fails = 0;
    printf("--- %s (nins=%u nconst=%u nprotos=%u framesize=%u nparams=%u "
           "nupvals=%u flags=%u)\n",
           name, p->nins, p->nconst, p->nprotos, p->framesize, p->nparams,
           p->nupvals, p->flags);
    if (p->framesize == 0 || p->framesize > MAXREGS) {
        printf("FAIL %s: bad framesize %u\n", name, p->framesize);
        fails++;
    }
    if (p->nins == 0) {
        printf("FAIL %s: empty code\n", name);
        fails++;
    }
    for (uint32_t pc = 0; pc < p->nins; pc++) {
        uint32_t i = p->insns[pc];
        uint32_t op = insn_op(i);
        if (op >= OP__COUNT) {
            printf("FAIL %s: bad opcode %u at pc=%u\n", name, op, pc);
            fails++;
            continue;
        }
        printf("%4u  [%4u] %-9s", pc, p->lines[pc], opname[op]);
        switch (opfmt[op]) {
        case FMT_ABC:
            printf("A=%-3u B=", insn_a(i));
            if (op_rkb[op]) { print_rk(p, insn_b(i)); }
            else { printf("%-3u", insn_b(i)); }
            printf(" C=");
            if (op_rkc[op]) { print_rk(p, insn_c(i)); }
            else { printf("%-3u", insn_c(i)); }
            break;
        case FMT_ABX:
            printf("A=%-3u Bx=%u", insn_a(i), insn_bx(i));
            if (insn_bx(i) >= p->nconst && (op == OP_LOADK || op == OP_GETGLOBAL ||
                                            op == OP_SETGLOBAL)) {
                printf(" !");
                fails++;
            }
            break;
        case FMT_ASBX:
            printf("A=%-3u sBx=%d", insn_a(i), insn_sbx(i));
            break;
        case FMT_AX:
            printf("Ax=%u", insn_ax(i));
            break;
        case FMT_AB:
            printf("A=%-3u B=%u", insn_a(i), insn_b(i));
            break;
        case FMT_A:
            printf("A=%u", insn_a(i));
            break;
        case FMT_AC:
            printf("A=%-3u C=%u", insn_a(i), insn_c(i));
            break;
        default:
            break;
        }
        if (op == OP_JMP || op == OP_FORPREP || op == OP_FORLOOP ||
            op == OP_TFORLOOP) {
            /* jump targets must land inside the code array */
            int64_t tgt = (int64_t)pc + 1 + insn_sbx(i);
            if (tgt < 0 || tgt >= (int64_t)p->nins) {
                printf("  !jump-target=%" PRId64, tgt);
                fails++;
            }
        }
        if (op == OP_CLOSURE && insn_bx(i) >= p->nprotos) {
            printf(" !");
            fails++;
        }
        printf("\n");
    }
    if (depth > 8) { return fails; }
    for (uint32_t i = 0; i < p->nprotos; i++) {
        char sub[256];
        snprintf(sub, sizeof sub, "%s.proto[%u]", name, i);
        fails += check_proto(p->protos[i], sub, depth + 1);
    }
    return fails;
}

static lua_State *state_new(void) {
    lua_State *L = (lua_State *)ljx_mem_alloc(sizeof *L);
    L->stacksize = 4096;
    L->stack = (Value *)ljx_mem_alloc((size_t)L->stacksize * sizeof(Value));
    L->top = 0;
    L->base = 0;
    return L;
}

static const char *const cases_ok[] = {
    "return 1 + 2 * 3 - 4 / 5 % 6 ^ 7",
    "return -x ^ 2, not a == b, a < b <= c > d >= e, a ~= b",
    "local a, b = 1, 2 a, b = b, a local t = {} t.x = 1 t[1] = 2 t[t] = t "
    "return t.x + t[1] + #t",
    "local s = 'a' .. 'b' .. c return s .. s",
    "while a < 10 do a = a + 1 if a == 5 then break end end "
    "repeat a = a - 1 until a <= 0 "
    "for i = 1, 10, 2 do f(i) end "
    "for i = 10, 1, -1 do f(i) end "
    "for k, v in pairs(t) do g(k, v) end",
    "if a then f() elseif b then g() else h() end",
    "local function fib(n) if n < 2 then return n end "
    "return fib(n-1) + fib(n-2) end return fib(10)",
    "local function mk(x) return function(y) return function(z) "
    "return x + y + z end end end return mk(1)(2)(3)",
    "local function g(...) return ... end local function h(a, ...) "
    "return g(a, ...) end return h(1, 2, 3)",
    "local function f() return 1, 2 end local a, b = f() local t = "
    "{f(), f()} return select and a or b",
    "local t = {1, 2, 3, x = 1, y = 2, [f(1)] = 3, 4, ['k'] = v}",
    "local t = {1, 2;}",
    "local t = {n = 0} function t:m(a, b) return self.n + a + b end "
    "return t:m(1, 2) t:m{1}",
    "local function tail(a) if a == 0 then return 0 end "
    "return tail(a - 1) end return tail(100)",
    "print 'str' print [[long]] h \"lit\"",
    "a = b x = a",
    "return ((f))()((g))()",
    "for i=1,10 do local u = i end",
    "local t = {1,2,3} return #t > 0 and t[1] or t[#t]",
};

static const char *const cases_err[] = {
    "x = = 1",
    "if then end",
    "local 1 = 2",
    "return 1 +",
    "f(",
    "while do end",
    "for i= do end",
    "return ]",
    "do end end",
    "a.b.c. = 1",
    "local t = {;}",
    "local t = {x = 1, ;}",
};

int main(void) {
    rk_init();
    int fails = 0;
    lua_State *L = state_new();
    for (size_t c = 0; c < sizeof cases_ok / sizeof cases_ok[0]; c++) {
        char name[32];
        snprintf(name, sizeof name, "ok[%zu]", c);
        char *err = NULL;
        Proto *p = ljx_compile(L, cases_ok[c], strlen(cases_ok[c]), name, &err);
        if (p == NULL) {
            printf("FAIL ok[%zu]: compile error: %s\n",
                   c, err ? err : "(null)");
            fails++;
        } else {
            printf("=== case ok[%zu]: %s\n", c, cases_ok[c]);
            fails += check_proto(p, name, 0);
        }
    }
    for (size_t c = 0; c < sizeof cases_err / sizeof cases_err[0]; c++) {
        char *err = NULL;
        Proto *p = ljx_compile(L, cases_err[c], strlen(cases_err[c]),
                              "bad", &err);
        if (p != NULL || err == NULL) {
            printf("FAIL err[%zu]: expected rejection of: %s\n",
                   c, cases_err[c]);
            fails++;
        } else {
            printf("=== case err[%zu] rejected: %s\n", c, cases_err[c]);
        }
    }
    printf("%s: %d failures\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
