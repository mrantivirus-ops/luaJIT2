#include "parse.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- errors ---------- */

void cg_error(FuncState *fs, const char *msg) {
    Lexer *lx = fs->lx;
    if (!lx->has_err) {
        lx->has_err = 1;
        snprintf(lx->errbuf, sizeof lx->errbuf, "%s:%u: %s", lx->chunkname,
                 lx->t.line, msg);
    }
}

bool cg_failed(FuncState *fs) { return fs->lx->has_err != 0; }

/* ---------- emit ---------- */

int cg_emit(FuncState *fs, uint32_t insn) {
    Proto *p = fs->p;
    if (cg_failed(fs)) { return -1; }
    if (p->nins == 0) {
        p->insns = (uint32_t *)ljx_mem_alloc(16 * sizeof(uint32_t));
        p->lines = (uint32_t *)ljx_mem_alloc(16 * sizeof(uint32_t));
        fs->cap_ins = 16;
    } else if (p->nins >= fs->cap_ins) {
        fs->cap_ins *= 2;
        p->insns = (uint32_t *)ljx_mem_realloc(p->insns,
            (size_t)fs->cap_ins * sizeof(uint32_t));
        p->lines = (uint32_t *)ljx_mem_realloc(p->lines,
            (size_t)fs->cap_ins * sizeof(uint32_t));
    }
    p->insns[p->nins] = insn;
    p->lines[p->nins] = fs->cline;
    p->nins++;
    return (int)p->nins - 1;
}

uint32_t cg_last(FuncState *fs) { return fs->p->insns[fs->p->nins - 1]; }

void cg_fix(FuncState *fs, int pc, uint32_t insn) { fs->p->insns[pc] = insn; }

void cg_fix_sbx(FuncState *fs, int pc, uint32_t insn, int32_t off) {
    if (off > MAXARG_sBx || off < -MAXARG_sBx) {
        cg_error(fs, "function too large");
        return;
    }
    /* the caller passes the opcode/A fields; the offset lands here */
    fs->p->insns[pc] = mk_AsBx(insn_op(insn), insn_a(insn), off);
}

int cg_pc(FuncState *fs) { return (int)fs->p->nins; }

/* jump lists: a JMP node's sBx field chains to the next node, stored as an
 * offset relative to the instruction after the jump; -1 terminates a list */

int cg_jump(FuncState *fs) { return cg_emit(fs, mk_AsBx(OP_JMP, 0, -1)); }

static void set_sbx(FuncState *fs, int pc, int32_t off) {
    if (off > MAXARG_sBx || off < -MAXARG_sBx) {
        cg_error(fs, "function too large");
        return;
    }
    uint32_t op = insn_op(fs->p->insns[pc]);
    uint32_t a = insn_a(fs->p->insns[pc]);
    fs->p->insns[pc] = mk_AsBx(op, a, off);
}

static int next_node(FuncState *fs, int pc) {
    int32_t off = insn_sbx(fs->p->insns[pc]);
    if (off == -1) { return -1; }
    return pc + 1 + off;
}

/* rewrite one jump node in place; list-walking callers must use this and
 * not cg_patch, which would re-walk the patched chain links as targets */
static void patch_one(FuncState *fs, int pc, int target) {
    set_sbx(fs, pc, (int32_t)(target - pc - 1));
}

void cg_patch(FuncState *fs, int list, int target) {
    if (list < 0) { return; }
    while (list >= 0) {
        int next = next_node(fs, list);
        patch_one(fs, list, target);
        list = next;
    }
}

int cg_concat(FuncState *fs, int l1, int l2) {
    if (l2 < 0) { return l1; }
    if (l1 < 0) { return l2; }
    int cur = l1;
    for (;;) {
        int next = next_node(fs, cur);
        if (next < 0) {
            set_sbx(fs, cur, (int32_t)(l2 - cur - 1));
            return l1;
        }
        cur = next;
    }
}

void cg_patchtohere(FuncState *fs, int list) {
    /* condition lists may carry pending TESTSET placeholders: resolve them */
    cg_patch_cond(fs, list, (int)fs->p->nins);
}

/* ---------- constants ---------- */

static uint64_t mix64(uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}

static int k_lookup(FuncState *fs, uint64_t key) {
    if (fs->ccap == 0) { return -1; }
    uint32_t i = (uint32_t)mix64(key) & (fs->ccap - 1);
    for (;;) {
        if (fs->cval[i] == -1) { return -1; }
        if (fs->ckey[i] == key) { return fs->cval[i]; }
        i = (i + 1) & (fs->ccap - 1);
    }
}

static void k_grow(FuncState *fs) {
    uint32_t ncap = fs->ccap ? fs->ccap * 2 : 64;
    uint64_t *ok = fs->ckey;
    int *ov = fs->cval;
    uint32_t ocap = fs->ccap;
    fs->ckey = (uint64_t *)ljx_mem_alloc((size_t)ncap * sizeof(uint64_t));
    fs->cval = (int *)ljx_mem_alloc((size_t)ncap * sizeof(int));
    if (fs->ckey == NULL || fs->cval == NULL) { return; }
    for (uint32_t i = 0; i < ncap; i++) { fs->cval[i] = -1; }
    fs->ccap = ncap;
    fs->cused = 0;
    for (uint32_t i = 0; i < ocap; i++) {
        if (ov[i] != -1) {
            uint32_t j = (uint32_t)mix64(ok[i]) & (ncap - 1);
            while (fs->cval[j] != -1) { j = (j + 1) & (ncap - 1); }
            fs->ckey[j] = ok[i];
            fs->cval[j] = ov[i];
            fs->cused++;
        }
    }
    ljx_mem_free(ok, (size_t)ocap * sizeof(uint64_t));
    ljx_mem_free(ov, (size_t)ocap * sizeof(int));
}

