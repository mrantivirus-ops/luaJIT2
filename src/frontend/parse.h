#ifndef LJX_PARSE_H
#define LJX_PARSE_H

#include "lex.h"

/* expression kinds */
enum {
    EK_VOID = 0, EK_NIL, EK_TRUE, EK_FALSE, EK_NUM, EK_STR,
    EK_LOCAL, EK_UPVAL, EK_GLOBAL, EK_INDEXED, EK_CALL, EK_CONC,
    EK_COMP, EK_JMP, EK_VARG
};

/* E_COMP right-operand form; RK_NIL/RK_TRUE/RK_FALSE are literal
 * primitives that load into a register at emission time */
enum { RK_REG = 0, RK_KNUM, RK_KSTR, RK_NIL, RK_TRUE, RK_FALSE };

/* Exp.nres marker for an open result count; encoded as 0 in instructions */
#define MULTRET (-1)

typedef struct Exp {
    int kind;
    int kidx;    /* const index (NUM/STR/GLOBAL name; INDEXED string key) */
    int reg;     /* LOCAL reg; CALL window base; INDEXED table; COMP left; UPVAL index */
    int reg2;    /* INDEXED key reg; COMP right reg */
    int t, f;    /* true/false jump list heads (-1 none) */
    int op;      /* comparison op token; CALL: insn pc */
    int rkind;   /* INDEXED key form or COMP right form */
    int rkidx;   /* COMP right const index */
    int nres;    /* CALL: result count or MULTRET; CONC: operand count */
} Exp;

typedef struct BlockCnt {
    int prev;
    uint16_t nactvar;   /* active locals at block entry */
    int breaklist;      /* -1 none */
    int isloop;
    int need_uclo;      /* a local declared in this block is captured */
} BlockCnt;

#define MAXVARS 200
#define MAXFS 200   /* maximum function nesting depth, not the total count */

typedef struct FuncState {
    Proto *p;   /* plain memory, owned by the closure that wraps it */
    struct FuncState *prev;
    Lexer *lx;
    lua_State *L;           /* for string interning at compile time */
    uint16_t nactvar;
    uint16_t freereg;
    uint32_t cline;         /* source line recorded with emitted code */
    int nbl;
    BlockCnt bl[MAXVARS];
    struct LocalVar {
        const char *name;
        uint32_t len;
    } actvar[MAXVARS];
    struct UVName {
        const char *name;
        uint32_t len;
    } upname[MAXUPVAL];
    /* const-pool dedup table (open addressing) */
    uint64_t *ckey;
    int *cval;
    uint32_t ccap, cused;
    /* compiler-only growth capacities for the proto arrays */
    uint32_t cap_ins, cap_k, cap_pr, cap_uv, cap_loc;
    /* per-depth visibility snapshots taken when this body was queued: the
     * enclosing locals and upvalues a name lookup may resolve against, in
     * definer order (fs->prev first).  A body compiles after later siblings
     * of its literal may have extended the enclosing frames; the snapshot
     * preserves Lua 5.1 resolve-at-literal-position scope timing */
    uint16_t encvis[MAXFS];
    uint16_t encuv[MAXFS];
    int nenc;
} FuncState;

/* emit / fixups */
void cg_init(FuncState *fs, FuncState *prev, Lexer *lx, lua_State *L);
int cg_emit(FuncState *fs, uint32_t insn);
uint32_t cg_last(FuncState *fs);
void cg_fix(FuncState *fs, int pc, uint32_t insn);
void cg_fix_sbx(FuncState *fs, int pc, uint32_t insn, int32_t off);
int cg_pc(FuncState *fs);
int cg_jump(FuncState *fs);
void cg_patch(FuncState *fs, int list, int target);
int cg_concat(FuncState *fs, int l1, int l2);
void cg_patchtohere(FuncState *fs, int list);
int cg_knum(FuncState *fs, double d);
int cg_kstr_box(FuncState *fs, uint64_t box);
void cg_loadk(FuncState *fs, int reg, int kidx);
void cg_reservereg(FuncState *fs, int n);
void cg_freereg(FuncState *fs, int n);
void cg_nil(FuncState *fs, int from, int n);
void cg_error(FuncState *fs, const char *msg);
bool cg_failed(FuncState *fs);

/* scope */
void cg_block_enter(FuncState *fs, int isloop);
void cg_block_leave(FuncState *fs);
void cg_new_local(FuncState *fs, const char *name, uint32_t len); /* reg = nactvar */
int cg_searchvar(FuncState *fs, const char *name, uint32_t len, Exp *e);
int cg_upval(FuncState *fs, const char *name, uint32_t len); /* -1: not found */
int cg_loop_need_uclo(FuncState *fs, int blidx); /* any block above blidx captures */

/* expressions */
int cg_valreg(const Exp *e); /* register holding the value (LOCAL/CALL) */
void cg_discharge_reg(FuncState *fs, Exp *e, int reg);
void cg_discharge_anyreg(FuncState *fs, Exp *e);
void cg_discharge_nextreg(FuncState *fs, Exp *e);
void cg_discharge_atreg(FuncState *fs, Exp *e, int reg);
void cg_index(FuncState *fs, Exp *v, Exp *k);
void cg_tset(FuncState *fs, Exp *e, int reg);
int cg_call_emit(FuncState *fs, Exp *e, int w, int nargs, bool margs, int nres);
void cg_adjust_call(FuncState *fs, Exp *e, int nres);
int cg_goif(FuncState *fs, Exp *e, bool want);   /* 0 dynamic, 1 always == want, 2 always != want */
void cg_patch_cond(FuncState *fs, int list, int target); /* rewrites TESTSET placeholders */
void cg_binop(FuncState *fs, Exp *e1, Exp *e2, int token);
void cg_unop(FuncState *fs, Exp *e, int token);
void cg_finish(FuncState *fs); /* implicit return */

#endif

