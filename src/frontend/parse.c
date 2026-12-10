#include "parse.h"
#include <string.h>
#include <stdio.h>

/* Iterative front end: tokens are collected first, expressions are compiled
 * from flat RPN built by a shunting-yard with explicit contexts, statements
 * run on a work stack, and function bodies are queued work items.  RPN
 * markers (RI_CALLEE, RI_NEXTARG, RI_MOBJ) force callee, argument, and
 * method-object registers early so trailing multret calls land directly in
 * the argument or constructor-run windows. */

typedef struct P {
    Lexer lx;
    lua_State *L;
    Token *tok;
    int ntok, tokcap;
    FuncState **fpool;    /* all function states, grown on demand */
    int nfs, fpoolcap;
    char *err;
} P;

static char *strdup_(const char *s);

static void perr(P *p, const char *msg) {
    if (p->err == NULL) {
        size_t n = strlen(msg) + 64;
        p->err = (char *)ljx_mem_alloc(n);
        if (p->err != NULL) {
            snprintf(p->err, n, "%s:%u: %s", p->lx.chunkname, p->lx.t.line, msg);
        }
    }
}

/* ---------- RPN items ---------- */

enum {
    RI_LIT, RI_NAME, RI_BINOP, RI_UNOP,
    RI_AND, RI_OR, RI_AND_END, RI_OR_END,
    RI_DOT, RI_INDEX, RI_ADJUST,
    RI_CALLEE, RI_NEXTARG,           /* register placement markers */
    RI_CALL, RI_METHOD, RI_MOBJ,
    RI_FUNC, RI_VARG,
    RI_TNEW, RI_TPOS, RI_TFIELD, RI_TPACK, RI_TEND
};

typedef struct RItem {
    uint8_t kind;
    uint16_t op;      /* operator token; tokens exceed 8 bits */
    uint8_t multret;
    uint8_t marg;     /* call's last argument is a multret run */
    uint8_t haskey;    /* RI_TFIELD: key items precede the value */
    uint32_t kidx;     /* RI_TEND: array size hint */
    uint32_t len;      /* RI_TEND: hash size hint */
    uint32_t nargs;    /* call / method arg count */
    uint32_t proto;
    double num;
    const char *str;
} RItem;

typedef struct Rpn {
    RItem *v;
    uint32_t n, cap;
    int32_t lastcv;
} Rpn;

static void rpn_reset(Rpn *r) { r->n = 0; r->lastcv = -1; }

static RItem *rpn_push(P *p, Rpn *r, uint8_t kind) {
    if (r->n >= r->cap) {
        uint32_t ncap = r->cap ? r->cap * 2 : 32;
        r->v = (RItem *)ljx_mem_realloc(r->v, (size_t)ncap * sizeof(RItem));
        r->cap = ncap;
    }
    RItem *it = &r->v[r->n++];
    memset(it, 0, sizeof *it);
    it->kind = kind;
    if (kind == RI_CALL || kind == RI_METHOD || kind == RI_VARG) {
        r->lastcv = (int32_t)(r->n - 1);
    }
    (void)p;
    return it;
}

/* ---------- work stack ---------- */

enum { WI_BLOCK, WI_IF, WI_WHILE, WI_REPEAT, WI_NUMFOR, WI_GENFOR };

typedef struct WItem {
    uint8_t kind;
    uint8_t phase;
    uint8_t owns;
    uint8_t finalize;
    uint8_t defer;      /* repeat body: leave the block after 'until' */
    uint8_t quiet;      /* function body: do not hand the resume position up */
    FuncState *fs;
    int from;
    int jtop;        /* loop head pc */
    int jend;        /* if/else jump over the else branch */
    int exit2;       /* second exit jump (genfor TFORLOOP) */
    int exit_list;   /* false-exit / forprep-exit jump list */
    int break_list;
    int a;           /* control block base */
    int blidx;
    int breg;
    int nvars;
} WItem;

typedef struct Engine {
    P *p;
    Rpn rpn;
    WItem w[512];
    int nw;
} Engine;

/* ---------- RPN builder ---------- */

enum { OC_BIN, OC_UN, OC_PAREN, OC_CALL, OC_BRACKET, OC_AND, OC_OR,
       OC_CTOR };

typedef struct OpEnt {
    uint8_t kind;
    uint16_t op;      /* operator token; tokens exceed 8 bits */
    uint8_t prec;
    bool keyfield;      /* OC_BRACKET opened as a constructor key */
    int nargs;          /* OC_CALL: completed args; OC_CTOR: array items */
    int nhash;          /* OC_CTOR: keyed items */
    const char *name;
    uint32_t namelen;
    bool method;
    bool haskey;        /* ctor keyed field pending */
} OpEnt;

typedef struct Builder {
    P *p;
    FuncState *fs;
    Rpn *r;
    OpEnt ops[256];
    int nops;
    int pos;
    bool expect_value;
    bool failed;
    Engine *ectx;
    bool ctor_field_start;
} Builder;

static int bin_prec(int t) {
    switch (t) {
    case TK_OR: return 1;
    case TK_AND: return 2;
    case TK_EQ: case TK_NE: case '<': case TK_LE: case '>': case TK_GE: return 3;
    case TK_CONCAT: return 9;
    case '+': case '-': return 10;
    case '*': case '/': case '%': return 11;
    case '^': return 13;  /* right associative; handled at reduce */
    default: return 0;
    }
}

static void reduce_one(Builder *b) {
    OpEnt *o = &b->ops[b->nops - 1];
    Rpn *r = b->r;
    if (o->kind == OC_BIN) {
        RItem *it = rpn_push(b->p, r, RI_BINOP);
        it->op = o->op;
    } else if (o->kind == OC_UN) {
        RItem *it = rpn_push(b->p, r, RI_UNOP);
        it->op = o->op;
    } else if (o->kind == OC_AND || o->kind == OC_OR) {
        rpn_push(b->p, r, o->kind == OC_AND ? RI_AND_END : RI_OR_END);
    }
    b->nops--;
}

static void reduce_ops(Builder *b, int prec, bool include_equal) {
    while (b->nops > 0) {
        OpEnt *o = &b->ops[b->nops - 1];
        if (o->kind == OC_BIN || o->kind == OC_UN || o->kind == OC_AND ||
            o->kind == OC_OR) {
            if (o->prec > prec || (o->prec == prec && include_equal)) {
                reduce_one(b);
                continue;
            }
        }
        break;
    }
}

static void reduce_expr(Builder *b) {
    /* reduce everything above the top context marker */
    while (b->nops > 0) {
        OpEnt *o = &b->ops[b->nops - 1];
        if (o->kind == OC_PAREN || o->kind == OC_CALL || o->kind == OC_BRACKET ||
            o->kind == OC_CTOR) {
            break;
        }
        reduce_one(b);
    }
}

/* token skims for function bodies: find the token after the matching end.
 * Block depth is counted so that nested if/while/for/do blocks and nested
 * functions do not terminate the scan early. */
static int skim_body(P *p, int pos) {
    int depth = 1; /* the function body block */
    bool expect_do = false;
    int i = pos + 1; /* pos is the 'function' token itself */
    while (i < p->ntok) {
        int k = p->tok[i].kind;
        if (k == TK_FUNCTION) {
            depth++;
            expect_do = false;
            i++;
            /* skip the parameter list; it cannot contain block tokens */
            if (i < p->ntok && p->tok[i].kind == '(') {
                i++;
                while (i < p->ntok && p->tok[i].kind != ')') { i++; }
            }
            continue;
        }
        if (k == TK_WHILE || k == TK_FOR) {
            depth++;
            expect_do = true;
            i++;
            continue;
        }
        if (k == TK_IF) {
            depth++;
            expect_do = false;
            i++;
            continue;
        }
        if (k == TK_DO) {
            if (expect_do) { expect_do = false; }
            else { depth++; }
            i++;
            continue;
        }
        if (k == TK_REPEAT) {
            /* nested repeat: consume through its until */
            int d2 = 1;
            int j = i + 1;
            while (j < p->ntok && d2 > 0) {
                int kk = p->tok[j].kind;
                if (kk == TK_REPEAT) { d2++; }
                else if (kk == TK_UNTIL) { d2--; }
                j++;
            }
            i = j;
            continue;
        }
        if (k == TK_END) {
            depth--;
            if (depth == 0) { return i + 1; }
            i++;
            continue;
        }
        i++;
    }
    perr(p, "'end' expected to close function");
    return -1;
}

/* mark the last emitted RI_CALL/RI_VARG as multret */
static void mark_last_multret(Rpn *r) {
    if (r->lastcv >= 0 && (uint32_t)r->lastcv == r->n - 1) {
        r->v[r->n - 1].multret = 1;
    }
}

static bool last_is_multret(Rpn *r) {
    return r->lastcv >= 0 && (uint32_t)r->lastcv == r->n - 1;
}

static int build_expr(Builder *b);

/* ---------- RPN consumer ---------- */

typedef struct CState {
    int vidx;    /* v-stack index of the table expression */
    int reg;     /* table register */
    int newpc;   /* NEWTABLE instruction to patch hints */
    int na;      /* array items in the current run */
    int page;    /* flushed SETLIST pages */
} CState;