static int k_add(FuncState *fs, uint64_t box) {
    int hit = k_lookup(fs, box);
    if (hit >= 0) { return hit; }
    if (fs->cused * 2 >= fs->ccap) { k_grow(fs); }
    if (fs->p->nconst >= MAXARG_Ax) {
        cg_error(fs, "too many constants");
        return -1;
    }
    Proto *p = fs->p;
    if (p->nconst == 0) {
        p->consts = (Value *)ljx_mem_alloc(64 * sizeof(Value));
        fs->cap_k = 64;
    } else if (p->nconst >= fs->cap_k) {
        fs->cap_k *= 2;
        p->consts = (Value *)ljx_mem_realloc(p->consts,
            (size_t)fs->cap_k * sizeof(Value));
    }
    p->consts[p->nconst] = box;
    uint32_t j = (uint32_t)mix64(box) & (fs->ccap - 1);
    while (fs->cval[j] != -1) { j = (j + 1) & (fs->ccap - 1); }
    fs->ckey[j] = box;
    fs->cval[j] = (int)p->nconst;
    fs->cused++;
    return (int)p->nconst++;
}

int cg_knum(FuncState *fs, double d) {
    Value v;
    memcpy(&v, &d, sizeof v);
    v = val_canon(v);
    return k_add(fs, v);
}

int cg_kstr_box(FuncState *fs, uint64_t box) { return k_add(fs, box); }

void cg_loadk(FuncState *fs, int reg, int kidx) {
    if (kidx <= (int)MAXARG_Bx) {
        cg_emit(fs, mk_ABx(OP_LOADK, (uint32_t)reg, (uint32_t)kidx));
    } else if (kidx <= (int)MAXARG_Ax) {
        cg_emit(fs, mk_ABx(OP_LOADKX, (uint32_t)reg, 0));
        cg_emit(fs, mk_Ax(OP_EXTRAARG, (uint32_t)kidx));
    } else {
        cg_error(fs, "too many constants");
    }
}

/* ---------- registers ---------- */

static void checkstack(FuncState *fs, int n) {
    if (fs->freereg + n > MAXREGS) {
        cg_error(fs, "function or expression too complex");
        return;
    }
    if (fs->freereg + n > (int)fs->p->framesize) {
        fs->p->framesize = (uint16_t)(fs->freereg + n);
    }
}

void cg_reservereg(FuncState *fs, int n) {
    checkstack(fs, n);
    if (cg_failed(fs)) { return; }
    fs->freereg = (uint16_t)(fs->freereg + n);
}

void cg_freereg(FuncState *fs, int n) { fs->freereg = (uint16_t)(fs->freereg - n); }

void cg_nil(FuncState *fs, int from, int n) {
    if (n <= 0) { return; }
    checkstack(fs, from + n - fs->freereg);
    if (cg_failed(fs)) { return; }
    if (fs->p->nins > 0) {
        uint32_t last = cg_last(fs);
        if (insn_op(last) == OP_LOADNIL) {
            int la = (int)insn_a(last);
            int lb = (int)insn_b(last);
            if (la + lb + 1 == from) {
                cg_fix(fs, (int)fs->p->nins - 1,
                       mk_ABC(OP_LOADNIL, (uint32_t)la,
                              (uint32_t)(from + n - 1 - la), 0));
                return;
            }
        }
    }
    cg_emit(fs, mk_ABC(OP_LOADNIL, (uint32_t)from, (uint32_t)(n - 1), 0));
}

/* ---------- blocks ---------- */

void cg_block_enter(FuncState *fs, int isloop) {
    if (fs->nbl >= MAXVARS) { cg_error(fs, "too many nested blocks"); return; }
    BlockCnt *bl = &fs->bl[fs->nbl++];
    bl->nactvar = (uint16_t)fs->nactvar;
    bl->prev = fs->nbl - 2;
    bl->breaklist = -1;
    bl->isloop = isloop;
    bl->need_uclo = 0;
}

void cg_block_leave(FuncState *fs) {
    BlockCnt *bl = &fs->bl[fs->nbl - 1];
    if (bl->need_uclo) {
        /* close upvalues above the block entry before its slots are reused */
        cg_emit(fs, mk_ABC(OP_CLOSE, bl->nactvar, 0, 0));
        bl->need_uclo = 0;
    }
    for (int i = fs->nactvar - 1; i >= (int)bl->nactvar; i--) {
        fs->p->locs[i].endpc = (uint32_t)fs->p->nins;
    }
    fs->nactvar = bl->nactvar;
    fs->freereg = (uint16_t)fs->nactvar;
    fs->nbl--;
}

