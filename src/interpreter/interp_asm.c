/*
 * C bridge for the x86-64 assembly interpreter (LJX-ARCH-001 6.4-6.6).
 *
 * The assembly loop keeps VM state in dedicated registers; every slow
 * or semantic path calls back into C through this file.  The ABI here
 * is internal and stable: helpers receive the VMCtx (which mirrors
 * the VM register file) plus explicit operands, never raw VM regs.
 *
 * Call protocol (identical to portable.c's do_call, which is the
 * oracle): the callee window IS the register window starting at the
 * function slot; a Lua closure's frame starts ABOVE the slot, a C
 * function reads args at win+1 and writes results back to win+1 with
 * nil-fill up to the wanted count.
 */

#include "ljx.h"
#include "interp_asm.h"
#include "vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <inttypes.h>



/* ---- generic operand helpers (mirrors portable.c) ---- */


static bool num_coerce(Value v, double *out) {
    if (val_isnum(v)) {
        *out = val_num(v);
        return true;
    }
    if (val_tag(v) == LJX_TAG_STR) {
        const String *s = (const String *)unbox_ptr(v);
        char buf[64];
        size_t n = s->len < sizeof buf - 1 ? s->len : sizeof buf - 1;
        memcpy(buf, s->data, n);
        buf[n] = '\0';
        char *end = NULL;
        double d = strtod(buf, &end);
        if (end != buf && end != NULL) {
            *out = d;
            return true;
        }
    }
    return false;
}


/* one C-executed instruction on the current frame; returns:
 * 0 ok (frame unchanged: top may have moved), 1 frame replaced
 * (base/cl/top/pc reloaded), 2 error, 3 "do RETURN n=1 at reg a_out */
typedef struct VMCtx {
    lua_State *L;
    Value *stack;
    uint32_t pc;
    Value *base;
    uint32_t top;
    Closure *cl;
    int status;
    uint32_t a_out;   /* code 3: RETURN register */
    Closure *newcl;   /* code 1 */
    Value *newbase;
    uint32_t newtop;
    Value *callwin;     /* results slot for the current frame (asm) */
    uint64_t rbx_save;  /* dispatch table (asm spill slot) */
    uint64_t r15_save;  /* lua_State (asm spill slot) */
} VMCtx;

int ljx_asm_run(VMCtx *vm, Value *callwin);

/* keep in sync with interp.S VMCTX_* offsets */
#define VMCTX_FIELDS   X(L, 0) X(stack, 8) X(pc, 16) X(base, 24) X(top, 32)   X(cl, 40) X(status, 48) X(a_out, 52) X(newcl, 56)   X(newbase, 64) X(newtop, 72)

static Value ljxai_concat(VMCtx *vm, Value *run, uint32_t n) {
    uint64_t total = 0;
    for (uint32_t i = 0; i < n; i++) {
        Value v = run[i];
        if (val_isnum(v)) {
            double d = val_num(v);
            char nb[32];
            if (d == (double)(int64_t)d && fabs(d) < 1e15) {
                total += (uint64_t)snprintf(nb, sizeof nb, "%" PRId64, (int64_t)d);
            } else {
                total += (uint64_t)snprintf(nb, sizeof nb, "%.14g", d);
            }
        } else if (val_tag(v) == LJX_TAG_STR) {
            total += ((const String *)unbox_ptr(v))->len;
        } else {
            vm->status = 1;
            fprintf(stderr, "ljx: attempt to concatenate a non-string\n");
            return LJX_NIL;
        }
        if (total > (1u << 26)) {
            vm->status = 1;
            return LJX_NIL;
        }
    }
    char *buf = (char *)ljx_mem_alloc((size_t)total + 1);
    uint64_t off = 0;
    for (uint32_t i = 0; i < n; i++) {
        Value v = run[i];
        if (val_isnum(v)) {
            double d = val_num(v);
            char nb[32];
            int nl;
            if (d == (double)(int64_t)d && fabs(d) < 1e15) {
                nl = snprintf(nb, sizeof nb, "%" PRId64, (int64_t)d);
            } else {
                nl = snprintf(nb, sizeof nb, "%.14g", d);
            }
            memcpy(buf + off, nb, (size_t)nl);
            off += (uint64_t)nl;
        } else {
            const String *sp = (const String *)unbox_ptr(v);
            memcpy(buf + off, sp->data, sp->len);
            off += sp->len;
        }
    }
    buf[total] = '\0';
    String *rs = ljx_str_new(vm->L, buf, (uint32_t)total);
    ljx_mem_free(buf, (size_t)total + 1);
    return box_ptr(LJX_TAG_STR, rs);
}