static int consume_expr(P *p, FuncState *fs, Rpn *r, Exp *out) {
    Exp v[128];
    int nv = 0;
    int dead = 0;
    CState cst[64];
    int ncst = 0;
    struct { uint8_t andor; uint8_t always; Exp left; } pending[64];
    int npend = 0;
    for (uint32_t i = 0; i < r->n; i++) {
        RItem *it = &r->v[i];
        switch (it->kind) {
        case RI_LIT: {
            if (nv >= 128) { perr(p, "expression too complex"); return -1; }
            Exp *e = &v[nv++];
            memset(e, 0, sizeof *e);
            e->t = e->f = -1;
            switch (it->op) { /* op reuses the literal kind */
            case EK_NUM: {
                int k = cg_knum(fs, it->num);
                if (k < 0) { return -1; }
                e->kind = EK_NUM;
                e->kidx = k;
                break;
            }
            case EK_STR: {
                String *st = ljx_str_new(p->L, it->str, it->len);
                if (st == NULL) { perr(p, "out of memory"); return -1; }
                int k = cg_kstr_box(fs, box_ptr(LJX_TAG_STR, st));
                if (k < 0) { return -1; }
                e->kind = EK_STR;
                e->kidx = k;
                break;
            }
            case EK_NIL: e->kind = EK_NIL; break;
            case EK_TRUE: e->kind = EK_TRUE; break;
            default: e->kind = EK_FALSE; break;
            }
            break;
        }
        case RI_NAME: {
            if (nv >= 128) { perr(p, "expression too complex"); return -1; }
            Exp *e = &v[nv++];
            memset(e, 0, sizeof *e);
            e->t = e->f = -1;
            if (!cg_searchvar(fs, it->str, it->len, e)) {
                int uv = cg_upval(fs, it->str, it->len);
                if (uv >= 0) {
                    e->kind = EK_UPVAL;
                    e->reg = uv;
                } else {
                    String *st = ljx_str_new(p->L, it->str, it->len);
                    if (st == NULL) { perr(p, "out of memory"); return -1; }
                    int k = cg_kstr_box(fs, box_ptr(LJX_TAG_STR, st));
                    if (k < 0) { return -1; }
                    e->kind = EK_GLOBAL;
                    e->kidx = k;
                }
            }
            break;
        }
        case RI_BINOP: {
            if (nv < 2) { perr(p, "syntax error"); return -1; }
            if (!dead) {
                Exp *e2 = &v[nv - 1];
                Exp *e1 = &v[nv - 2];
                cg_binop(fs, e1, e2, it->op);
            }
            nv--;
            break;
        }
        case RI_UNOP: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (!dead) { cg_unop(fs, &v[nv - 1], it->op); }
            break;
        }
        case RI_AND: case RI_OR: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (npend >= 64) { perr(p, "expression too complex"); return -1; }
            /* 'and' keeps the falsy side as the value; 'or' keeps the truthy
             * side, so the left operand tests for the opposite branch */
            bool want = (it->kind == RI_OR);
            pending[npend].andor = it->kind;
            pending[npend].left = v[nv - 1];
            int always = 0;
            if (!dead) { always = cg_goif(fs, &v[nv - 1], want); }
            pending[npend].always = (uint8_t)always;
            /* v[nv-1] now: jump-form (0), or untouched const */
            if (always == 1) { dead++; }
            npend++;
            break;
        }
        case RI_AND_END: case RI_OR_END: {
            if (npend < 1) { perr(p, "internal and/or"); return -1; }
            npend--;
            uint8_t always = pending[npend].always;
            bool isand = (pending[npend].andor == RI_AND);
            if (always == 1) {
                /* the left constant decided the result: keep it */
                dead--;
                nv--; /* drop the right side */
                break;
            }
            if (always == 2) {
                /* the left constant always falls through: keep the right */
                v[nv - 2] = v[nv - 1];
                nv--;
                break;
            }
            if (dead == 0) {
                Exp *e2 = &v[nv - 1];
                Exp *e1 = &v[nv - 2];
                if (isand) {
                    /* left was truthy: the right side runs next */
                    cg_patch_cond(fs, e1->t, cg_pc(fs));
                    int f = cg_concat(fs, e1->f, e2->f);
                    Exp merged = *e2;
                    merged.f = f;
                    v[nv - 2] = merged;
                } else {
                    /* left was falsy: the right side runs next */
                    cg_patch_cond(fs, e1->f, cg_pc(fs));
                    int t = cg_concat(fs, e1->t, e2->t);
                    Exp merged = *e2;
                    merged.t = t;
                    v[nv - 2] = merged;
                }
            }
            nv--;
            break;
        }
        case RI_DOT: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { break; }
            String *st = ljx_str_new(p->L, it->str, it->len);
            if (st == NULL) { perr(p, "out of memory"); return -1; }
            int k = cg_kstr_box(fs, box_ptr(LJX_TAG_STR, st));
            if (k < 0) { return -1; }
            Exp key;
            memset(&key, 0, sizeof key);
            key.kind = EK_STR;
            key.kidx = k;
            key.t = key.f = -1;
            cg_index(fs, &v[nv - 1], &key);
            break;
        }
        case RI_INDEX: {
            if (nv < 2) { perr(p, "syntax error"); return -1; }
            if (dead) { nv--; break; }
            cg_index(fs, &v[nv - 2], &v[nv - 1]);
            nv--;
            break;
        }
        case RI_ADJUST: {
            /* parenthesized: an open result count truncates to one value */
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { break; }
            Exp *val = &v[nv - 1];
            if ((val->kind == EK_CALL || val->kind == EK_VARG) &&
                val->nres == MULTRET) {
                cg_adjust_call(fs, val, 1);
                if (cg_failed(fs)) { return -1; }
            }
            break;
        }
        case RI_CALLEE: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { break; }
            /* the callee occupies its register before inner calls compile */
            cg_discharge_nextreg(fs, &v[nv - 1]);
            if (cg_failed(fs)) { return -1; }
            break;
        }
        case RI_NEXTARG: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { break; }
            cg_discharge_nextreg(fs, &v[nv - 1]);
            if (cg_failed(fs)) { return -1; }
            break;
        }
        case RI_MOBJ: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { break; }
            /* reserve the method window: empty func slot below the object */
            Exp *obj = &v[nv - 1];
            if ((obj->kind == EK_CALL || obj->kind == EK_VARG) &&
                obj->nres == MULTRET) {
                cg_adjust_call(fs, obj, 1);
            }
            cg_reservereg(fs, 2);
            if (cg_failed(fs)) { return -1; }
            int wr = fs->freereg - 2;
            cg_discharge_reg(fs, obj, wr + 1);
            if (cg_failed(fs)) { return -1; }
            break;
        }
        case RI_CALL: case RI_METHOD: {
            int nargs_fixed = (int)it->nargs;
            if (it->multret) { nargs_fixed--; }
            bool meth = (it->kind == RI_METHOD);
            bool have_m = it->multret != 0;
            int need = nargs_fixed + 1 + (have_m ? 1 : 0);
            if (nv < need) { perr(p, "syntax error"); return -1; }
            if (dead) {
                nv -= need - 1;
                break;
            }
            int base = nv - nargs_fixed - (have_m ? 1 : 0) - 1;
            int w;
            if (meth) {
                Exp *obj = &v[base];
                if (obj->kind != EK_LOCAL) {
                    perr(p, "internal method call");
                    return -1;
                }
                w = obj->reg - 1; /* func slot reserved by RI_MOBJ */
            } else {
                w = cg_valreg(&v[base]);
                if (w < 0) { perr(p, "internal call window"); return -1; }
            }
            /* fixed args: only unplaced literals (sugar paths) still
             * discharge; each arg is then compacted into its expected
             * slot w+1+j when a chained index left the value higher
             * (the intervening register is a dead temp) */
            for (int j = 0; j < nargs_fixed; j++) {
                Exp *arg = &v[base + 1 + j];
                if (cg_valreg(arg) < 0) {
                    cg_discharge_nextreg(fs, arg);
                    if (cg_failed(fs)) { return -1; }
                }
                int ar = cg_valreg(arg);
                int want_slot = w + 1 + j + (meth ? 1 : 0);
                if (ar >= 0 && ar > want_slot) {
                    cg_emit(fs, mk_ABC(OP_MOVE, (uint32_t)want_slot,
                                        (uint32_t)ar, 0));
                }
            }
            fs->freereg = (uint16_t)(w + 1 +
                (meth ? nargs_fixed + 1 : nargs_fixed));
            if (meth) {
                String *st = ljx_str_new(p->L, it->str, it->len);
                if (st == NULL) { perr(p, "out of memory"); return -1; }
                int k = cg_kstr_box(fs, box_ptr(LJX_TAG_STR, st));
                if (k < 0) { return -1; }
                uint32_t keyw;
                int keybase = fs->freereg;
                if (k <= (int)MAXARG_A) {
                    keyw = RK_K((uint32_t)k);
                } else {
                    cg_reservereg(fs, 1);
                    if (cg_failed(fs)) { return -1; }
                    int kr = fs->freereg - 1;
                    cg_loadk(fs, kr, k);
                    keyw = (uint32_t)kr;
                }
                cg_emit(fs, mk_ABC(OP_SELF, (uint32_t)w,
                                   (uint32_t)(w + 1), keyw));
                fs->freereg = (uint16_t)keybase; /* key temp is dead */
            }
            Exp res;
            memset(&res, 0, sizeof res);
            res.t = res.f = -1;
            int nres = it->multret ? MULTRET : 1;
            /* the implicit self counts as an argument */
            if (cg_call_emit(fs, &res, w, meth ? nargs_fixed + 1 : nargs_fixed,
                             have_m, nres) < 0) {
                return -1;
            }
            v[base] = res;
            nv = base + 1;
            break;
        }
        case RI_FUNC: {
            if (nv >= 128) { perr(p, "expression too complex"); return -1; }
            Exp *e = &v[nv++];
            memset(e, 0, sizeof *e);
            e->t = e->f = -1;
            if (!dead) {
                if (it->proto > (int)MAXARG_Bx) {
                    perr(p, "too many nested functions");
                    return -1;
                }
                cg_reservereg(fs, 1);
                if (cg_failed(fs)) { return -1; }
                int reg = fs->freereg - 1;
                cg_emit(fs, mk_ABx(OP_CLOSURE, (uint32_t)reg, it->proto));
                e->kind = EK_LOCAL;
                e->reg = reg;
            }
            break;
        }
        case RI_VARG: {
            if (nv >= 128) { perr(p, "expression too complex"); return -1; }
            Exp *e = &v[nv++];
            memset(e, 0, sizeof *e);
            e->t = e->f = -1;
            if (!dead) {
                cg_reservereg(fs, 1);
                if (cg_failed(fs)) { return -1; }
                int reg = fs->freereg - 1;
                int pc = cg_emit(fs, mk_ABC(OP_VARARG, (uint32_t)reg,
                                            it->multret ? 0u : 2u, 0));
                e->kind = EK_VARG;
                e->reg = reg;
                e->op = pc;
                e->nres = it->multret ? MULTRET : 1;
            }
            break;
        }
        case RI_TNEW: {
            if (nv >= 128) { perr(p, "expression too complex"); return -1; }
            Exp *e = &v[nv++];
            memset(e, 0, sizeof *e);
            e->t = e->f = -1;
            if (ncst >= 64) { perr(p, "constructor nesting too deep"); return -1; }
            /* a constructor state is pushed even when dead so RI_TEND pops it */
            cst[ncst].vidx = nv - 1;
            cst[ncst].reg = -1;
            cst[ncst].newpc = -1; /* set only when NEWTABLE was emitted */
            cst[ncst].na = 0;
            cst[ncst].page = 0;
            ncst++;
            if (!dead) {
                cg_reservereg(fs, 1);
                if (cg_failed(fs)) { return -1; }
                int reg = fs->freereg - 1;
                int pc = cg_emit(fs, mk_ABC(OP_NEWTABLE, (uint32_t)reg, 0, 0));
                cst[ncst - 1].reg = reg;
                cst[ncst - 1].newpc = pc;
                e->kind = EK_LOCAL;
                e->reg = reg;
            }
            break;
        }
        case RI_TPOS: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { nv--; break; }
            CState *c = &cst[ncst - 1];
            cg_discharge_nextreg(fs, &v[nv - 1]); /* multret auto-adjusts to 1 */
            if (cg_failed(fs)) { return -1; }
            c->na++;
            if (c->na >= LJX_FPF) {
                if (c->page > (int)MAXARG_C) {
                    perr(p, "too many items in a constructor");
                    return -1;
                }
                cg_emit(fs, mk_ABC(OP_SETLIST, (uint32_t)c->reg,
                                   LJX_FPF, (uint32_t)c->page));
                c->page++;
                c->na = 0;
                fs->freereg = (uint16_t)(c->reg + 1);
            }
            break;
        }
        case RI_TFIELD: {
            /* stack: table, key, value (key always present) */
            if (nv < 3) { perr(p, "syntax error"); return -1; }
            if (dead) { nv -= 2; break; }
            CState *c = &cst[ncst - 1];
            Exp *tbl = &v[c->vidx];
            Exp *key = &v[nv - 2];
            Exp *val = &v[nv - 1];
            int base = fs->freereg;
            uint32_t keyw;
            if (key->kind == EK_STR && key->kidx <= (int)MAXARG_A) {
                keyw = RK_K((uint32_t)key->kidx);
            } else {
                cg_discharge_nextreg(fs, key);
                if (cg_failed(fs)) { return -1; }
                keyw = (uint32_t)key->reg;
            }
            uint32_t valw;
            if ((val->kind == EK_STR || val->kind == EK_NUM) &&
                val->kidx <= (int)MAXARG_A) {
                valw = RK_K((uint32_t)val->kidx);
            } else {
                cg_discharge_nextreg(fs, val);
                if (cg_failed(fs)) { return -1; }
                valw = (uint32_t)val->reg;
            }
            cg_emit(fs, mk_ABC(OP_SETTABLE, (uint32_t)tbl->reg, keyw, valw));
            fs->freereg = (uint16_t)base; /* temps are dead */
            nv -= 2;
            break;
        }
        case RI_TPACK: {
            /* trailing multret item: one SETLIST packs run + results */
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            if (dead) { break; }
            CState *c = &cst[ncst - 1];
            if (c->page > (int)MAXARG_C) {
                perr(p, "too many items in a constructor");
                return -1;
            }
            cg_emit(fs, mk_ABC(OP_SETLIST, (uint32_t)c->reg, 0,
                               (uint32_t)c->page));
            nv = c->vidx + 1;
            fs->freereg = (uint16_t)(c->reg + 1);
            c->na = 0; /* the run was packed together with the multret tail */
            break;
        }
        case RI_TEND: {
            if (nv < 1) { perr(p, "syntax error"); return -1; }
            CState *c = &cst[ncst - 1];
            if (c->newpc >= 0) { /* live constructor: flush and hint */
                if (c->na > 0) {
                    cg_emit(fs, mk_ABC(OP_SETLIST, (uint32_t)c->reg,
                                       (uint32_t)c->na, (uint32_t)c->page));
                }
                uint32_t hint_a = (it->kidx > MAXARG_B) ? MAXARG_B : it->kidx;
                uint32_t hint_h = (it->len > MAXARG_C) ? MAXARG_C : it->len;
                cg_fix(fs, c->newpc,
                       mk_ABC(OP_NEWTABLE, (uint32_t)c->reg, hint_a, hint_h));
                fs->freereg = (uint16_t)(c->reg + 1);
            }
            nv = c->vidx + 1;
            ncst--;
            break;
        }
        default:
            perr(p, "internal rpn item");
            return -1;
        }
    }
    if (npend != 0 || dead != 0 || nv != 1) {
        perr(p, "expression syntax error");
        return -1;
    }
    *out = v[0];
    return 0;
}