void cg_new_local(FuncState *fs, const char *name, uint32_t len) {
    if (fs->nactvar >= MAXVARS || fs->nactvar >= MAXREGS) {
        cg_error(fs, "too many local variables");
        return;
    }
    Proto *p = fs->p;
    if (p->nlocs == 0) {
        p->locs = (LocInfo *)ljx_mem_alloc(8 * sizeof(LocInfo));
        fs->cap_loc = 8;
    } else if (p->nlocs >= fs->cap_loc) {
        fs->cap_loc *= 2;
        p->locs = (LocInfo *)ljx_mem_realloc(p->locs,
            (size_t)fs->cap_loc * sizeof(LocInfo));
    }
    /* hidden control locals carry the conventional 5.1 debug name */
    const char *dbgname = name != NULL ? name : "(for state)";
    uint32_t dbglen = name != NULL ? len : (uint32_t)strlen("(for state)");
    String *s = ljx_str_new(fs->L, dbgname, dbglen);
    p->locs[p->nlocs].name = s;
    p->locs[p->nlocs].startpc = (uint32_t)p->nins;
    p->locs[p->nlocs].endpc = UINT32_MAX;
    p->nlocs++;
    fs->actvar[fs->nactvar].name = name;
    fs->actvar[fs->nactvar].len = len;
    fs->nactvar++;
    fs->freereg = (uint16_t)fs->nactvar;
    checkstack(fs, 0);
}

static void mark_captured(FuncState *fs, int r) {
    for (int i = fs->nbl - 1; i >= 0; i--) {
        if (fs->bl[i].nactvar <= r) {
            fs->bl[i].need_uclo = 1;
            return;
        }
    }
}

int cg_loop_need_uclo(FuncState *fs, int blidx) {
    /* the loop block itself owns body locals, so it is included */
    for (int i = fs->nbl - 1; i >= blidx; i--) {
        if (fs->bl[i].need_uclo) { return 1; }
    }
    return 0;
}

/* ---------- locals / upvalues ---------- */

int cg_searchvar(FuncState *fs, const char *name, uint32_t len, Exp *e) {
    for (int i = (int)fs->nactvar - 1; i >= 0; i--) {
        if (fs->actvar[i].len == len && memcmp(fs->actvar[i].name, name, len) == 0) {
            e->kind = EK_LOCAL;
            e->reg = i;
            e->t = e->f = -1;
            e->rkind = RK_REG;
            return 1;
        }
    }
    return 0;
}

static int uv_add(FuncState *fs, const char *name, uint32_t len,
                  uint8_t instack, uint8_t idx, int uvbound) {
    if (fs->p->nupvals >= MAXUPVAL) { cg_error(fs, "too many upvalues"); return -1; }
    /* dedup only against descriptors the capturing body could see: ones
     * added later belong to sibling literals and may bind another source */
    int limit = uvbound < (int)fs->p->nupvals ? uvbound : (int)fs->p->nupvals;
    for (int i = 0; i < limit; i++) {
        if (fs->upname[i].len == len && memcmp(fs->upname[i].name, name, len) == 0) {
            return i;
        }
    }
    Proto *p = fs->p;
    if (p->nupvals == 0) {
        p->upvals = (UpvalDesc *)ljx_mem_alloc(8 * sizeof(UpvalDesc));
        fs->cap_uv = 8;
    } else if (p->nupvals >= fs->cap_uv) {
        fs->cap_uv *= 2;
        p->upvals = (UpvalDesc *)ljx_mem_realloc(p->upvals,
            (size_t)fs->cap_uv * sizeof(UpvalDesc));
    }
    fs->upname[p->nupvals].name = name;
    fs->upname[p->nupvals].len = len;
    p->upvals[p->nupvals].instack = instack;
    p->upvals[p->nupvals].idx = idx;
    p->nupvals++;
    if (instack && fs->prev != NULL) {
        mark_captured(fs->prev, idx);
    }
    return (int)(p->nupvals - 1);
}

int cg_upval(FuncState *fs, const char *name, uint32_t len) {
    for (uint32_t i = 0; i < fs->p->nupvals; i++) {
        if (fs->upname[i].len == len && memcmp(fs->upname[i].name, name, len) == 0) {
            return (int)i;
        }
    }
    /* the enclosing chain, nearest definer first; visibility is bounded by
     * the snapshot taken when this body was queued, so locals declared
     * after the function literal do not resolve (Lua 5.1 scope timing) */
    FuncState *chain[MAXFS];
    int depth = fs->nenc;
    for (int d = 0; d < depth; d++) {
        chain[d] = (d == 0) ? fs->prev : chain[d - 1]->prev;
    }
    int found_depth = -1, found_reg = -1, found_uv = -1;
    for (int d = 0; d < depth; d++) {
        FuncState *f = chain[d];
        for (int i = (int)fs->encvis[d] - 1; i >= 0; i--) {
            if (f->actvar[i].len == len && memcmp(f->actvar[i].name, name, len) == 0) {
                found_depth = d;
                found_reg = i;
                break;
            }
        }
        if (found_depth >= 0) { break; }
        for (int i = 0; i < (int)fs->encuv[d]; i++) {
            if (f->upname[i].len == len && memcmp(f->upname[i].name, name, len) == 0) {
                found_depth = d;
                found_uv = i;
                break;
            }
        }
        if (found_depth >= 0) { break; }
    }
    if (found_depth < 0) { return -1; }
    /* the first descriptor (instack capture) belongs to the function one
     * level inside the definer; the innermost descriptor lands on fs */
    int cur_instack = found_reg >= 0 ? 1 : 0;
    int cur_idx = found_reg >= 0 ? found_reg : found_uv;
    for (int d = found_depth - 1; d >= -1; d--) {
        FuncState *recipient = (d >= 0) ? chain[d] : fs;
        int idx = uv_add(recipient, name, len, (uint8_t)cur_instack,
                         (uint8_t)cur_idx,
                         d >= 0 ? (int)fs->encuv[d]
                               : (int)recipient->p->nupvals);
        if (idx < 0) { return -1; }
        cur_instack = 0;
        cur_idx = idx;
    }
    return cur_idx;
}

/* ---------- expression discharge ---------- */

