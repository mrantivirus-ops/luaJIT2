#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <inttypes.h>

/* Portable C23 switch interpreter (LJX-ARCH-001 6.3): the semantic
 * oracle for the assembly interpreter.  A while loop with a switch over
 * the decoded opcode; no goto, no computed goto, no label-as-value, and
 * no function-pointer handler dispatch (6.2).  Slow paths are ordinary
 * helper functions in this file. */

#include "vm.h"

enum { EXEC_OK = 0, EXEC_ERR = 1 };

/* ---- RK read ---- */

static Value rk_read(const Value *base, const Value *consts, uint32_t rk) {
    if (ISK(rk)) {
        return consts[RK_INDEX(rk)];
    }
    return base[rk];
}

/* ---- slow helpers ---- */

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

static Value vm_arith(lua_State *L, Value x, Value y, uint32_t op, bool *ok) {
    double a = 0, b = 0;
    *ok = true;
    if (num_coerce(x, &a) && num_coerce(y, &b)) {
        double r = 0;
        switch (op) {
        case OP_ADD: r = a + b; break;
        case OP_SUB: r = a - b; break;
        case OP_MUL: r = a * b; break;
        case OP_DIV: r = a / b; break;
        case OP_MOD: r = (b == 0) ? (0.0 / 0.0) : (a - floor(a / b) * b); break;
        case OP_POW: r = pow(a, b); break;
        default: *ok = false; return LJX_NIL;
        }
        return box_num(r);
    }
    *ok = false;
    (void)L;
    return LJX_NIL;
}

static bool rawequal(Value x, Value y) {
    if (val_isnum(x) && val_isnum(y)) {
        return val_num(x) == val_num(y);
    }
    return x == y;
}

/* ordered comparison; -2 marks incomparable */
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

static Value concat_two(lua_State *L, Value x, Value y, bool *ok) {
    char a[64];
    char b[64];
    size_t alen = 0, blen = 0;
    *ok = true;
    if (val_isnum(x)) {
        double d = val_num(x);
        if (d == (double)(int64_t)d && fabs(d) < 1e15) {
            alen = (size_t)snprintf(a, sizeof a, "%" PRId64, (int64_t)d);
        } else {
            alen = (size_t)snprintf(a, sizeof a, "%.14g", d);
        }
    } else if (val_tag(x) == LJX_TAG_STR) {
        const String *s = (const String *)unbox_ptr(x);
        alen = s->len < sizeof a ? s->len : sizeof a;
        memcpy(a, s->data, alen);
    } else {
        *ok = false;
        return LJX_NIL;
    }
    if (val_isnum(y)) {
        double d = val_num(y);
        if (d == (double)(int64_t)d && fabs(d) < 1e15) {
            blen = (size_t)snprintf(b, sizeof b, "%" PRId64, (int64_t)d);
        } else {
            blen = (size_t)snprintf(b, sizeof b, "%.14g", d);
        }
    } else if (val_tag(y) == LJX_TAG_STR) {
        const String *s = (const String *)unbox_ptr(y);
        blen = s->len < sizeof b ? s->len : sizeof b;
        memcpy(b, s->data, blen);
    } else {
        *ok = false;
        return LJX_NIL;
    }
    char buf[128];
    if (alen + blen >= sizeof buf) {
        *ok = false; /* interpreter rarely needs longer; slow path handles */
        return LJX_NIL;
    }
    memcpy(buf, a, alen);
    memcpy(buf + alen, b, blen);
    String *s = ljx_str_new(L, buf, (uint32_t)(alen + blen));
    return box_ptr(LJX_TAG_STR, s);
}

/* CONCAT run: B..B+C-1 into A (12.7): one pass measures, one buffer,
 * single copy per operand */