/* ---------- expression builder ---------- */

static int consume_expr(P *p, FuncState *fs, Rpn *r, Exp *out);

static int intern_kstr(P *p, FuncState *fs, const char *s, uint32_t len) {
    String *st = ljx_str_new(p->L, s, len);
    if (st == NULL) { perr(p, "out of memory"); return -1; }
    return cg_kstr_box(fs, box_ptr(LJX_TAG_STR, st));
}

/* queue a function body as a work item; returns index after 'end' */
static int func_body(P *p, Engine *e, FuncState *parent, int paren_pos,
                     int fn_pos, const char *selfname, uint32_t selflen);

static void push_op(Builder *b, uint8_t kind, uint16_t op, uint8_t prec) {
    if (b->nops >= 256) { b->failed = true; return; }
    OpEnt *o = &b->ops[b->nops++];
    memset(o, 0, sizeof *o);
    o->kind = kind;
    o->op = op;
    o->prec = prec;
}

/* returns token index where the expression stopped, or -1 */
static int build_expr(Builder *b) {
    P *p = b->p;
    Rpn *r = b->r;
    b->expect_value = true;
    for (;;) {
        if (b->failed) {
            perr(p, "expression too deeply nested");
            return -1;
        }
        if (b->pos >= p->ntok) { return b->pos; }
        Token *t = &p->tok[b->pos];
        /* closers apply in either state */
        if (t->kind == ')' || t->kind == ']' || t->kind == '}') {
            OpEnt *top = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
            if (t->kind == ')') {
                /* reduce pending operators above the innermost context */
                reduce_expr(b);
                top = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
                if (top && top->kind == OC_CALL) {
                    if (b->expect_value) {
                        if (top->nargs != 0) { perr(p, "expression expected"); return -1; }
                        /* f(): zero args */
                        b->nops--;
                        RItem *it = rpn_push(p, r, top->method ? RI_METHOD : RI_CALL);
                        if (top->method) { it->str = top->name; it->len = top->namelen; }
                        it->nargs = 0;
                        b->pos++;
                        b->expect_value = false;
                        continue;
                    }
                    top->nargs++; /* the final argument */
                    bool last_multret = false;
                    if (top->nargs > 0 && last_is_multret(r)) {
                        mark_last_multret(r);
                        last_multret = true;
                    } else {
                        rpn_push(p, r, RI_NEXTARG);
                    }
                    b->nops--;
                    RItem *it = rpn_push(p, r, top->method ? RI_METHOD : RI_CALL);
                    if (top->method) { it->str = top->name; it->len = top->namelen; }
                    it->nargs = (uint32_t)top->nargs;
                    it->multret = (uint8_t)last_multret;
                    it->marg = (uint8_t)last_multret;
                    b->pos++;
                    continue;
                }
                if (top && top->kind == OC_PAREN) {
                    if (b->expect_value) { perr(p, "unexpected ')'"); return -1; }
                    b->nops--;
                    rpn_push(p, r, RI_ADJUST); /* parens truncate multret */
                    b->pos++;
                    continue;
                }
                return b->pos;
            }
            if (t->kind == ']') {
                reduce_expr(b);
                top = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
                if (top && top->kind == OC_BRACKET) {
                    if (b->expect_value) { perr(p, "expression expected"); return -1; }
                    b->nops--;
                    if (!top->keyfield) {
                        /* expression index; a constructor key stays a value */
                        rpn_push(p, r, RI_INDEX);
                    }
                    b->pos++;
                    continue;
                }
                return b->pos;
            }
            /* '}' */
            reduce_expr(b);
            top = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
            if (top && top->kind == OC_CTOR) {
                if (!b->ctor_field_start) {
                    if (last_is_multret(r)) {
                        /* multret call ends the array part */
                        mark_last_multret(r);
                        rpn_push(p, r, RI_TPACK);
                    } else if (top->haskey) {
                        RItem *it = rpn_push(p, r, RI_TFIELD);
                        it->haskey = 1;
                        top->nhash++;
                    } else {
                        rpn_push(p, r, RI_TPOS);
                        top->nargs++;
                    }
                }
                {
                    RItem *it = rpn_push(p, r, RI_TEND);
                    it->kidx = (uint32_t)top->nargs; /* array hint */
                    it->len = (uint32_t)top->nhash;   /* hash hint */
                }
                b->nops--;
                b->pos++;
                if (top->op == 1) {
                    /* sugar call on the closed constructor */
                    RItem *it = rpn_push(p, r, top->method ? RI_METHOD : RI_CALL);
                    if (top->method) { it->str = top->name; it->len = top->namelen; }
                    it->nargs = 1;
                }
                b->expect_value = false;
                continue;
            }
            return b->pos;
        }
        if (b->expect_value) {
            if (b->ctor_field_start) {
                OpEnt *ct = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
                if (ct != NULL && ct->kind == OC_CTOR) {
                    if (t->kind == TK_NAME &&
                        p->tok[b->pos + 1].kind == '=') {
                        RItem *k = rpn_push(p, r, RI_LIT);
                        k->op = EK_STR;
                        k->str = t->str;
                        k->len = t->len;
                        ct->haskey = true;
                        b->pos += 2;
                        b->ctor_field_start = false;
                        continue;
                    }
                    if (t->kind == '[') {
                        push_op(b, OC_BRACKET, 0, 0);
                        b->ops[b->nops - 1].keyfield = true;
                        ct->haskey = true;
                        b->pos++;
                        b->ctor_field_start = false;
                        continue;
                    }
                    b->ctor_field_start = false;
                }
            }
            if (t->kind == TK_NAME) {
                /* constructor field name lookahead handled by caller ctx */
                RItem *it = rpn_push(p, r, RI_NAME);
                it->str = t->str;
                it->len = t->len;
                b->pos++;
                b->expect_value = false;
                continue;
            }
            if (t->kind == TK_NUM) {
                RItem *it = rpn_push(p, r, RI_LIT);
                it->op = EK_NUM;
                it->num = t->num;
                b->pos++;
                b->expect_value = false;
                continue;
            }
            if (t->kind == TK_STR) {
                RItem *it = rpn_push(p, r, RI_LIT);
                it->op = EK_STR;
                it->str = t->str;
                it->len = t->len;
                b->pos++;
                b->expect_value = false;
                continue;
            }
            if (t->kind == TK_NIL || t->kind == TK_TRUE || t->kind == TK_FALSE) {
                RItem *it = rpn_push(p, r, RI_LIT);
                it->op = t->kind == TK_NIL ? EK_NIL
                       : (t->kind == TK_TRUE ? EK_TRUE : EK_FALSE);
                b->pos++;
                b->expect_value = false;
                continue;
            }
            if (t->kind == TK_DOTS) {
                if (!(b->fs->p->flags & PF_VARARG)) {
                    perr(p, "cannot use '...' outside a vararg function");
                    return -1;
                }
                rpn_push(p, r, RI_VARG);
                b->pos++;
                b->expect_value = false;
                continue;
            }
            if (t->kind == '(') {
                push_op(b, OC_PAREN, 0, 0);
                b->pos++;
                continue;
            }
            if (t->kind == TK_FUNCTION) {
                int end = func_body(p, b->ectx, b->fs, b->pos + 1, b->pos, NULL, 0);
                if (end < 0) { return -1; }
                RItem *it = rpn_push(p, r, RI_FUNC);
                it->proto = b->fs->p->nprotos - 1;
                b->pos = end;
                b->expect_value = false;
                continue;
            }
            if (t->kind == '{') {
                push_op(b, OC_CTOR, 0, 0);
                rpn_push(p, r, RI_TNEW);
                b->pos++;
                b->ctor_field_start = true;
                continue;
            }
            if (t->kind == '-' || t->kind == TK_NOT || t->kind == '#') {
                push_op(b, OC_UN, (uint16_t)t->kind, 12);
                b->pos++;
                continue;
            }
            return b->pos; /* expression ends here */
        }
        /* operator / postfix position */
        if (t->kind == '.') {
            b->pos++;
            if (p->tok[b->pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
            RItem *it = rpn_push(p, r, RI_DOT);
            it->str = p->tok[b->pos].str;
            it->len = p->tok[b->pos].len;
            b->pos++;
            continue;
        }
        if (t->kind == '[') {
            push_op(b, OC_BRACKET, 0, 0);
            b->pos++;
            b->expect_value = true;
            continue;
        }
        if (t->kind == '(') {
            push_op(b, OC_CALL, 0, 0);
            rpn_push(p, r, RI_CALLEE);
            b->pos++;
            b->expect_value = true;
            continue;
        }
        if (t->kind == ':') {
            b->pos++;
            if (p->tok[b->pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
            const char *mname = p->tok[b->pos].str;
            uint32_t mlen = p->tok[b->pos].len;
            b->pos++;
            if (p->tok[b->pos].kind == '(') {
                push_op(b, OC_CALL, 0, 0);
                OpEnt *o = &b->ops[b->nops - 1];
                o->method = true;
                o->name = mname;
                o->namelen = mlen;
                o->nargs = 0;
                rpn_push(p, r, RI_MOBJ);
                b->pos++;
                b->expect_value = true;
                continue;
            }
            if (p->tok[b->pos].kind == TK_STR) {
                rpn_push(p, r, RI_MOBJ);
                RItem *lit = rpn_push(p, r, RI_LIT);
                lit->op = EK_STR;
                lit->str = p->tok[b->pos].str;
                lit->len = p->tok[b->pos].len;
                RItem *it = rpn_push(p, r, RI_METHOD);
                it->str = mname;
                it->len = mlen;
                it->nargs = 1;
                b->pos++;
                continue;
            }
            if (p->tok[b->pos].kind == '{') {
                push_op(b, OC_CTOR, 0, 0);
                OpEnt *c = &b->ops[b->nops - 1];
                c->method = true;
                c->name = mname;
                c->namelen = mlen;
                c->op = 1; /* close emits the call */
                rpn_push(p, r, RI_MOBJ);
                rpn_push(p, r, RI_TNEW);
                b->pos++;
                b->ctor_field_start = true;
                b->expect_value = true;
                continue;
            }
            perr(p, "function arguments expected");
            return -1;
        }
        if (t->kind == TK_STR || t->kind == '{') {
            /* call sugar f"..." or f{...} */
            if (t->kind == TK_STR) {
                rpn_push(p, r, RI_CALLEE);
                RItem *lit = rpn_push(p, r, RI_LIT);
                lit->op = EK_STR;
                lit->str = t->str;
                lit->len = t->len;
                b->pos++;
                RItem *it = rpn_push(p, r, RI_CALL);
                it->nargs = 1;
                continue;
            }
            rpn_push(p, r, RI_CALLEE);
            push_op(b, OC_CTOR, 0, 0);
            rpn_push(p, r, RI_TNEW);
            b->ops[b->nops - 1].op = 1; /* sugar call marker */
            b->pos++;
            b->ctor_field_start = true;
            b->expect_value = true;
            continue;
        }
        if (t->kind == ',' ||
            (t->kind == ';' && b->nops > 0 &&
             b->ops[b->nops - 1].kind == OC_CTOR)) {
            /* ';' separates constructor fields exactly like ',' */
            reduce_expr(b);
            OpEnt *top = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
            if (t->kind == ',' && top && top->kind == OC_CALL) {
                top->nargs++;
                rpn_push(p, r, RI_NEXTARG);
                b->pos++;
                b->expect_value = true;
                continue;
            }
            if (top && top->kind == OC_CTOR) {
                /* finish current field */
                if (last_is_multret(r)) {
                    /* multret value adjusts to one item; the array part
                     * continues with the following fields */
                    rpn_push(p, r, RI_TPOS);
                    top->nargs++;
                    b->pos++;
                    b->expect_value = true;
                    b->ctor_field_start = true;
                    top->haskey = false;
                    continue;
                }
                if (top->haskey) {
                    /* keyed field: key items + value item on top */
                    RItem *it = rpn_push(p, r, RI_TFIELD);
                    it->haskey = 1;
                    top->nhash++;
                    b->pos++;
                    b->expect_value = true;
                    b->ctor_field_start = true;
                    top->haskey = false;
                    continue;
                }
                /* positional: value item on top */
                rpn_push(p, r, RI_TPOS);
                top->nargs++;
                b->pos++;
                b->expect_value = true;
                b->ctor_field_start = true;
                continue;
            }
            return b->pos;
        }
        if (t->kind == '=') {
            /* keyed constructor field: '[' expr ']' '=' value */
            OpEnt *top = b->nops > 0 ? &b->ops[b->nops - 1] : NULL;
            if (top && top->kind == OC_CTOR && top->haskey) {
                b->pos++;
                b->expect_value = true;
                continue;
            }
            return b->pos;
        }
        int prec = bin_prec(t->kind);
        if (prec > 0) {
            if (t->kind == TK_AND || t->kind == TK_OR) {
                reduce_ops(b, prec, true);
                rpn_push(p, r, t->kind == TK_AND ? RI_AND : RI_OR);
                push_op(b, t->kind == TK_AND ? OC_AND : OC_OR, 0, (uint8_t)prec);
                b->pos++;
                b->expect_value = true;
                continue;
            }
            bool incl = !(t->kind == '^');
            reduce_ops(b, prec, incl);
            push_op(b, OC_BIN, (uint16_t)t->kind, (uint8_t)prec);
            b->pos++;
            b->expect_value = true;
            continue;
        }
        /* no operator: the expression ends; reduce what is open */
        reduce_expr(b);
        for (int j = 0; j < b->nops; j++) {
            if (b->ops[j].kind == OC_PAREN || b->ops[j].kind == OC_CALL ||
                b->ops[j].kind == OC_BRACKET || b->ops[j].kind == OC_CTOR) {
                perr(p, "unbalanced expression");
                return -1;
            }
        }
        return b->pos;
    }
}

/* ---------- function bodies ---------- */

static int func_body(P *p, Engine *e, FuncState *parent, int paren_pos,
                     int fn_pos, const char *selfname, uint32_t selflen) {
    /* bound nesting depth, not the total function count */
    int depth = 0;
    for (const FuncState *f = parent; f != NULL; f = f->prev) {
        if (++depth >= MAXFS) { perr(p, "too many nested functions"); return -1; }
    }
    if (p->nfs >= p->fpoolcap) {
        int ncap = p->fpoolcap ? p->fpoolcap * 2 : 64;
        p->fpool = (FuncState **)ljx_mem_realloc(p->fpool,
            (size_t)ncap * sizeof(FuncState *));
        p->fpoolcap = ncap;
    }
    FuncState *fs = (FuncState *)ljx_mem_alloc(sizeof(FuncState));
    if (fs == NULL) { perr(p, "out of memory"); return -1; }
    p->fpool[p->nfs++] = fs;
    cg_init(fs, parent, &p->lx, p->L);
    /* snapshot enclosing visibility at the literal position: locals and
     * upvalues declared later in the enclosing frames must not resolve */
    fs->nenc = 0;
    for (FuncState *f = parent; f != NULL && fs->nenc < MAXFS; f = f->prev) {
        fs->encvis[fs->nenc] = f->nactvar;
        fs->encuv[fs->nenc] = (uint16_t)(f->p->nupvals & 0xffffu);
        fs->nenc++;
    }
    if (selfname != NULL) { cg_new_local(fs, selfname, selflen); }
    int pos = paren_pos;
    if (p->tok[pos].kind != '(') { perr(p, "'(' expected"); return -1; }
    pos++;
    bool vararg = false;
    int nparams = 0;
    if (p->tok[pos].kind != ')') {
        for (;;) {
            if (p->tok[pos].kind == TK_NAME) {
                cg_new_local(fs, p->tok[pos].str, p->tok[pos].len);
                nparams++;
                pos++;
            } else if (p->tok[pos].kind == TK_DOTS) {
                vararg = true;
                pos++;
            } else {
                perr(p, "<name> or '...' expected");
                return -1;
            }
            if (p->tok[pos].kind == ',') { pos++; continue; }
            break;
        }
    }
    if (p->tok[pos].kind != ')') { perr(p, "')' expected"); return -1; }
    pos++;
    if (vararg) { fs->p->flags |= (uint8_t)PF_VARARG; }
    if (nparams + (selfname != NULL ? 1 : 0) > 200) {
        perr(p, "too many parameters");
        return -1;
    }
    fs->p->nparams = (uint8_t)(nparams + (selfname != NULL ? 1 : 0));
    cg_block_enter(fs, 0);
    if (e->nw >= 512) { perr(p, "too many nested constructs"); return -1; }
    WItem *w = &e->w[e->nw++];
    memset(w, 0, sizeof *w);
    w->kind = WI_BLOCK;
    w->fs = fs;
    w->from = pos;
    w->finalize = 1;
    w->quiet = 1; /* the builder already owns the resume position */
    /* append to the parent's proto list so CLOSURE can reference it */
    Proto *pp = parent->p;
    if (pp->nprotos == 0) {
        pp->protos = (Proto **)ljx_mem_alloc(8 * sizeof(Proto *));
        parent->cap_pr = 8;
    } else if (pp->nprotos >= parent->cap_pr) {
        parent->cap_pr *= 2;
        pp->protos = (Proto **)ljx_mem_realloc(pp->protos,
            (size_t)parent->cap_pr * sizeof(Proto *));
    }
    pp->protos[pp->nprotos++] = fs->p;
    return skim_body(p, fn_pos);
}

/* ---------- leaf statements ---------- */

static bool is_block_closer(int t) {
    return t == TK_END || t == TK_ELSE || t == TK_ELSEIF || t == TK_UNTIL ||
           t == TK_EOF;
}

static int expr_full(P *p, Engine *e, FuncState *fs, int pos, Exp *out) {
    Builder b;
    memset(&b, 0, sizeof b);
    b.p = p;
    b.fs = fs;
    b.ectx = e;
    b.r = &e->rpn;
    rpn_reset(&e->rpn);
    b.pos = pos;
    int end = build_expr(&b);
    if (end < 0 || b.nops != 0) { perr(p, "syntax error"); return -1; }
    if (end == pos) { perr(p, "expression expected"); return -1; }
    if (consume_expr(p, fs, &e->rpn, out) != 0) { return -1; }
    return end;
}

static int stmt_local(P *p, Engine *e, FuncState *fs, int pos) {
    pos++; /* 'local' */
    if (p->tok[pos].kind == TK_FUNCTION) {
        /* local function name ( params ) body end */
        const char *name;
        uint32_t len;
        if (p->tok[pos + 1].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
        name = p->tok[pos + 1].str;
        len = p->tok[pos + 1].len;
        cg_new_local(fs, name, len); /* visible to its own body for recursion */
        int end = func_body(p, e, fs, pos + 2, pos, NULL, 0);
        if (end < 0) { return -1; }
        /* record the local function name for tracebacks */
        p->fpool[p->nfs - 1]->p->dbgname = ljx_str_new(p->L, name, len);
        if ((int)fs->p->nprotos - 1 > (int)MAXARG_Bx) {
            perr(p, "too many nested functions");
            return -1;
        }
        int reg = fs->nactvar - 1;
        cg_emit(fs, mk_ABx(OP_CLOSURE, (uint32_t)reg, fs->p->nprotos - 1));
        return end;
    }
    const char *names[200];
    uint32_t lens[200];
    int nvars = 0;
    for (;;) {
        if (p->tok[pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
        if (nvars >= 200) { perr(p, "too many local variables"); return -1; }
        names[nvars] = p->tok[pos].str;
        lens[nvars] = p->tok[pos].len;
        nvars++;
        pos++;
        if (p->tok[pos].kind == ',') { pos++; continue; }
        break;
    }
    if (p->tok[pos].kind != '=') {
        cg_nil(fs, fs->freereg, nvars);
        for (int i = 0; i < nvars; i++) { cg_new_local(fs, names[i], lens[i]); }
        return pos;
    }
    pos++;
    int nexp = 0;
    int end = -1;
    int base = fs->nactvar;
    for (;;) {
        Exp out;
        int e2 = expr_full(p, e, fs, pos, &out);
        if (e2 < 0) { return -1; }
        bool last = !(p->tok[e2].kind == ',');
        nexp++;
        if (last && nexp < nvars && (out.kind == EK_CALL || out.kind == EK_VARG)) {
            cg_adjust_call(fs, &out, nvars - nexp + 1);
            nexp = nvars; /* values already fill the target registers */
        } else {
            cg_discharge_atreg(fs, &out, base + nexp - 1);
            if (cg_failed(fs)) { return -1; }
        }
        if (!last) { pos = e2 + 1; continue; }
        end = e2;
        break;
    }
    if (nexp < nvars) { cg_nil(fs, fs->freereg, nvars - nexp); }
    for (int i = 0; i < nvars; i++) { cg_new_local(fs, names[i], lens[i]); }
    return end;
}

static int stmt_return(P *p, Engine *e, FuncState *fs, int pos) {
    pos++;
    if (is_block_closer(p->tok[pos].kind)) {
        cg_emit(fs, mk_ABC(OP_RETURN, 0, 1, 0));
        return pos;
    }
    int a = fs->freereg;
    int rbase = a;
    int nres = 0;
    bool emitted = false;
    for (;;) {
        Exp out;
        int e2 = expr_full(p, e, fs, pos, &out);
        if (e2 < 0) { return -1; }
        bool last = !(p->tok[e2].kind == ',');
        bool paren = e->rpn.n > 0 && e->rpn.v[e->rpn.n - 1].kind == RI_ADJUST;
        bool has_esc = (out.t >= 0 || out.f >= 0);
        if (last && (out.kind == EK_CALL || out.kind == EK_VARG) && !paren &&
            !has_esc) {
            /* forward the open result count to the caller */
            cg_adjust_call(fs, &out, MULTRET);
            if (nres == 0 && out.kind == EK_CALL) {
                /* tail call: the interpreter relocates the window to the
                 * frame base, so the window position does not matter */
                uint32_t call = fs->p->insns[out.op];
                uint32_t b = insn_b(call);
                cg_fix(fs, out.op, mk_ABC(OP_TAILCALL, (uint32_t)out.reg, b, 0));
            } else {
                cg_emit(fs, mk_ABC(OP_RETURN, (uint32_t)a, 0, 0));
            }
            emitted = true;
        } else {
            cg_discharge_nextreg(fs, &out);
            if (cg_failed(fs)) { return -1; }
            if (nres == 0) { rbase = cg_valreg(&out); }
            nres++;
        }
        if (!last) { pos = e2 + 1; continue; }
        if (!emitted) {
            cg_emit(fs, mk_ABC(OP_RETURN, (uint32_t)rbase,
                               (uint32_t)(nres + 1), 0));
        }
        return e2;
    }
}

static int stmt_break(P *p, Engine *e, FuncState *fs, int pos) {
    pos++;
    for (int i = e->nw - 1; i >= 0; i--) {
        WItem *w = &e->w[i];
        if (w->kind == WI_WHILE || w->kind == WI_REPEAT ||
            w->kind == WI_NUMFOR || w->kind == WI_GENFOR) {
            if (cg_loop_need_uclo(fs, w->blidx)) {
                cg_emit(fs, mk_ABC(OP_CLOSE, (uint32_t)w->breg, 0, 0));
            }
            int j = cg_jump(fs);
            w->break_list = cg_concat(fs, w->break_list, j);
            return pos;
        }
    }
    perr(p, "break outside a loop");
    return -1;
}

static int stmt_expr(P *p, Engine *e, FuncState *fs, int pos) {
    Exp first;
    int e1 = expr_full(p, e, fs, pos, &first);
    if (e1 < 0) { return -1; }
    if (p->tok[e1].kind == ',' || p->tok[e1].kind == '=') {
        Exp targets[64];
        int ntargets = 1;
        targets[0] = first;
        int tp = e1;
        while (p->tok[tp].kind == ',') {
            Exp t2;
            int e2 = expr_full(p, e, fs, tp + 1, &t2);
            if (e2 < 0) { return -1; }
            if (ntargets >= 64) { perr(p, "too many assignment targets"); return -1; }
            targets[ntargets++] = t2;
            tp = e2;
        }
        if (p->tok[tp].kind != '=') { perr(p, "'=' expected"); return -1; }
        for (int i = 0; i < ntargets; i++) {
            int k = targets[i].kind;
            if (k != EK_LOCAL && k != EK_UPVAL && k != EK_GLOBAL &&
                k != EK_INDEXED) {
                perr(p, "cannot assign to this expression");
                return -1;
            }
        }
        int base = fs->freereg;
        int nexp = 0;
        int end = -1;
        int lastpos = tp + 1;
        for (;;) {
            Exp out;
            int e2 = expr_full(p, e, fs, lastpos, &out);
            if (e2 < 0) { return -1; }
            bool last = !(p->tok[e2].kind == ',');
            nexp++;
            if (last && nexp < ntargets && (out.kind == EK_CALL || out.kind == EK_VARG)) {
                cg_adjust_call(fs, &out, ntargets - nexp + 1);
                nexp = ntargets; /* values already fill the target registers */
            } else {
                cg_discharge_atreg(fs, &out, base + nexp - 1);
                if (cg_failed(fs)) { return -1; }
            }
            if (!last) { lastpos = e2 + 1; continue; }
            end = e2;
            break;
        }
        if (nexp < ntargets) { cg_nil(fs, base + nexp, ntargets - nexp); }
        for (int i = ntargets - 1; i >= 0; i--) {
            Exp *t = &targets[i];
            int src = base + i;
            switch (t->kind) {
            case EK_LOCAL:
                cg_emit(fs, mk_ABC(OP_MOVE, (uint32_t)t->reg, (uint32_t)src, 0));
                break;
            case EK_UPVAL:
                cg_emit(fs, mk_ABC(OP_SETUPVAL, (uint32_t)src, (uint32_t)t->reg, 0));
                break;
            case EK_GLOBAL:
                if (t->kidx > (int)MAXARG_Bx) { perr(p, "too many constants"); return -1; }
                cg_emit(fs, mk_ABx(OP_SETGLOBAL, (uint32_t)src, (uint32_t)t->kidx));
                break;
            case EK_INDEXED:
                cg_tset(fs, t, src);
                break;
            default: break;
            }
        }
        fs->freereg = (uint16_t)fs->nactvar;
        return end;
    }
    if (first.kind != EK_CALL || first.t >= 0 || first.f >= 0) {
        if (first.kind != EK_CALL) { perr(p, "syntax error"); return -1; }
        /* an and/or merged call keeps escape lists: resolve to a value */
        cg_discharge_anyreg(fs, &first);
        if (cg_failed(fs)) { return -1; }
        fs->freereg = (uint16_t)fs->nactvar;
        return e1;
    }
    cg_adjust_call(fs, &first, 0);
    fs->freereg = (uint16_t)fs->nactvar;
    return e1;
}

static int stmt_funcdef(P *p, Engine *e, FuncState *fs, int pos) {
    pos++; /* 'function' */
    int fn_tok = pos - 1;
    Exp target;
    memset(&target, 0, sizeof target);
    target.t = target.f = -1;
    const char *nm;
    uint32_t ln;
    if (p->tok[pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
    nm = p->tok[pos].str;
    ln = p->tok[pos].len;
    pos++;
    if (!cg_searchvar(fs, nm, ln, &target)) {
        int uv = cg_upval(fs, nm, ln);
        if (uv >= 0) {
            target.kind = EK_UPVAL;
            target.reg = uv;
        } else {
            int k = intern_kstr(p, fs, nm, ln);
            if (k < 0) { return -1; }
            target.kind = EK_GLOBAL;
            target.kidx = k;
        }
    }
    const char *mname = NULL;
    uint32_t mlen = 0;
    while (p->tok[pos].kind == '.') {
        pos++;
        if (p->tok[pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
        Exp key;
        memset(&key, 0, sizeof key);
        key.kind = EK_STR;
        key.t = key.f = -1;
        int k = intern_kstr(p, fs, p->tok[pos].str, p->tok[pos].len);
        if (k < 0) { return -1; }
        key.kidx = k;
        cg_index(fs, &target, &key);
        pos++;
    }
    if (p->tok[pos].kind == ':') {
        pos++;
        if (p->tok[pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
        mname = p->tok[pos].str;
        mlen = p->tok[pos].len;
        pos++;
    }
    int end = func_body(p, e, fs, pos, fn_tok, mname, mlen);
    if (end < 0) { return -1; }
    rpn_reset(&e->rpn);
    RItem *it = rpn_push(p, &e->rpn, RI_FUNC);
    it->proto = fs->p->nprotos - 1;
    Exp out;
    if (consume_expr(p, fs, &e->rpn, &out) != 0) { return -1; }
    cg_discharge_nextreg(fs, &out);
    if (cg_failed(fs)) { return -1; }
    int src = fs->freereg - 1;
    switch (target.kind) {
    case EK_LOCAL:
        cg_emit(fs, mk_ABC(OP_MOVE, (uint32_t)target.reg, (uint32_t)src, 0));
        break;
    case EK_UPVAL:
        cg_emit(fs, mk_ABC(OP_SETUPVAL, (uint32_t)src, (uint32_t)target.reg, 0));
        break;
    case EK_GLOBAL:
        if (target.kidx > (int)MAXARG_Bx) { perr(p, "too many constants"); return -1; }
        cg_emit(fs, mk_ABx(OP_SETGLOBAL, (uint32_t)src, (uint32_t)target.kidx));
        break;
    case EK_INDEXED:
        cg_tset(fs, &target, src);
        break;
    default: break;
    }
    fs->freereg = (uint16_t)fs->nactvar;
    return end;
}

/* ---------- control constructs ---------- */

static void push_block(Engine *e, FuncState *fs, int from) {
    if (e->nw >= 512) { perr(e->p, "too many nested constructs"); return; }
    WItem *w = &e->w[e->nw++];
    memset(w, 0, sizeof *w);
    w->kind = WI_BLOCK;
    w->fs = fs;
    w->from = from;
}

static int step_if(Engine *e, WItem *w, int pos) {
    P *p = e->p;
    FuncState *fs = w->fs;
    if (w->phase == 0) {
        pos++; /* 'if' or 'elseif' */
        Exp cond;
        int e2 = expr_full(p, e, fs, pos, &cond);
        if (e2 < 0) { return -1; }
        if (p->tok[e2].kind != TK_THEN) { perr(p, "'then' expected"); return -1; }
        int always = cg_goif(fs, &cond, false);
        w->jtop = -1;
        w->exit_list = -1;
        if (always == 0) {
            cg_patch_cond(fs, cond.t, cg_pc(fs));
            w->exit_list = cond.f; /* false jumps to the next arm */
        } else if (always == 1) {
            /* statically false condition: skip the arm unconditionally */
            w->exit_list = cg_jump(fs);
        }
        /* always == 2: the arm always runs; the arm-exit jump emitted at the
         * next arm or end skips the dead remaining arms */
        cg_block_enter(fs, 0);
        push_block(e, fs, e2 + 1);
        w->phase = 1;
        return e2 + 1;
    }
    if (w->phase == 1) {
        int t = p->tok[pos].kind;
        if (t == TK_ELSEIF) {
            /* a taken arm jumps over the remaining arms */
            int j = cg_jump(fs);
            w->jend = cg_concat(fs, w->jend, j);
            if (w->exit_list >= 0) { cg_patchtohere(fs, w->exit_list); }
            w->phase = 0;
            return pos;
        }
        if (t == TK_ELSE) {
            int j = cg_jump(fs);
            if (w->exit_list >= 0) { cg_patchtohere(fs, w->exit_list); }
            w->exit_list = -1;
            w->jtop = -2; /* arm was taken: else is the fallthrough */
            cg_block_enter(fs, 0);
            push_block(e, fs, pos + 1);
            w->phase = 2;
            w->jend = j;
            return pos + 1;
        }
        if (t == TK_END) {
            if (w->exit_list >= 0) { cg_patchtohere(fs, w->exit_list); }
            cg_patchtohere(fs, w->jend);
            e->nw--;
            return pos + 1;
        }
        perr(p, "'end' expected");
        return -1;
    }
    /* phase 2: else body done */
    if (p->tok[pos].kind != TK_END) { perr(p, "'end' expected"); return -1; }
    cg_patchtohere(fs, w->jend);
    e->nw--;
    return pos + 1;
}

static int step_while(Engine *e, WItem *w, int pos) {
    P *p = e->p;
    FuncState *fs = w->fs;
    if (w->phase == 0) {
        pos++;
        w->jtop = cg_pc(fs); /* condition code starts here */
        Exp cond;
        int e2 = expr_full(p, e, fs, pos, &cond);
        if (e2 < 0) { return -1; }
        if (p->tok[e2].kind != TK_DO) { perr(p, "'do' expected"); return -1; }
        int always = cg_goif(fs, &cond, false);
        w->exit_list = -1;
        w->exit2 = 0;
        if (always == 0) {
            cg_patch_cond(fs, cond.t, cg_pc(fs));
            w->exit_list = cond.f;
        } else if (always == 1) {
            /* condition statically false: jump over the never-run body */
            w->exit_list = cg_jump(fs);
            w->exit2 = 1;
        }
        /* always == 2: condition statically true; no exit list */
        cg_block_enter(fs, 1);
        w->blidx = fs->nbl - 1;
        w->breg = fs->bl[w->blidx].nactvar;
        push_block(e, fs, e2 + 1);
        w->phase = 1;
        return e2 + 1;
    }
    if (p->tok[pos].kind != TK_END) { perr(p, "'end' expected"); return -1; }
    /* the body block left at its 'end' closer (closing its upvalues);
     * exit2 == 1 marks a statically false loop with no back edge */
    if (w->exit2 != 1) {
        int j = cg_jump(fs);
        cg_patch(fs, j, w->jtop);
        w->exit_list = (w->exit_list == -1 || w->exit_list == -2)
            ? w->break_list
            : cg_concat(fs, w->exit_list, w->break_list);
    }
    cg_patchtohere(fs, w->exit_list);
    e->nw--;
    return pos + 1;
}

static int step_repeat(Engine *e, WItem *w, int pos) {
    P *p = e->p;
    FuncState *fs = w->fs;
    if (w->phase == 0) {
        pos++;
        w->jtop = cg_pc(fs);
        cg_block_enter(fs, 1);
        w->blidx = fs->nbl - 1;
        w->breg = fs->bl[w->blidx].nactvar;
        push_block(e, fs, pos);
        e->w[e->nw - 1].defer = 1; /* until sees the body locals */
        w->phase = 1;
        return pos;
    }
    if (p->tok[pos].kind != TK_UNTIL) { perr(p, "'until' expected"); return -1; }
    Exp cond;
    int e2 = expr_full(p, e, fs, pos + 1, &cond);
    if (e2 < 0) { return -1; }
    int always = cg_goif(fs, &cond, true);
    if (always != 1) {
        /* close body upvalues on the loop-back path; the exit path closes at
         * the deferred block leave below */
        if (fs->bl[w->blidx].need_uclo) {
            cg_emit(fs, mk_ABC(OP_CLOSE, (uint32_t)w->breg, 0, 0));
        }
        int j = cg_jump(fs);
        cg_patch(fs, j, w->jtop);
        int exit = cg_pc(fs);
        if (always == 0) {
            /* jumps when the condition holds: the exit target is here */
            cg_patch_cond(fs, cond.t, exit);
        }
    }
    cg_patchtohere(fs, w->break_list);
    cg_block_leave(fs); /* deferred: until saw the body locals */
    e->nw--;
    return e2;
}

static int step_numfor(Engine *e, WItem *w, int pos) {
    P *p = e->p;
    FuncState *fs = w->fs;
    if (w->phase == 0) {
        pos++; /* 'for' */
        const char *name;
        uint32_t len;
        if (p->tok[pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
        name = p->tok[pos].str;
        len = p->tok[pos].len;
        pos++;
        if (p->tok[pos].kind != '=') { perr(p, "'=' expected"); return -1; }
        pos++;
        int a = fs->freereg;
        w->a = a;
        Exp v;
        int e2 = expr_full(p, e, fs, pos, &v);
        if (e2 < 0) { return -1; }
        if (p->tok[e2].kind != ',') { perr(p, "',' expected"); return -1; }
        cg_reservereg(fs, 1);
        cg_discharge_reg(fs, &v, a);
        e2 = expr_full(p, e, fs, e2 + 1, &v);
        if (e2 < 0) { return -1; }
        cg_reservereg(fs, 1);
        cg_discharge_reg(fs, &v, a + 1);
        if (p->tok[e2].kind == ',') {
            e2 = expr_full(p, e, fs, e2 + 1, &v);
            if (e2 < 0) { return -1; }
            cg_reservereg(fs, 1);
            cg_discharge_reg(fs, &v, a + 2);
        } else {
            int k = cg_knum(fs, 1.0);
            cg_reservereg(fs, 1);
            cg_loadk(fs, a + 2, k);
        }
        if (p->tok[e2].kind != TK_DO) { perr(p, "'do' expected"); return -1; }
        cg_block_enter(fs, 1);
        w->blidx = fs->nbl - 1;
        w->breg = a + 3;
        cg_new_local(fs, NULL, 0);
        cg_new_local(fs, NULL, 0);
        cg_new_local(fs, NULL, 0);
        cg_new_local(fs, name, len);
        cg_emit(fs, mk_AsBx(OP_FORPREP, (uint32_t)a, 0)); /* patched at loop end */
        push_block(e, fs, e2 + 1);
        w->phase = 1;
        w->jtop = cg_pc(fs); /* body start */
        return e2 + 1;
    }
    if (p->tok[pos].kind != TK_END) { perr(p, "'end' expected"); return -1; }
    /* the body block left at its 'end' closer, closing its upvalues above
     * the loop base right before the back edge */
    {   /* FORLOOP branches back to the body start */
        int fl = cg_emit(fs, mk_AsBx(OP_FORLOOP, (uint32_t)w->a, 0));
        cg_fix_sbx(fs, fl, mk_AsBx(OP_FORLOOP, (uint32_t)w->a, 0),
                   (int32_t)(w->jtop - fl - 1));
        w->break_list = cg_concat(fs, w->exit_list, w->break_list);
        cg_patchtohere(fs, w->break_list);
        /* patch FORPREP to jump to the FORLOOP just emitted */
        int prep = w->jtop - 1;
        cg_fix_sbx(fs, prep, mk_AsBx(OP_FORPREP, (uint32_t)w->a, 0),
                   (int32_t)(fl - prep - 1));
    }
    /* the loop body block already left this block */
    e->nw--;
    return pos + 1;
}

static int step_genfor(Engine *e, WItem *w, int pos) {
    P *p = e->p;
    FuncState *fs = w->fs;
    if (w->phase == 0) {
        pos++; /* 'for' */
        int c = fs->freereg;
        w->a = c;
        const char *names[64];
        uint32_t lens[64];
        int nvars = 0;
        for (;;) {
            if (p->tok[pos].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
            if (nvars >= 64) { perr(p, "too many variables"); return -1; }
            names[nvars] = p->tok[pos].str;
            lens[nvars] = p->tok[pos].len;
            nvars++;
            pos++;
            if (p->tok[pos].kind == ',') { pos++; continue; }
            break;
        }
        if (p->tok[pos].kind != TK_IN) { perr(p, "'in' expected"); return -1; }
        pos++;
        w->nvars = nvars;
        int nexp = 0;
        int lastpos = pos;
        for (;;) {
            Exp out;
            int e2 = expr_full(p, e, fs, lastpos, &out);
            if (e2 < 0) { return -1; }
            bool last = !(p->tok[e2].kind == ',');
            nexp++;
            if (last && nexp < 3 && (out.kind == EK_CALL || out.kind == EK_VARG)) {
                cg_adjust_call(fs, &out, 3 - nexp + 1);
                fs->freereg = (uint16_t)(c + 3);
                nexp = 3;
                lastpos = e2;
                break;
            }
            cg_discharge_anyreg(fs, &out);
            if (!last) { lastpos = e2 + 1; continue; }
            lastpos = e2;
            break;
        }
        if (nexp < 3) { cg_nil(fs, c + nexp, 3 - nexp); }
        if (p->tok[lastpos].kind != TK_DO) { perr(p, "'do' expected"); return -1; }
        cg_block_enter(fs, 1);
        w->blidx = fs->nbl - 1;
        cg_new_local(fs, NULL, 0);
        cg_new_local(fs, NULL, 0);
        cg_new_local(fs, NULL, 0);
        w->breg = c + 3;
        for (int i = 0; i < nvars; i++) { cg_new_local(fs, names[i], lens[i]); }
        w->jtop = cg_emit(fs, mk_ABC(OP_TFORCALL, (uint32_t)c, 0,
                                      (uint32_t)nvars));
        w->exit2 = cg_emit(fs, mk_AsBx(OP_TFORLOOP, (uint32_t)c, 0));
        push_block(e, fs, lastpos + 1);
        w->phase = 1;
        return lastpos + 1;
    }
    if (p->tok[pos].kind != TK_END) { perr(p, "'end' expected"); return -1; }
    {
        int j = cg_jump(fs);
        cg_patch(fs, j, w->jtop);
        int exit = cg_pc(fs);
        /* TFORLOOP branches to the exit when the control value is nil */
        cg_fix_sbx(fs, w->exit2, mk_AsBx(OP_TFORLOOP, (uint32_t)w->a, 0),
                   (int32_t)(exit - w->exit2 - 1));
        cg_patchtohere(fs, w->break_list);
    }
    /* the loop body block already left this block */
    e->nw--;
    return pos + 1;
}

/* ---------- engine ---------- */

static int step_block(Engine *e, WItem *w) {
    P *p = e->p;
    FuncState *fs = w->fs;
    int pos = w->from;
    if (pos >= p->ntok || is_block_closer(p->tok[pos].kind)) {
        if (w->owns) {
            /* a do ... end block consumes its own 'end' */
            if (p->tok[pos].kind != TK_END) { perr(p, "'end' expected"); return -1; }
            cg_block_leave(fs);
            e->nw--;
            return pos + 1;
        }
        if (w->defer) {
            /* the enclosing construct leaves this block itself */
            e->nw--;
            return pos;
        }
        if (w->finalize) {
            if (fs->prev == NULL) {
                if (p->tok[pos].kind != TK_EOF) { perr(p, "'end' expected"); return -1; }
            } else {
                if (p->tok[pos].kind != TK_END) { perr(p, "'end' expected"); return -1; }
                pos++;
            }
            /* leave the body block first so an upvalue CLOSE lands before
             * the implicit return */
            cg_block_leave(fs);
            cg_finish(fs);
            e->nw--;
            return pos;
        }
        cg_block_leave(fs);
        e->nw--;
        /* hand the closer position to the enclosing construct */
        return pos;
    }
    p->lx.t = p->tok[pos];
    fs->cline = p->tok[pos].line;
    int k = p->tok[pos].kind;
    if (k == ';') { return pos + 1; }
    if (k == TK_IF || k == TK_WHILE || k == TK_REPEAT || k == TK_FOR) {
        if (e->nw >= 512) { perr(p, "too many nested constructs"); return -1; }
        WItem *n = &e->w[e->nw++];
        memset(n, 0, sizeof *n);
        n->fs = fs;
        n->exit_list = -1;
        n->break_list = -1;
        n->jend = -1;
        n->exit2 = -1;
        if (k == TK_IF) { n->kind = WI_IF; }
        else if (k == TK_WHILE) { n->kind = WI_WHILE; }
        else if (k == TK_REPEAT) { n->kind = WI_REPEAT; }
        else {
            int q = pos + 1;
            if (p->tok[q].kind != TK_NAME) { perr(p, "<name> expected"); return -1; }
            n->kind = p->tok[q + 1].kind == '=' ? WI_NUMFOR : WI_GENFOR;
        }
        n->from = pos;
        return pos; /* the construct hands back its end position when done */
    }
    if (k == TK_DO) {
        cg_block_enter(fs, 0);
        push_block(e, fs, pos + 1);
        e->w[e->nw - 1].owns = 1;
        return pos + 1;
    }
    if (k == TK_FUNCTION) { return stmt_funcdef(p, e, fs, pos); }
    if (k == TK_LOCAL) { return stmt_local(p, e, fs, pos); }
    if (k == TK_RETURN) { return stmt_return(p, e, fs, pos); }
    if (k == TK_BREAK) { return stmt_break(p, e, fs, pos); }
    return stmt_expr(p, e, fs, pos);
}

static int run_engine(Engine *e) {
    P *p = e->p;
    while (e->nw > 0) {
        if (p->err != NULL) { return -1; }
        WItem *w = &e->w[e->nw - 1];
        int before = e->nw;
        int r = -1;
        switch (w->kind) {
        case WI_BLOCK: r = step_block(e, w); break;
        case WI_IF: r = step_if(e, w, w->from); break;
        case WI_WHILE: r = step_while(e, w, w->from); break;
        case WI_REPEAT: r = step_repeat(e, w, w->from); break;
        case WI_NUMFOR: r = step_numfor(e, w, w->from); break;
        case WI_GENFOR: r = step_genfor(e, w, w->from); break;
        default: e->nw--; continue;
        }
        if (r < 0) { return -1; }
        if (e->nw < before) {
            /* the step finished its construct; the parent resumes at r */
            if (e->nw > 0 && !w->quiet) { e->w[e->nw - 1].from = r; }
        } else {
            w->from = r;
        }
    }
    return 0;
}

/* ---------- entry ---------- */

Proto *ljx_compile(lua_State *L, const char *src, size_t len,
                   const char *chunkname, char **err) {
    P p;
    Engine e;
    memset(&p, 0, sizeof p);
    memset(&e, 0, sizeof e);
    p.L = L;
    /* a shebang line is not Lua source */
    if (len > 0 && src[0] == '#') {
        while (len > 0 && src[0] != '\n') { src++; len--; }
        if (len > 0) { src++; len--; }
    }
    ljx_lex_init(&p.lx, src, len, chunkname);
    e.p = &p;
    p.err = NULL;
    /* collect tokens; TK_STR payloads are copied to stable storage */
    for (;;) {
        ljx_lex_next(&p.lx);
        if (p.lx.has_err) {
            for (int i = 0; i < p.ntok; i++) {
                if (p.tok[i].kind == TK_STR) {
                    ljx_mem_free(p.tok[i].str, p.tok[i].len + 1);
                }
            }
            ljx_mem_free(p.tok, (size_t)p.tokcap * sizeof(Token));
            if (p.lx.sbuf != NULL) { ljx_mem_free(p.lx.sbuf, p.lx.scap); }
            *err = strdup_(p.lx.errbuf);
            return NULL;
        }
        if (p.ntok >= p.tokcap) {
            if (p.tokcap > (1 << 24)) {
                for (int i = 0; i < p.ntok; i++) {
                    if (p.tok[i].kind == TK_STR) {
                        ljx_mem_free(p.tok[i].str, p.tok[i].len + 1);
                    }
                }
                ljx_mem_free(p.tok, (size_t)p.tokcap * sizeof(Token));
                if (p.lx.sbuf != NULL) { ljx_mem_free(p.lx.sbuf, p.lx.scap); }
                *err = strdup_("chunk too large");
                return NULL;
            }
            int ncap = p.tokcap ? p.tokcap * 2 : 256;
            Token *nt = (Token *)ljx_mem_realloc(p.tok, (size_t)ncap * sizeof(Token));
            p.tok = nt;
            p.tokcap = ncap;
        }
        Token *t = &p.tok[p.ntok++];
        *t = p.lx.t;
        if (t->kind == TK_STR) {
            char *cp = (char *)ljx_mem_alloc(t->len + 1);
            if (cp != NULL) { memcpy(cp, t->str, t->len); }
            t->str = cp;
        }
        if (t->kind == TK_EOF) { break; }
    }
    /* main function state */
    FuncState *fs = (FuncState *)ljx_mem_alloc(sizeof(FuncState));
    p.fpoolcap = 64;
    p.fpool = (FuncState **)ljx_mem_alloc(
        (size_t)p.fpoolcap * sizeof(FuncState *));
    p.fpool[0] = fs;
    p.nfs = 1;
    if (fs == NULL) { *err = strdup_("out of memory"); return NULL; }
    cg_init(fs, NULL, &p.lx, L);
    fs->p->flags |= (uint8_t)PF_VARARG;
    cg_block_enter(fs, 0);
    {
        WItem *w = &e.w[e.nw++];
        memset(w, 0, sizeof *w);
        w->kind = WI_BLOCK;
        w->fs = fs;
        w->from = 0;
        w->finalize = 1;
    }
    if (run_engine(&e) == 0 && !p.lx.has_err) {
        Proto *result = fs->p;
        /* free token string copies */
        for (int i = 0; i < p.ntok; i++) {
            if (p.tok[i].kind == TK_STR) {
                ljx_mem_free(p.tok[i].str, p.tok[i].len + 1);
            }
        }
        ljx_mem_free(p.tok, (size_t)p.tokcap * sizeof(Token));
        ljx_mem_free(e.rpn.v, (size_t)e.rpn.cap * sizeof(RItem));
        if (p.lx.sbuf != NULL) { ljx_mem_free(p.lx.sbuf, p.lx.scap); }
        /* FuncState shells are compiler scratch; protos are owned by parents */
        for (int i = 0; i < p.nfs; i++) {
            ljx_mem_free(p.fpool[i], sizeof(FuncState));
        }
        ljx_mem_free(p.fpool, (size_t)p.fpoolcap * sizeof(FuncState *));
        return result;
    }
    if (p.err != NULL) { *err = p.err; }
    else if (p.lx.has_err) { *err = strdup_(p.lx.errbuf); }
    else { *err = strdup_("syntax error"); }
    /* error exits free the scratch the compiler owns; protos leak until the
     * runtime owns prototype lifetimes (the collector is not built yet) */
    for (int i = 0; i < p.ntok; i++) {
        if (p.tok[i].kind == TK_STR) {
            ljx_mem_free(p.tok[i].str, p.tok[i].len + 1);
        }
    }
    ljx_mem_free(p.tok, (size_t)p.tokcap * sizeof(Token));
    ljx_mem_free(e.rpn.v, (size_t)e.rpn.cap * sizeof(RItem));
    if (p.lx.sbuf != NULL) { ljx_mem_free(p.lx.sbuf, p.lx.scap); }
    for (int i = 0; i < p.nfs; i++) {
        ljx_mem_free(p.fpool[i], sizeof(FuncState));
    }
    ljx_mem_free(p.fpool, (size_t)p.fpoolcap * sizeof(FuncState *));
    return NULL;
}

/* strdup replacement: the memory subsystem owns allocation policy */
static char *strdup_(const char *s) {
    size_t n = strlen(s) + 1;
    char *r = (char *)ljx_mem_alloc(n);
    if (r != NULL) { memcpy(r, s, n); }
    return r;
}