/* operand word for a deferred table key (EK_INDEXED) */
static uint32_t rk_key_word(const Exp *e) {
    if ((e->rkind == RK_KSTR || e->rkind == RK_KNUM) &&
        e->kidx <= (int)MAXARG_A) {
        return RK_K((uint32_t)e->kidx);
    }
    return (uint32_t)e->reg2;
}

/* right operand of a comparison to an RK word; literal primitives and
 * constants past the RK range load into a fresh register above the run */
static uint32_t comp_right(FuncState *fs, const Exp *e) {
    if (e->rkind == RK_REG) { return (uint32_t)e->reg2; }
    if ((e->rkind == RK_KNUM || e->rkind == RK_KSTR) &&
        e->rkidx <= (int)MAXARG_A) {
        return RK_K((uint32_t)e->rkidx);
    }
    int r = fs->freereg;
    cg_reservereg(fs, 1);
    if (cg_failed(fs)) { return 0; }
    if (e->rkind == RK_KNUM || e->rkind == RK_KSTR) {
        cg_loadk(fs, r, e->rkidx);
    } else if (e->rkind == RK_NIL) {
        cg_emit(fs, mk_ABC(OP_LOADNIL, (uint32_t)r, 0, 0));
    } else { /* RK_TRUE / RK_FALSE */
        cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)r,
                           e->rkind == RK_TRUE ? 1u : 0u, 0));
    }
    return (uint32_t)r;
}

/* emit a canonical comparison followed by a pending JMP; returns the jump pc
 * so the caller can patch the branch target */
static int comp_emit_jump(FuncState *fs, Exp *e, bool jump_when_true) {
    int tok = e->op;
    if (!jump_when_true) { /* branch on the complement instead */
        tok = (tok == TK_EQ) ? TK_NE : (tok == TK_NE) ? TK_EQ
            : (tok == '<') ? TK_GE : (tok == TK_GE) ? '<'
            : (tok == TK_LE) ? '>' : TK_LE;
    }
    uint32_t op, a;
    bool swap = false;
    switch (tok) {
    case TK_EQ: op = OP_EQ; a = 1; break;
    case TK_NE: op = OP_EQ; a = 0; break;
    case '<':   op = OP_LT; a = 1; break;
    case TK_LE: op = OP_LE; a = 1; break;
    case '>':   op = OP_LT; a = 1; swap = true; break;  /* B < A */
    default:    op = OP_LE; a = 1; swap = true; break;  /* B <= A */
    }
    uint32_t right = comp_right(fs, e);
    if (cg_failed(fs)) { return -1; }
    uint32_t left = (uint32_t)e->reg;
    cg_emit(fs, swap ? mk_ABC(op, a, right, left) : mk_ABC(op, a, left, right));
    int j = cg_jump(fs);
    /* both operand temps started at the level recorded in nres: release
     * them so list contexts (call args, returns, constructors) see the
     * result in the freed window slot */
    if (e->nres < fs->freereg) { fs->freereg = (uint16_t)e->nres; }
    return j;
}

/* comparison used as a value */
static void comp_emit_pair(FuncState *fs, Exp *e, int reg) {
    int j = comp_emit_jump(fs, e, true);
    if (j < 0) { return; }
    cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)reg, 0, 1)); /* false; skip */
    int pt = cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)reg, 1, 0));
    cg_patch(fs, j, pt);
}

static int discharge2reg(FuncState *fs, Exp *e, int reg) {
    switch (e->kind) {
    case EK_NIL: cg_emit(fs, mk_ABC(OP_LOADNIL, (uint32_t)reg, 0, 0)); break;
    case EK_TRUE: cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)reg, 1, 0)); break;
    case EK_FALSE: cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)reg, 0, 0)); break;
    case EK_NUM:
    case EK_STR: cg_loadk(fs, reg, e->kidx); break;
    case EK_LOCAL:
        if (e->reg != reg) { cg_emit(fs, mk_ABC(OP_MOVE, (uint32_t)reg, (uint32_t)e->reg, 0)); }
        break;
    case EK_UPVAL: cg_emit(fs, mk_ABC(OP_GETUPVAL, (uint32_t)reg, (uint32_t)e->reg, 0)); break;
    case EK_GLOBAL:
        if (e->kidx > (int)MAXARG_Bx) { cg_error(fs, "too many constants"); break; }
        cg_emit(fs, mk_ABx(OP_GETGLOBAL, (uint32_t)reg, (uint32_t)e->kidx));
        break;
    case EK_INDEXED: {
        uint32_t t = (uint32_t)e->reg;
        uint32_t key = rk_key_word(e);
        uint32_t dst = (uint32_t)reg;
        if (dst == t + 1 && e->rkind != RK_REG && e->op == 1) {
            /* discharging right above the dead-temp table register:
             * fold the read into the table register so chained reads
             * (a.b.c, f.g(...)) keep one live register and call
             * windows stay contiguous; never fold onto a live local */
            dst = t;
            fs->freereg = (uint16_t)(t + 1);
        }
        cg_emit(fs, mk_ABC(OP_GETTABLE, dst, t, key));
        return (int)dst;
    }
    case EK_CALL:
    case EK_VARG:
        if (e->reg != reg) { cg_emit(fs, mk_ABC(OP_MOVE, (uint32_t)reg, (uint32_t)e->reg, 0)); }
        break;
    case EK_CONC: {
        int a = e->reg;
        /* C is the operand COUNT read from R(B), not the end register */
        cg_emit(fs, mk_ABC(OP_CONCAT, (uint32_t)a, (uint32_t)a,
                           (uint32_t)e->nres));
        if (a != reg) { cg_emit(fs, mk_ABC(OP_MOVE, (uint32_t)reg, (uint32_t)a, 0)); }
        break;
    }
    case EK_COMP: comp_emit_pair(fs, e, reg); break;
    default: break; /* EK_JMP: no value part */
    }
    return reg;
}