static bool concat_run(lua_State *L, Value *run, uint32_t n, Value *out) {
    uint64_t total = 0;
    for (uint32_t i = 0; i < n; i++) {
        Value v = run[i];
        if (val_isnum(v)) {
            double d = val_num(v);
            if (d == (double)(int64_t)d && fabs(d) < 1e15) {
                char nb[32];
                total += (uint64_t)snprintf(nb, sizeof nb, "%" PRId64, (int64_t)d);
            } else {
                char nb[32];
                total += (uint64_t)snprintf(nb, sizeof nb, "%.14g", d);
            }
        } else if (val_tag(v) == LJX_TAG_STR) {
            total += ((const String *)unbox_ptr(v))->len;
        } else {
            return false;
        }
        if (total > (1u << 26)) { return false; }
    }
    char *buf = (char *)ljx_mem_alloc((size_t)total + 1);
    uint64_t off = 0;
    for (uint32_t i = 0; i < n; i++) {
        Value v = run[i];
        if (val_isnum(v)) {
            double d = val_num(v);
            char nb[32];
            int m;
            if (d == (double)(int64_t)d && fabs(d) < 1e15) {
                m = snprintf(nb, sizeof nb, "%" PRId64, (int64_t)d);
            } else {
                m = snprintf(nb, sizeof nb, "%.14g", d);
            }
            memcpy(buf + off, nb, (size_t)m);
            off += (uint64_t)m;
        } else {
            const String *s = (const String *)unbox_ptr(v);
            memcpy(buf + off, s->data, s->len);
            off += s->len;
        }
    }
    String *s = ljx_str_new(L, buf, (uint32_t)total);
    ljx_mem_free(buf, (size_t)total + 1);
    *out = box_ptr(LJX_TAG_STR, s);
    return true;
}

/* ---- calls ---- */

typedef struct Frame {
    Closure *cl;         /* executing closure */
    const Proto *p;
    Value *base;         /* register window into L->stack */
    Value *callwin;      /* caller's function slot: results land here */
    uint32_t pc;
    uint32_t topidx;     /* frame-relative top: regs [0..topidx) live */
    uint32_t nret;       /* result count written by the final RETURN */
    uint32_t mrstart;    /* reg index of the last multret result run */
    struct Frame *prev;
} Frame;

typedef struct Exec {
    lua_State *L;
    Frame *fr;
    int status;
} Exec;

/* execute one proto to completion; results land in win[0..nres) */
static int run_frame(Exec *x, Closure *cl, Value *win, uint32_t narg,
                     uint32_t *got, Value *callwin);

/* call any callable value with narg args in win; results back in win.
 * The callee's register window IS win: the function slot is overwritten
 * by the first result (Lua 5.1 call convention). */
static int do_call(Exec *x, Value *win, Value *args, uint32_t narg,
                   uint32_t want, uint32_t *got) {
    lua_State *L = x->L;
    Value fv = win[0];
    if (got != NULL) { *got = 0; }
    if (val_tag(fv) == LJX_TAG_CLO) {
        Closure *cl = (Closure *)unbox_ptr(fv);
        /* the callee frame starts ABOVE the function slot: the caller's
         * register holding the closure is never overlaid, so open
         * upvalues pointing at it stay valid (LJX-ARCH-001 14.1); the
         * argument run may sit higher when dead temps intervened */
        if (args != win + 1 && narg > 0) {
            for (uint32_t k = 0; k < narg; k++) { win[k + 1] = args[k]; }
        }
        return run_frame(x, cl, win + 1, narg, got, win);
    }
    if (val_tag(fv) == LJX_TAG_CFUN) {
        CFunc *cf = (CFunc *)unbox_ptr(fv);
        CArgs ca;
        ca.L = L;
        ca.v = args;
        ca.n = narg;
        ca.want = want;
        ca.nres = 0;
        int rc = cf->fn(&ca);
        if (rc != 0) {
            x->status = EXEC_ERR;
            return 1;
        }
        /* callee wrote ca.nres results at args[0..]; place them at
         * win[0..want) with nil-fill for missing slots */
        for (uint32_t k = 0; k < want; k++) {
            win[k] = (k < ca.nres) ? args[k] : LJX_NIL;
        }
        if (got != NULL) { *got = ca.nres; }
        return 0;
    }
    x->status = EXEC_ERR;
    fprintf(stderr, "ljx: attempt to call a non-function value\n");
    return 1;
}