static Value rk(const Value *base, const Value *k, uint32_t rk_) {
    return ISK(rk_) ? k[RK_INDEX(rk_)] : base[rk_];
}

static bool rawequal(Value x, Value y) {
    if (val_isnum(x) && val_isnum(y)) {
        return val_num(x) == val_num(y);
    }
    return x == y;
}

static int32_t cmp_order(Value x, Value y) {
    if (val_isnum(x) && val_isnum(y)) {
        const double a = val_num(x);
        const double b = val_num(y);
        if (a < b) { return -1; }
        if (a > b) { return 1; }
        return 0;
    }
    if (val_tag(x) == LJX_TAG_STR && val_tag(y) == LJX_TAG_STR) {
        const String *sa = (const String *)unbox_ptr(x);
        const String *sb = (const String *)unbox_ptr(y);
        uint32_t n = sa->len < sb->len ? sa->len : sb->len;
        int c = memcmp(sa->data, sb->data, n);
        if (c != 0) { return c < 0 ? -1 : 1; }
        return sa->len < sb->len ? -1 : (sa->len == sb->len ? 0 : 1);
    }
    return -2;
}

/* close upvalues at the frame base (asm RETURN path) */
void ljxai_close(VMCtx *vm) {
    ljx_upval_close(vm->L, (uint32_t)(vm->base - vm->stack));
}