/* resolve TESTSET-255 escapes and plain boolean jumps once the value is in reg */
static void patch_escapes(FuncState *fs, Exp *e, int reg) {
    if (e->t < 0 && e->f < 0) { return; }
    int jend = cg_jump(fs);
    int pf = cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)reg, 0, 1)); /* skip pt */
    int pt = cg_emit(fs, mk_ABC(OP_LOADBOOL, (uint32_t)reg, 1, 0));
    cg_patchtohere(fs, jend);
    int end = cg_pc(fs);
    for (int isf = 0; isf < 2; isf++) {
        int list = isf ? e->t : e->f;
        while (list >= 0) {
            int next = next_node(fs, list);
            if (list > 0) {
                uint32_t prev = fs->p->insns[list - 1];
                if (insn_op(prev) == OP_TESTSET && insn_a(prev) == 255) {
                    fs->p->insns[list - 1] =
                        (prev & ~(MAXARG_A << 18)) | ((uint32_t)reg << 18);
                    patch_one(fs, list, end);
                    list = next;
                    continue;
                }
            }
            patch_one(fs, list, isf ? pt : pf);
            list = next;
        }
    }
    e->t = e->f = -1;
}

void cg_discharge_reg(FuncState *fs, Exp *e, int reg) {
    int dst = reg;
    if (e->kind != EK_JMP) { dst = discharge2reg(fs, e, reg); }
    patch_escapes(fs, e, dst);
    e->kind = EK_LOCAL;
    e->reg = dst;
}

int cg_valreg(const Exp *e) {
    if (e->kind == EK_LOCAL || e->kind == EK_CALL || e->kind == EK_VARG) {
        return e->reg;
    }
    return -1;
}

/* an open result count is not a value: truncate to one result first */
static void adjust_multret1(FuncState *fs, Exp *e) {
    if ((e->kind == EK_CALL || e->kind == EK_VARG) && e->nres == MULTRET) {
        cg_adjust_call(fs, e, 1);
    }
}

void cg_discharge_anyreg(FuncState *fs, Exp *e) {
    if (cg_valreg(e) >= 0) {
        adjust_multret1(fs, e);
        return;
    }
    if (e->kind == EK_INDEXED) {
        cg_reservereg(fs, 1);
        if (cg_failed(fs)) { return; }
        int r = fs->freereg - 1;
        int dst = discharge2reg(fs, e, r);
        e->kind = EK_LOCAL;
        e->reg = dst; /* the fold may place the value lower than r */
        return;
    }
    cg_discharge_nextreg(fs, e);
}

void cg_discharge_nextreg(FuncState *fs, Exp *e) {
    adjust_multret1(fs, e);
    int r = cg_valreg(e);
    if (r >= 0 && r == fs->freereg - 1) {
        /* the value already occupies the next free register */
        e->kind = EK_LOCAL;
        e->reg = r;
        return;
    }
    cg_reservereg(fs, 1);
    if (cg_failed(fs)) { return; }
    cg_discharge_reg(fs, e, fs->freereg - 1);
}

/* strict form: the value lands in the given register even when it already
 * occupies a lower one (expression lists need contiguous results) */
void cg_discharge_atreg(FuncState *fs, Exp *e, int reg) {
    adjust_multret1(fs, e);
    if (cg_valreg(e) == reg) {
        /* calls, constructors and placed arith already sit there */
        e->kind = EK_LOCAL;
        e->reg = reg;
        return;
    }
    cg_reservereg(fs, 1);
    if (cg_failed(fs)) { return; }
    cg_discharge_reg(fs, e, reg);
}

/* ---------- boolean conditions ---------- */

int cg_goif(FuncState *fs, Exp *e, bool want) {
    /* a pending jump list means the expression is not a constant even when
     * its current value form is a literal (and/or merges) */
    if (e->t < 0 && e->f < 0) {
        if (e->kind == EK_NIL || e->kind == EK_FALSE) { return want ? 2 : 1; }
        if (e->kind == EK_TRUE) { return want ? 1 : 2; }
        if (e->kind == EK_NUM || e->kind == EK_STR) { return want ? 1 : 2; }
    }
    if (e->kind == EK_COMP) {
        int j = comp_emit_jump(fs, e, want);
        if (j < 0) { return 0; }
        e->kind = EK_JMP;
        /* a pending opposite-branch list from an enclosing and/or survives */
        if (want) {
            e->t = cg_concat(fs, e->t, j);
        } else {
            e->f = cg_concat(fs, e->f, j);
        }
        return 0;
    }
    /* value expression (possibly with pending escape lists) */
    if (e->kind == EK_INDEXED && e->t < 0 && e->f < 0) {
        cg_reservereg(fs, 1);
        if (cg_failed(fs)) { return 0; }
        int r = fs->freereg - 1;
        discharge2reg(fs, e, r);
        e->kind = EK_LOCAL;
        e->reg = r;
    } else if (cg_valreg(e) < 0) {
        cg_reservereg(fs, 1);
        if (cg_failed(fs)) { return 0; }
        int r = fs->freereg - 1;
        discharge2reg(fs, e, r);
        e->kind = EK_LOCAL;
        e->reg = r;
    } else {
        adjust_multret1(fs, e);
    }
    cg_emit(fs, mk_ABC(OP_TESTSET, 255, (uint32_t)e->reg, want ? 1u : 0u));
    int j = cg_jump(fs);
    /* a pending opposite-branch list from an enclosing and/or survives */
    if (want) {
        e->t = cg_concat(fs, e->t, j);
    } else {
        e->f = cg_concat(fs, e->f, j);
    }
    e->kind = EK_JMP;
    return 0;
}