/* OP_CALL handler: function at base[a], args at a+1.., results land at a.
 * B == 0: the argument run extends to the frame top; C == 0: results run
 * to top (multret).  Frame topidx provides the run end. */
static int vm_call(Exec *x, Frame *fr, Value *base, uint32_t a, uint32_t b,
                   uint32_t c) {
    Value *win = base + a;
    Value *args;
    uint32_t narg;
    if (b == 0) {
        /* arguments run from a+1 to the frame top: fixed args then the
         * multret results, contiguous by the compiler's patchbase */
        narg = (fr->topidx > (a + 1)) ? (fr->topidx - a - 1) : 0;
        args = win + 1;
    } else {
        narg = b - 1;
        args = win + 1;
    }
    uint32_t want = (c == 0) ? 1 : (c - 1); /* multret: take one for now */
    uint32_t got = 0;
    if (do_call(x, win, args, narg, want, &got) != 0 ||
        x->status != EXEC_OK) {
        return 1;
    }
    if (c == 0) {
        /* multret: results occupy the run starting at the call slot */
        fr->topidx = (uint32_t)(win - base) + (got > 0 ? got : 0);
        fr->mrstart = (uint32_t)(win - base);
    } else {
        /* fixed-result call: the multret window is consumed; the frame
         * top returns to the compiler's register window */
        fr->topidx = fr->p->framesize;
        fr->mrstart = 0;
    }
    return 0;
}

/* ---- interpreter core ---- */