int ljxai_step(VMCtx *vm) {
    const Proto *p = vm->cl->p;
    uint32_t i = p->insns[vm->pc];
    if (getenv("LJX_TRACE")) fprintf(stderr, "[step ctx=%p pc=%u op=%u a=%u b=%u c=%u]\n",
        (void*)vm, vm->pc, insn_op(i), insn_a(i), insn_b(i), insn_c(i));
    uint32_t op = insn_op(i), a = insn_a(i), b = insn_b(i), c = insn_c(i);
    Value *base = vm->base;
    vm->pc++;
    switch (op) {
    case OP_POW: {
        double x, y;
        if (num_coerce(rk(base,p->consts,b), &x) &&
            num_coerce(rk(base,p->consts,c), &y)) {
            base[a] = box_num(pow(x, y));
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to perform arithmetic on a non-number\n");
        return 2;
    }
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
    case OP_MOD: case OP_UNM: {
        if (op == OP_UNM) {
            double x;
            if (num_coerce(base[b], &x)) {
                base[a] = box_num(-x);
                return 0;
            }
            vm->status = 1;
            fprintf(stderr, "ljx: attempt to perform arithmetic on a non-number\n");
            return 2;
        }
        double x, y;
        if (num_coerce(rk(base,p->consts,b), &x) &&
            num_coerce(rk(base,p->consts,c), &y)) {
            double r;
            switch (op) {
            case OP_ADD: r = x + y; break;
            case OP_SUB: r = x - y; break;
            case OP_MUL: r = x * y; break;
            case OP_DIV: r = x / y; break;
            default: r = (y == 0) ? (0.0 / 0.0) : (x - floor(x / y) * y); break;
            }
            base[a] = box_num(r);
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to perform arithmetic on a non-number\n");
        return 2;
    }
    case OP_GETTABLE: {
        Value tv = base[b];
        if (val_tag(tv) == LJX_TAG_TAB) {
            base[a] = ljx_tab_get(vm->L, (const Table *)unbox_ptr(tv),
                                 rk(base, p->consts, c));
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to index a non-table\n");
        return 2;
    }
    case OP_SETTABLE: {
        Value tv = base[a];
        if (val_tag(tv) == LJX_TAG_TAB) {
            ljx_tab_set(vm->L, (Table *)unbox_ptr(tv),
                        rk(base, p->consts, b), rk(base, p->consts, c));
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to index a non-table\n");
        return 2;
    }
    case OP_SELF: {
        Value tv = base[b];
        base[a + 1] = tv;
        if (val_tag(tv) == LJX_TAG_TAB) {
            base[a] = ljx_tab_get(vm->L, (const Table *)unbox_ptr(tv),
                                  rk(base, p->consts, c));
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to index a non-table\n");
        return 2;
    }
    case OP_NEWTABLE: {
        Table *t = ljx_tab_new(vm->L, b, c);
        base[a] = box_ptr(LJX_TAG_TAB, t);
        return 0;
    }
    case OP_SETLIST: {
        Value tv = base[a];
        if (val_tag(tv) != LJX_TAG_TAB) {
            vm->status = 1;
            return 2;
        }
        Table *t = (Table *)unbox_ptr(tv);
        uint32_t n = b == 0 ? 1 : b;
        uint32_t st = c * LJX_FPF;
        for (uint32_t k = 0; k < n; k++) {
            ljx_tab_set(vm->L, t, box_num((double)(st + k + 1)),
                        base[a + 1 + k]);
        }
        return 0;
    }
    case OP_CLOSURE: {
        const Proto *cp = p->protos[insn_bx(i)];
        Closure *nc = ljx_closure_new(vm->L, cp);
        for (uint32_t k = 0; k < cp->nupvals; k++) {
            if (cp->upvals[k].instack) {
                nc->upvals[k] = ljx_upval_open(vm->L,
                    (uint32_t)(vm->base - vm->stack) + cp->upvals[k].idx);
            } else {
                nc->upvals[k] = vm->cl->upvals[cp->upvals[k].idx];
            }
        }
        base[a] = box_ptr(LJX_TAG_CLO, nc);
        return 0;
    }
    case OP_EQ: case OP_LT: case OP_LE: {
        Value x2 = rk(base, p->consts, b);
        Value y2 = rk(base, p->consts, c);
        bool res = false;
        if (op == OP_EQ) {
            res = rawequal(x2, y2);
        } else {
            int32_t o = cmp_order(x2, y2);
            if (o == -2) {
                vm->status = 1;
                fprintf(stderr, "ljx: attempt to compare incomparable values\n");
                return 2;
            }
            res = (op == OP_LT) ? (o < 0) : (o <= 0);
        }
        if (res != (a != 0)) { vm->pc++; }
        return 0;
    }
    case OP_TEST:
        if (val_isfalse(base[a]) != (c != 0)) { vm->pc++; }
        return 0;
    case OP_TESTSET:
        if (val_isfalse(base[b]) == (c != 0)) {
            base[a] = base[b];
        } else {
            vm->pc++;
        }
        return 0;
    case OP_GETUPVAL: {
        Upval *uv = vm->cl->upvals[b];
        if (uv == NULL) {
            vm->status = 1;
            fprintf(stderr, "ljx: unbound upvalue\n");
            return 2;
        }
        base[a] = (uv->slot == LJX_UV_CLOSED) ? uv->val
                                             : vm->stack[uv->slot];
        return 0;
    }
    case OP_LOADKX: {
        uint32_t ax = insn_ax(p->insns[vm->pc]);
        vm->pc++;
        base[a] = p->consts[ax];
        return 0;
    }
    case OP_CLOSE:
        ljx_upval_close(vm->L, (uint32_t)(vm->base - vm->stack) + a);
        return 0;
    case OP_CONCAT: {
        base[a] = ljxai_concat(vm, base + b, c);
        return vm->status ? 2 : 0;
    }
    case OP_LEN: {
        Value v = base[b];
        if (val_tag(v) == LJX_TAG_STR) {
            base[a] = box_num((double)((const String *)unbox_ptr(v))->len);
            return 0;
        }
        if (val_tag(v) == LJX_TAG_TAB) {
            base[a] = box_num((double)ljx_tab_len((const Table *)unbox_ptr(v)));
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to take length of a non-table\n");
        return 2;
    }
    case OP_VARARG: {
        uint32_t n = (b == 0) ? 1 : (b - 1);
        for (uint32_t k = 0; k < n; k++) { base[a + k] = LJX_NIL; }
        return 0;
    }
    case OP_TFORCALL: {
        Value itv = base[a];
        if (val_tag(itv) != LJX_TAG_CFUN) {
            vm->status = 1;
            fprintf(stderr, "ljx: 'for' iterator must be a C function\n");
            return 2;
        }
        CFunc *cf = (CFunc *)unbox_ptr(itv);
        CArgs ca;
        ca.L = vm->L;
        ca.v = base + a + 3;      /* separate results window */
        ca.v[0] = base[a + 1];    /* state */
        ca.v[1] = base[a + 2];    /* control */
        ca.n = 2;
        ca.want = c;
        ca.nres = 0;
        if (cf->fn(&ca) != 0) { vm->status = 1; return 2; }
        for (uint32_t k = 0; k < c; k++) {
            base[a + 3 + k] = (k < ca.nres) ? ca.v[k] : LJX_NIL;
        }
        return 0;
    }
    case OP_TFORLOOP:
        if (base[a + 3] == LJX_NIL) {
            vm->pc = (uint32_t)((int32_t)vm->pc + insn_sbx(i));
        } else {
            base[a + 2] = base[a + 3];
        }
        return 0;
    case OP_SETUPVAL: {
        Upval *uv = vm->cl->upvals[b];
        if (uv->slot == LJX_UV_CLOSED) { uv->val = base[a]; }
        else { vm->L->stack[uv->slot] = base[a]; }
        return 0;
    }
    case OP_CALL: {
        /* slow CALL: C callee, or Lua callee with irregular window */
        Value *win = base + a;
        uint32_t narg = (b == 0)
            ? ((vm->top > a + 1) ? (vm->top - a - 1) : 0) : (b - 1);
        Value fv = win[0];
        if (val_tag(fv) == LJX_TAG_CLO) {
            Closure *cl = (Closure *)unbox_ptr(fv);
            const Proto *cp = cl->p;
            for (uint32_t k = narg; k < cp->framesize; k++) { win[1 + k] = LJX_NIL; }
            /* nested asm run of the callee: results land at win */
            VMCtx sub;
            sub.status = 0;            /* only fields read before set */
            sub.a_out = 0;
            sub.L = vm->L;
            sub.stack = vm->stack;
            sub.base = win + 1;
            sub.top = cp->framesize;   /* portable: topidx = framesize */
            sub.cl = cl;
            sub.pc = 0;
            sub.callwin = win;
            sub.newcl = NULL; sub.newbase = NULL; sub.newtop = 0;
            /* pin L->top above the callee window so GC sees the frame
             * (regs above L->top are not scanned otherwise) */
            uint32_t savedtop = vm->L->top;
            vm->L->top = (uint32_t)((win + 1 + cp->framesize) - vm->stack);
            int rc = ljx_asm_run(&sub, win);
            vm->L->top = savedtop;
            if (rc != 0) { vm->status = 1; return 2; }
            /* fixed results: nil-fill from got count; multret: top=a+got */
            uint32_t got = sub.a_out;  /* see below: callee reports nres */
            if (c == 0) {
                vm->top = a + got;
            } else {
                uint32_t w = c - 1;
                for (uint32_t k = 0; k < w; k++) {
                    win[k] = (k < got) ? win[k] : LJX_NIL;
                }
                vm->top = p->framesize;
            }
            return 0;
        }
        if (val_tag(fv) == LJX_TAG_CFUN) {
            CFunc *cf = (CFunc *)unbox_ptr(fv);
            CArgs ca;
            ca.L = vm->L;
            ca.v = win + 1;
            ca.n = narg;
            ca.want = (c == 0) ? 1 : (c - 1);
            ca.nres = 0;
            if (cf->fn(&ca) != 0) { vm->status = 1; return 2; }
            if (c == 0) {
                for (uint32_t k = 0; k < ca.nres; k++) { win[k] = win[1 + k]; }
                vm->top = a + ca.nres;
            } else {
                uint32_t w = c - 1;
                for (uint32_t k = 0; k < w; k++) {
                    win[k] = (k < ca.nres) ? win[1 + k] : LJX_NIL;
                }
                vm->top = p->framesize;
            }
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: attempt to call a non-function value\n");
        return 2;
    }
    case OP_RETURN: {
        uint32_t n = (b == 0) ? 1 : (b - 1);
        ljx_upval_close(vm->L, (uint32_t)(vm->base - vm->stack));
        Value *dst = vm->callwin;
        for (uint32_t k = 0; k < n; k++) { dst[k] = base[a + k]; }
        vm->a_out = n;
        return 5;
    }
    case OP_TAILCALL: {
        Value *twin = base + a;
        uint32_t na = (b == 0)
            ? ((vm->top > a + 1) ? (vm->top - a - 1) : 0) : (b - 1);
        Value fv = twin[0];
        if (val_tag(fv) == LJX_TAG_CFUN) {
            CFunc *cf = (CFunc *)unbox_ptr(fv);
            CArgs ca;
            ca.L = vm->L;
            ca.v = twin + 1;
            ca.n = na;
            ca.want = 1;
            ca.nres = 0;
            if (cf->fn(&ca) != 0) { vm->status = 1; return 2; }
            /* behaves like RETURN 1: close upvalues, deliver to win */
            ljx_upval_close(vm->L, (uint32_t)(vm->base - vm->stack));
            vm->callwin[0] = ca.nres > 0 ? twin[1] : LJX_NIL;
            vm->a_out = 1;
            return 5;
        }
        if (val_tag(fv) != LJX_TAG_CLO) {
            vm->status = 1;
            fprintf(stderr, "ljx: attempt to call a non-function\n");
            return 2;
        }
        Closure *cl2 = (Closure *)unbox_ptr(fv);
        for (uint32_t k = 0; k < na; k++) { twin[k] = twin[k + 1]; }
        for (uint32_t k = na; k < cl2->p->framesize; k++) { twin[k] = LJX_NIL; }
        /* run the callee over the tail window; then behave like
         * RETURN n at a: results to callwin, upvalues closed */
        VMCtx sub;
        sub.status = 0;
        sub.a_out = 0;
        sub.L = vm->L;
        sub.stack = vm->stack;
        sub.base = twin;
        sub.top = cl2->p->framesize;   /* portable: topidx = framesize */
        sub.cl = cl2;
        sub.pc = 0;
        sub.callwin = twin;
        uint32_t savedtop = vm->L->top;
        vm->L->top = (uint32_t)((twin + cl2->p->framesize) - vm->stack);
        int rc = ljx_asm_run(&sub, twin);
        vm->L->top = savedtop;
        if (rc != 0) { vm->status = 1; return 2; }
        uint32_t n = sub.a_out;
        ljx_upval_close(vm->L, (uint32_t)(vm->base - vm->stack));
        Value *dst = vm->callwin;
        for (uint32_t k = 0; k < n; k++) { dst[k] = twin[k]; }
        vm->a_out = n;
        return 5;
    }
    case OP_FORPREP: {
        double init, step;
        if (num_coerce(base[a], &init) && num_coerce(base[a + 2], &step)) {
            base[a] = box_num(init - step);
            vm->pc = (uint32_t)((int32_t)vm->pc + insn_sbx(i));
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: 'for' initial value must be a number\n");
        return 2;
    }
    case OP_FORLOOP: {
        double idx, lim, st;
        if (num_coerce(base[a], &idx) && num_coerce(base[a + 1], &lim) &&
            num_coerce(base[a + 2], &st)) {
            double d = idx + st;
            base[a] = box_num(d);
            if ((st > 0 && d <= lim) || (st < 0 && d >= lim)) {
                base[a + 3] = base[a];
                vm->pc = (uint32_t)((int32_t)vm->pc + insn_sbx(i));
            }
            return 0;
        }
        vm->status = 1;
        fprintf(stderr, "ljx: 'for' control values must be numbers\n");
        return 2;
    }
    default:
        vm->status = 1;
        fprintf(stderr, "ljx: internal: bad opcode %u at pc %u\n", op,
                vm->pc - 1);
        return 2;
    }
}

/* public entry: run the main closure on the asm tier */
int ljx_asm_run(VMCtx *vm, Value *callwin_top);

int ljx_exec_asm(lua_State *L, Closure *cl) {
    VMCtx vm;
    memset(&vm, 0, sizeof vm);
    vm.L = L;
    vm.stack = L->stack;
    Value *win = L->stack + L->top;
    win[0] = box_ptr(LJX_TAG_CLO, cl);
    L->top += 1;
    /* the callee frame starts above the slot; nil-fill the window */
    const Proto *p = cl->p;
    vm.base = win + 1;
    for (uint32_t k = 0; k < p->framesize; k++) { vm.base[k] = LJX_NIL; }
    vm.top = p->framesize;
    vm.cl = cl;
    vm.pc = 0;
    vm.callwin = win;
    L->top = (uint32_t)((win + 1 + p->framesize) - L->stack);
    int rc = ljx_asm_run(&vm, win);
    L->top = 0;
    return rc;
}