/* patch a boolean jump list for a condition; TESTSET-255 placeholders become
 * TEST instructions on their source register */
void cg_patch_cond(FuncState *fs, int list, int target) {
    while (list >= 0) {
        int next = next_node(fs, list);
        if (list > 0) {
            /* a jump at pc 0 has no preceding test to rewrite */
            uint32_t prev = fs->p->insns[list - 1];
            if (insn_op(prev) == OP_TESTSET && insn_a(prev) == 255) {
                uint32_t b = insn_b(prev);
                uint32_t c = insn_c(prev);
                cg_fix(fs, list - 1, mk_ABC(OP_TEST, b, 0, c));
            }
        }
        patch_one(fs, list, target);
        list = next;
    }
}

/* ---------- table index ---------- */

void cg_index(FuncState *fs, Exp *v, Exp *k) {
    int t = cg_valreg(v);
    bool temp_table = false;
    if (t < 0) {
        cg_discharge_anyreg(fs, v);
        t = v->reg;
        /* the table register is a dead temp when it occupies the top of
         * the register window; a live local stays untouched by the fold
         * below (recorded through nres, unused by EK_INDEXED) */
        temp_table = (t >= 0 && (uint32_t)t + 1 == fs->freereg);
    }
    if (k->kind == EK_STR || k->kind == EK_NUM) {
        v->rkind = (k->kind == EK_STR) ? RK_KSTR : RK_KNUM;
        v->kidx = k->kidx;
        if (k->kidx > (int)MAXARG_A) {
            /* key constant outside the RK range: load it into a register */
            cg_reservereg(fs, 1);
            if (cg_failed(fs)) { return; }
            int r = fs->freereg - 1;
            cg_loadk(fs, r, k->kidx);
            v->rkind = RK_REG;
            v->reg2 = r;
        }
    } else {
        cg_discharge_anyreg(fs, k);
        v->rkind = RK_REG;
        v->reg2 = k->reg;
    }
    v->kind = EK_INDEXED;
    v->reg = t;
    v->op = temp_table ? 1 : 0; /* 1: table register is a dead temp */
    v->t = v->f = -1;
}

void cg_tset(FuncState *fs, Exp *e, int reg) {
    uint32_t t = (uint32_t)e->reg;
    uint32_t key = rk_key_word(e);
    cg_emit(fs, mk_ABC(OP_SETTABLE, t, key, (uint32_t)reg));
}

/* ---------- calls ---------- */

/* operand count encoding: B/C fields hold count + 1; 0 means open */
static uint32_t call_count(FuncState *fs, int n) {
    if (n > (int)MAXARG_B - 1) {
        cg_error(fs, "too many arguments or results");
        return 1;
    }
    return (uint32_t)(n + 1);
}

/* emit a call at window base w; margs selects the B == 0 form where the
 * argument list runs to top (previous multret result supplies the tail) */
int cg_call_emit(FuncState *fs, Exp *e, int w, int nargs, bool margs, int nres) {
    uint32_t b = margs ? 0u : call_count(fs, nargs);
    if (cg_failed(fs)) { return -1; }
    uint32_t c = (nres == MULTRET) ? 0u : call_count(fs, nres);
    if (cg_failed(fs)) { return -1; }
    if (w > (int)MAXARG_A) { cg_error(fs, "function or expression too complex"); return -1; }
    int pc = cg_emit(fs, mk_ABC(OP_CALL, (uint32_t)w, b, c));
    if (pc < 0) { return -1; }
    e->kind = EK_CALL;
    e->reg = w;
    e->nres = nres;
    e->op = pc;
    e->rkidx = nargs; /* arg count for window patching */
    e->t = e->f = -1;
    fs->freereg = (uint16_t)(w + (nres == MULTRET ? 1 : nres));
    return pc;
}

void cg_adjust_call(FuncState *fs, Exp *e, int nres) {
    if (e->kind == EK_CALL && e->nres != nres) {
        uint32_t old = fs->p->insns[e->op];
        uint32_t c = (nres == MULTRET) ? 0u : call_count(fs, nres);
        if (cg_failed(fs)) { return; }
        cg_fix(fs, e->op, (old & ~(MAXARG_C << 9)) | (c << 9));
        e->nres = nres;
        fs->freereg = (uint16_t)(e->reg + (nres == MULTRET ? 1 : nres));
        return;
    }
    if (e->kind == EK_VARG && e->nres != nres) {
        uint32_t old = fs->p->insns[e->op];
        uint32_t b = (nres == MULTRET) ? 0u : call_count(fs, nres);
        if (cg_failed(fs)) { return; }
        cg_fix(fs, e->op, (old & ~MAXARG_B) | b);
        e->nres = nres;
        fs->freereg = (uint16_t)(e->reg + (nres == MULTRET ? 1 : nres));
    }
}

/* ---------- operators ---------- */

/* destination register for an arith result: reuse e1's register when it holds
 * an expression temporary above the active locals, else allocate fresh */