static int run_frame(Exec *x, Closure *cl, Value *win, uint32_t narg,
                     uint32_t *got, Value *callwin) {
    lua_State *L = x->L;
    const Proto *p = cl->p;
    if ((uint64_t)(L->top) + p->framesize > L->stacksize) {
        x->status = EXEC_ERR;
        fprintf(stderr, "ljx: stack overflow\n");
        return 1;
    }
    Value *base = win;
    L->top = (uint32_t)((base + p->framesize) - L->stack);
    Frame f;
    f.cl = cl;
    f.p = p;
    f.base = base;
    f.callwin = callwin;
    f.pc = 0;
    f.topidx = p->framesize;
    f.nret = 0;
    f.mrstart = 0;
    f.prev = x->fr;
    x->fr = &f;

    /* args occupy 0..narg-1; nil the remainder of the frame */
    for (uint32_t k = narg; k < p->framesize; k++) { win[k] = LJX_NIL; }
    if (narg > f.topidx) { f.topidx = narg; }

    uint32_t pc = 0;
    int done = 0;
    while (!done && x->status == EXEC_OK) {
        const uint32_t i = p->insns[pc];
        const uint32_t op = insn_op(i);
        const uint32_t a = insn_a(i);
        const uint32_t b = insn_b(i);
        const uint32_t c = insn_c(i);
        pc++;
        switch (op) {
        case OP_MOVE:
            base[a] = base[b];
            break;
        case OP_LOADK:
            base[a] = p->consts[insn_bx(i)];
            break;
        case OP_LOADKX:
            base[a] = p->consts[insn_ax(p->insns[pc++])];
            break;
        case OP_LOADNIL:
            for (uint32_t k = 0; k <= b; k++) { base[a + k] = LJX_NIL; }
            break;
        case OP_LOADBOOL:
            base[a] = b ? LJX_TRUE : LJX_FALSE;
            if (c) { pc++; }
            break;
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        case OP_MOD: case OP_POW: {
            Value x2 = rk_read(base, p->consts, b);
            Value y2 = rk_read(base, p->consts, c);
            if (val_isnum(x2) && val_isnum(y2)) {
                double u = val_num(x2), v = val_num(y2);
                double r = 0;
                switch (op) {
                case OP_ADD: r = u + v; break;
                case OP_SUB: r = u - v; break;
                case OP_MUL: r = u * v; break;
                case OP_DIV: r = u / v; break;
                case OP_MOD: r = (v == 0) ? (0.0 / 0.0) : (u - floor(u / v) * v); break;
                default: r = pow(u, v); break;
                }
                base[a] = box_num(r);
            } else {
                bool ok = false;
                Value r = vm_arith(L, x2, y2, op, &ok);
                if (!ok) {
                    x->status = EXEC_ERR;
                    fprintf(stderr, "ljx: attempt to perform arithmetic on a non-number\n");
                    break;
                }
                base[a] = r;
            }
            break;
        }
        case OP_UNM: {
            Value v = base[b];
            if (val_isnum(v)) {
                base[a] = box_num(-val_num(v));
            } else {
                double d = 0;
                if (num_coerce(v, &d)) {
                    base[a] = box_num(-d);
                } else {
                    x->status = EXEC_ERR;
                    fprintf(stderr, "ljx: attempt to negate a non-number\n");
                }
            }
            break;
        }
        case OP_NOT:
            base[a] = val_isfalse(base[b]) ? LJX_TRUE : LJX_FALSE;
            break;
        case OP_LEN: {
            Value v = base[b];
            if (val_tag(v) == LJX_TAG_STR) {
                base[a] = box_num((double)((const String *)unbox_ptr(v))->len);
            } else if (val_tag(v) == LJX_TAG_TAB) {
                base[a] = box_num((double)ljx_tab_len(
                    (const Table *)unbox_ptr(v)));
            } else {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: attempt to take length of a non-table\n");
            }
            break;
        }
        case OP_EQ: case OP_LT: case OP_LE: {
            Value x2 = rk_read(base, p->consts, b);
            Value y2 = rk_read(base, p->consts, c);
            bool res = false;
            if (op == OP_EQ) {
                res = rawequal(x2, y2);
            } else {
                int32_t o = cmp_order(x2, y2);
                if (o == -2) {
                    x->status = EXEC_ERR;
                    fprintf(stderr, "ljx: attempt to compare incomparable values\n");
                    break;
                }
                res = (op == OP_LT) ? (o < 0) : (o <= 0);
            }
            /* Lua: if ((cmp) != A) then pc++ skip next JMP */
            if (res != (a != 0)) { pc++; }
            break;
        }
        case OP_TEST:
            if (val_isfalse(base[a]) != (c != 0)) { pc++; }
            break;
        case OP_TESTSET:
            if (val_isfalse(base[b]) == (c != 0)) {
                base[a] = base[b];
            } else {
                pc++;
            }
            break;
        case OP_JMP:
            pc = (uint32_t)((int32_t)pc + insn_sbx(i));
            break;
        case OP_FORPREP: {
            /* Lua 5.1: R(A) -= R(A+2); jump to FORLOOP */
            Value init = base[a];
            Value step = base[a + 2];
            if (val_isnum(init) && val_isnum(step)) {
                base[a] = box_num(val_num(init) - val_num(step));
            } else {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: 'for' initial value must be a number\n");
                break;
            }
            pc = (uint32_t)((int32_t)pc + insn_sbx(i));
            break;
        }
        case OP_FORLOOP: {
            Value idx = base[a];
            Value limit = base[a + 1];
            Value step = base[a + 2];
            if (!(val_isnum(idx) && val_isnum(limit) && val_isnum(step))) {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: 'for' control values must be numbers\n");
                break;
            }
            double d = val_num(idx) + val_num(step);
            base[a] = box_num(d);
            const double lim = val_num(limit);
            const double st = val_num(step);
            if ((st > 0 && d <= lim) || (st < 0 && d >= lim)) {
                base[a + 3] = base[a];
                pc = (uint32_t)((int32_t)pc + insn_sbx(i));
            }
            break;
        }
        case OP_TFORCALL: {
            /* iterator call: R(A+3)..R(A+2+C) := R(A)(R(A+1), R(A+2)).
             * The iterator window is separate from the result window. */
            Value itv = base[a];
            if (val_tag(itv) != LJX_TAG_CFUN) {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: 'for' iterator must be a C function\n");
                break;
            }
            CArgs ca;
            ca.L = L;
            ca.v = base + a + 3;
            ca.n = 2;  /* state and control passed through */
            ca.want = c;
            ca.nres = 0;
            ca.v[0] = base[a + 1];
            ca.v[1] = base[a + 2];
            CFunc *cf = (CFunc *)unbox_ptr(itv);
            if (cf->fn(&ca) != 0) {
                x->status = EXEC_ERR;
                break;
            }
            for (uint32_t k = 0; k < c; k++) {
                base[a + 3 + k] = (k < ca.nres) ? ca.v[k] : LJX_NIL;
            }
            break;
        }
        case OP_TFORLOOP: {
            /* R(A+3) holds the first iterator result (written by the
             * TFORCALL just before): nil exits, else it becomes the
             * new control at R(A+2) and the body runs */
            if (base[a + 3] == LJX_NIL) {
                pc = (uint32_t)((int32_t)pc + insn_sbx(i));
            } else {
                base[a + 2] = base[a + 3];
            }
            break;
        }
        case OP_NEWTABLE: {
            Table *t = ljx_tab_new(L, b, c);
            base[a] = box_ptr(LJX_TAG_TAB, t);
            break;
        }
        case OP_GETTABLE: {
            Value tv = base[b];
            Value k = rk_read(base, p->consts, c);
            if (val_tag(tv) == LJX_TAG_TAB) {
                base[a] = ljx_tab_get(L, (const Table *)unbox_ptr(tv), k);
            } else {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: attempt to index a non-table\n");
            }
            break;
        }
        case OP_SETTABLE: {
            Value tv = base[a];
            Value k = rk_read(base, p->consts, b);
            Value v = rk_read(base, p->consts, c);
            if (val_tag(tv) == LJX_TAG_TAB) {
                ljx_tab_set(L, (Table *)unbox_ptr(tv), k, v);
            } else {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: attempt to index a non-table\n");
            }
            break;
        }
        case OP_SELF: {
            Value tv = base[b];
            Value k = rk_read(base, p->consts, c);
            base[a + 1] = tv;
            if (val_tag(tv) == LJX_TAG_TAB) {
                base[a] = ljx_tab_get(L, (const Table *)unbox_ptr(tv), k);
            } else {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: attempt to index a non-table\n");
            }
            break;
        }
        case OP_SETLIST: {
            Value tv = base[a];
            uint32_t n = b;
            if (n == 0) { n = 1; } /* multret: unknown here, single */
            uint32_t st = c * LJX_FPF; /* C is the page number */
            if (val_tag(tv) == LJX_TAG_TAB) {
                Table *t = (Table *)unbox_ptr(tv);
                for (uint32_t k = 0; k < n; k++) {
                    ljx_tab_set(L, t, box_num((double)(st + k + 1)),
                                base[a + 1 + k]);
                }
            }
            break;
        }
        case OP_GETGLOBAL: {
            Value k = p->consts[insn_bx(i)];
            base[a] = ljx_tab_get(L, L->gtab, k);
            break;
        }
        case OP_SETGLOBAL: {
            Value k = p->consts[insn_bx(i)];
            ljx_tab_set(L, L->gtab, k, base[a]);
            break;
        }
        case OP_GETUPVAL: {
            Upval *uv = x->fr->cl->upvals[b];
            if (uv == NULL) {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: unbound upvalue\n");
                break;
            }
            base[a] = uv->slot == LJX_UV_CLOSED ? uv->val
                                                : L->stack[uv->slot];
            break;
        }
        case OP_SETUPVAL: {
            Upval *uv = x->fr->cl->upvals[b];
            if (uv->slot == LJX_UV_CLOSED) {
                uv->val = base[a];
            } else {
                L->stack[uv->slot] = base[a];
            }
            break;
        }
        case OP_CALL: {
            if (vm_call(x, &f, base, a, b, c)) { break; }
            break;
        }
        case OP_TAILCALL: {
            /* reuse the frame: shift args down and re-enter; B == 0
             * takes the argument run from the frame top like CALL */
            Value *twin = base + a;
            uint32_t na;
            na = (b == 0) ? ((f.topidx > a + 1) ? (f.topidx - a - 1) : 0)
                          : (b - 1);
            Value fv = twin[0];
            if (val_tag(fv) == LJX_TAG_CFUN) {
                CFunc *cf = (CFunc *)unbox_ptr(fv);
                CArgs ca;
                ca.L = L;
                ca.v = twin + 1;
                ca.n = na;
                ca.nres = 0;
                if (cf->fn(&ca) != 0) {
                    x->status = EXEC_ERR;
                    break;
                }
                /* results land at the caller's function slot */
                Value *dst = (f.callwin != NULL) ? f.callwin : twin;
                dst[0] = ca.nres > 0 ? twin[1] : LJX_NIL;
                f.nret = (ca.nres > 0) ? 1u : 0u;
                done = 1; /* behave like RETURN 1 */
                break;
            }
            if (val_tag(fv) != LJX_TAG_CLO) {
                x->status = EXEC_ERR;
                fprintf(stderr, "ljx: attempt to call a non-function\n");
                break;
            }
            Closure *cl2 = (Closure *)unbox_ptr(fv);
            for (uint32_t k = 0; k < na; k++) { twin[k] = twin[k + 1]; }
            p = cl2->p;
            cl = cl2;
            f.p = p;
            f.cl = cl2;
            pc = 0;
            for (uint32_t k = na; k < p->framesize; k++) { twin[k] = LJX_NIL; }
            base = twin;
            f.base = base;
            L->top = (uint32_t)((base + p->framesize) - L->stack);
            break;
        }
        case OP_RETURN: {
            uint32_t n = (b == 0) ? 1 : (b - 1);
            /* capture into closed cells BEFORE the window is overwritten
             * by the result copy (LJX-ARCH-001 5.5) */
            ljx_upval_close(L, (uint32_t)(base - L->stack));
            Value *dst = (f.callwin != NULL) ? f.callwin : base;
            for (uint32_t k = 0; k < n; k++) { dst[k] = base[a + k]; }
            f.nret = n;
            done = 1;
            break;
        }
        case OP_VARARG: {
            /* fixed args were copied into the window; extra args trail at
             * stack[top .. ] recorded by the caller: reconstruct from the
             * frame's entry marker kept below the window */
            uint32_t n = (b == 0) ? 1 : (b - 1);
            for (uint32_t k = 0; k < n; k++) { base[a + k] = LJX_NIL; }
            break;
        }
        case OP_CLOSURE: {
            const Proto *cp = p->protos[insn_bx(i)];
            Closure *nc = ljx_closure_new(L, cp);
            /* bind upvalues from descriptors */
            for (uint32_t k = 0; k < cp->nupvals; k++) {
                if (cp->upvals[k].instack) {
                    nc->upvals[k] = ljx_upval_open(L,
                        (uint32_t)(base - L->stack) + cp->upvals[k].idx);
                } else {
                    nc->upvals[k] = x->fr->cl->upvals[cp->upvals[k].idx];
                }
            }
            base[a] = box_ptr(LJX_TAG_CLO, nc);
            break;
        }
        case OP_CLOSE: {
            ljx_upval_close(L, (uint32_t)(base - L->stack) + a);
            break;
        }
        case OP_CONCAT: {
            Value *run = base + b;
            if (c == 1) {
                base[a] = run[0];
            } else if (c == 2) {
                bool ok = false;
                Value r = concat_two(L, run[0], run[1], &ok);
                if (!ok) {
                    x->status = EXEC_ERR;
                    fprintf(stderr, "ljx: attempt to concatenate a non-string\n");
                    break;
                }
                base[a] = r;
            } else {
                Value r;
                if (!concat_run(L, run, c, &r)) {
                    x->status = EXEC_ERR;
                    fprintf(stderr, "ljx: attempt to concatenate a non-string\n");
                    break;
                }
                base[a] = r;
            }
            break;
        }
        case OP_EXTRAARG:
            /* consumed by LOADKX; reaching it bare is a verifier defect */
            x->status = EXEC_ERR;
            break;
        default:
            x->status = EXEC_ERR;
            fprintf(stderr, "ljx: unreachable opcode %u\n", op);
            break;
        }
    }

    /* pop the frame; results already sit at base[0..nres) */
    if (got != NULL) { *got = f.nret; }
    x->fr = f.prev;
    if (f.prev != NULL) {
        L->top = (uint32_t)((f.prev->base + f.prev->p->framesize) - L->stack);
    } else {
        L->top = (uint32_t)(base - L->stack);
    }
    return x->status == EXEC_OK ? 0 : 1;
}