static int arith_dst(FuncState *fs, Exp *e1) {
    if (e1->kind == EK_LOCAL && e1->reg >= fs->nactvar &&
        e1->reg == fs->freereg - 1) {
        return e1->reg;
    }
    cg_reservereg(fs, 1);
    if (cg_failed(fs)) { return -1; }
    return fs->freereg - 1;
}

static double fold_mod(double a, double b) {
    /* Lua 5.1: a % b == a - floor(a/b) * b (no signed-zero surprise) */
    return a - floor(a / b) * b;
}

void cg_binop(FuncState *fs, Exp *e1, Exp *e2, int token) {
    if (token == TK_CONCAT) {
        if (e1->kind == EK_CONC) {
            /* every appended operand must land directly after the run; a
             * call result may already sit there and is kept in place */
            int runtop = e1->reg + e1->nres;
            cg_discharge_atreg(fs, e2, runtop);
            if (cg_failed(fs)) { return; }
            if (e2->reg != runtop) {
                cg_error(fs, "internal concat register mismatch");
                return;
            }
            e1->nres++;
            return;
        }
        cg_discharge_nextreg(fs, e1);
        cg_discharge_nextreg(fs, e2);
        e1->kind = EK_CONC;
        e1->nres = 2;
        e1->t = e1->f = -1;
        return;
    }
    /* comparisons */
    if (token == TK_EQ || token == TK_NE || token == '<' || token == TK_LE ||
        token == '>' || token == TK_GE) {
        if (e1->kind == EK_NUM && e2->kind == EK_NUM) {
            double a, b;
            memcpy(&a, &fs->p->consts[e1->kidx], sizeof a);
            memcpy(&b, &fs->p->consts[e2->kidx], sizeof b);
            bool r = (token == TK_EQ) ? a == b
                 : (token == TK_NE) ? a != b
                 : (token == '<') ? a < b
                 : (token == TK_LE) ? a <= b
                 : (token == '>') ? a > b : a >= b;
            e1->kind = r ? EK_TRUE : EK_FALSE;
            return;
        }
        if ((token == TK_EQ || token == TK_NE)) {
            /* different immutable types are never equal */
            int k1 = e1->kind, k2 = e2->kind;
            bool c1 = (k1 == EK_NIL || k1 == EK_TRUE || k1 == EK_FALSE ||
                       k1 == EK_NUM || k1 == EK_STR);
            bool c2 = (k2 == EK_NIL || k2 == EK_TRUE || k2 == EK_FALSE ||
                       k2 == EK_NUM || k2 == EK_STR);
            if (c1 && c2 && k1 != k2 && !(k1 == EK_NUM && k2 == EK_NUM)) {
                bool r = (token == TK_NE);
                e1->kind = r ? EK_TRUE : EK_FALSE;
                return;
            }
        }
        /* left operand into a register; nres records the register level the
         * operand temps start at so comp_emit_jump can release them */
        e1->nres = fs->freereg;
        if (e1->kind != EK_LOCAL && e1->kind != EK_CALL) {
            cg_discharge_anyreg(fs, e1);
        }
        e1->reg = cg_valreg(e1);
        e1->op = token;
        if (e2->kind == EK_NUM) {
            e1->rkind = RK_KNUM;
            e1->rkidx = e2->kidx;
        } else if (e2->kind == EK_STR) {
            e1->rkind = RK_KSTR;
            e1->rkidx = e2->kidx;
        } else if (e2->kind == EK_NIL || e2->kind == EK_TRUE ||
                   e2->kind == EK_FALSE) {
            e1->rkind = e2->kind == EK_NIL ? RK_NIL
                       : (e2->kind == EK_FALSE ? RK_FALSE : RK_TRUE);
            e1->rkidx = 0;
        } else {
            cg_discharge_anyreg(fs, e2);
            e1->rkind = RK_REG;
            e1->reg2 = cg_valreg(e2);
        }
        e1->kind = EK_COMP;
        e1->t = e1->f = -1;
        return;
    }
    /* arithmetic */
    if (e1->kind == EK_NUM && e2->kind == EK_NUM) {
        double a, b;
        memcpy(&a, &fs->p->consts[e1->kidx], sizeof a);
        memcpy(&b, &fs->p->consts[e2->kidx], sizeof b);
        double r = 0;
        switch (token) {
        case '+': r = a + b; break;
        case '-': r = a - b; break;
        case '*': r = a * b; break;
        case '/': r = a / b; break;
        case '%': r = fold_mod(a, b); break;
        default: r = pow(a, b); break;
        }
        int k = cg_knum(fs, r);
        e1->kind = EK_NUM;
        e1->kidx = k;
        return;
    }
    static const uint32_t ops[] = { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_POW };
    int iop = token == '+' ? 0 : token == '-' ? 1 : token == '*' ? 2
            : token == '/' ? 3 : token == '%' ? 4 : 5;
    if (e2->kind == EK_NUM && e2->kidx <= (int)MAXARG_A) {
        if (e1->kind != EK_LOCAL && e1->kind != EK_CALL) { cg_discharge_anyreg(fs, e1); }
        int s = cg_valreg(e1);
        int d = arith_dst(fs, e1);
        if (cg_failed(fs)) { return; }
        cg_emit(fs, mk_ABC(ops[iop], (uint32_t)d, (uint32_t)s,
                           RK_K((uint32_t)e2->kidx)));
        e1->kind = EK_LOCAL;
        e1->reg = d;
        return;
    }
    if (e1->kind == EK_NUM && e1->kidx <= (int)MAXARG_A) {
        if (e2->kind != EK_LOCAL && e2->kind != EK_CALL) { cg_discharge_anyreg(fs, e2); }
        int s = cg_valreg(e2);
        int d = arith_dst(fs, e2);
        if (cg_failed(fs)) { return; }
        cg_emit(fs, mk_ABC(ops[iop], (uint32_t)d, RK_K((uint32_t)e1->kidx),
                           (uint32_t)s));
        e1->kind = EK_LOCAL;
        e1->reg = d;
        return;
    }
    {
        if (e1->kind != EK_LOCAL && e1->kind != EK_CALL) { cg_discharge_anyreg(fs, e1); }
        int d = arith_dst(fs, e1);
        if (cg_failed(fs)) { return; }
        int s1 = cg_valreg(e1);
        bool e2_temp = (e2->kind != EK_LOCAL && e2->kind != EK_CALL);
        if (e2_temp) { cg_discharge_anyreg(fs, e2); }
        int s2 = cg_valreg(e2);
        if (cg_failed(fs)) { return; }
        cg_emit(fs, mk_ABC(ops[iop], (uint32_t)d, (uint32_t)s1, (uint32_t)s2));
        if (e2_temp) {
            fs->freereg = (uint16_t)e2->reg;
        }
        e1->kind = EK_LOCAL;
        e1->reg = d;
    }
}

void cg_unop(FuncState *fs, Exp *e, int token) {
    if (token == TK_NOT) {
        if (e->kind == EK_NIL || e->kind == EK_FALSE) { e->kind = EK_TRUE; return; }
        if (e->kind == EK_TRUE) { e->kind = EK_FALSE; return; }
        if (e->kind == EK_NUM || e->kind == EK_STR) { e->kind = EK_FALSE; return; }
        if (e->kind == EK_COMP) {
            e->op = (e->op == TK_EQ) ? TK_NE : (e->op == TK_NE) ? TK_EQ
                 : (e->op == '<') ? TK_GE : (e->op == TK_LE) ? '>'
                 : (e->op == '>') ? TK_LE : '<';
            return;
        }
        if (e->t >= 0 || e->f >= 0) {
            /* resolve escape lists to a boolean, then NOT in a register */
            cg_discharge_nextreg(fs, e);
        }
        cg_discharge_anyreg(fs, e);
        int s = cg_valreg(e);
        cg_reservereg(fs, 1);
        if (cg_failed(fs)) { return; }
        int d = fs->freereg - 1;
        cg_emit(fs, mk_ABC(OP_NOT, (uint32_t)d, (uint32_t)s, 0));
        e->kind = EK_LOCAL;
        e->reg = d;
        return;
    }
    if (token == '-' && e->kind == EK_NUM) {
        double a;
        memcpy(&a, &fs->p->consts[e->kidx], sizeof a);
        e->kidx = cg_knum(fs, -a);
        return;
    }
    if (token == '#') {
        /* constant lengths of string literals fold at compile time */
        if (e->kind == EK_STR) {
            const String *s = (const String *)unbox_ptr(fs->p->consts[e->kidx]);
            e->kind = EK_NUM;
            e->kidx = cg_knum(fs, (double)s->len);
            return;
        }
    }
    cg_discharge_anyreg(fs, e);
    int s = cg_valreg(e);
    if (e->kind == EK_LOCAL && e->reg == fs->freereg - 1) {
        cg_emit(fs, mk_ABC(OP_UNM, (uint32_t)e->reg, (uint32_t)e->reg, 0));
        return;
    }
    cg_reservereg(fs, 1);
    if (cg_failed(fs)) { return; }
    int d = fs->freereg - 1;
    cg_emit(fs, mk_ABC(token == '-' ? OP_UNM : OP_LEN, (uint32_t)d, (uint32_t)s, 0));
    e->kind = EK_LOCAL;
    e->reg = d;
}

/* ---------- proto finalize ---------- */

void cg_init(FuncState *fs, FuncState *prev, Lexer *lx, lua_State *L) {
    memset(fs, 0, sizeof *fs);
    fs->p = (Proto *)ljx_mem_alloc(sizeof(Proto));
    fs->prev = prev;
    fs->lx = lx;
    fs->L = L;
    fs->nbl = 0;
}

void cg_finish(FuncState *fs) {
    bool last_is_ret = fs->p->nins > 0 &&
        (insn_op(cg_last(fs)) == OP_RETURN || insn_op(cg_last(fs)) == OP_TAILCALL);
    if (!last_is_ret) {
        cg_emit(fs, mk_ABC(OP_RETURN, 0, 1, 0));
    }
    /* a function with no registers still needs one frame slot for the
     * implicit final RETURN (verifier: framesize >= 1) */
    if (fs->p->framesize < (uint32_t)(fs->p->nparams ? fs->p->nparams : 1)) {
        fs->p->framesize = (uint16_t)(fs->p->nparams ? fs->p->nparams : 1);
    }
    /* locals still live at the function end close here */
    for (uint32_t i = 0; i < fs->p->nlocs; i++) {
        if (fs->p->locs[i].endpc == UINT32_MAX) {
            fs->p->locs[i].endpc = fs->p->nins;
        }
    }
    /* the dedup table is compiler scratch: its contents live in the pool */
    if (fs->ckey != NULL) {
        ljx_mem_free(fs->ckey, (size_t)fs->ccap * sizeof(uint64_t));
        ljx_mem_free(fs->cval, (size_t)fs->ccap * sizeof(int));
        fs->ckey = NULL;
        fs->cval = NULL;
        fs->ccap = 0;
        fs->cused = 0;
    }
}