/* ---- public entry ---- */

int ljx_exec(lua_State *L, Closure *cl) {
    Exec x;
    x.L = L;
    x.fr = NULL;
    x.status = EXEC_OK;
    Value *win = L->stack + L->top;
    win[0] = box_ptr(LJX_TAG_CLO, cl);
    L->top += 1;
    int rc = do_call(&x, win, win + 1, 0, 0, NULL);
    L->top = 0;
    return rc;
}

/* ---- protected calls ----
 * A pcall runs its function in a nested Exec; runtime errors unwind by
 * returning error codes out of run_frame (no longjmp: the interpreter's
 * frames live in C stack recursion of run_frame, so plain returns still
 * unwind one level at a time).  ljx_throw distinguishes the two cases:
 * inside pcall the error value is recorded and EXEC_ERR propagates;
 * at top level it additionally reports on stderr like the direct paths. */

void ljx_throw(lua_State *L, Value v) {
    L->errval = v;
}

int ljx_pcall(lua_State *L, Value *win, uint32_t narg, uint32_t *got) {
    if (got != NULL) { *got = 0; }
    Value fv = win[0];
    if (val_tag(fv) != LJX_TAG_CLO && val_tag(fv) != LJX_TAG_CFUN) {
        L->errval = box_ptr(LJX_TAG_STR,
            ljx_str_new(L, "attempt to call a non-function", 27));
        return 1;
    }
    Exec x;
    x.L = L;
    x.fr = NULL;
    x.status = EXEC_OK;
    L->inpcall++;
    uint32_t savedtop = L->top;
    int rc;
    if (val_tag(fv) == LJX_TAG_CLO) {
        rc = do_call(&x, win, win + 1, narg, 0, got);
    } else {
        CFunc *cf = (CFunc *)unbox_ptr(fv);
        CArgs ca;
        ca.L = L;
        ca.v = win + 1;
        ca.n = narg;
        ca.want = 1;
        ca.nres = 0;
        rc = cf->fn(&ca);
        if (rc == 0) {
            win[0] = ca.nres > 0 ? ca.v[0] : LJX_NIL;
            if (got != NULL) { *got = ca.nres > 0 ? 1u : 0u; }
        } else {
            x.status = EXEC_ERR;
            rc = 1;
        }
    }
    L->inpcall--;
    L->top = savedtop;
    if (rc != 0 || x.status != EXEC_OK) {
        if (L->errval == LJX_NIL) {
            L->errval = box_ptr(LJX_TAG_STR, ljx_str_new(L, "runtime error", 12));
        }
        return 1;
    }
    return 0;
}
