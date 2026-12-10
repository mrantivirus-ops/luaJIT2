/* ljx internal shared types and bytecode encoding (LJX-ARCH-001) */
#ifndef LJX_H
#define LJX_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

/*
 * NaN-boxed value: non-numbers carry a tag in bits 63..48; all tags are
 * quiet-NaN prefixes (mantissa MSB set), so an FP move of a tagged word can
 * never raise invalid.  Numbers use any pattern whose high dword, after xor
 * with 0x80000000, stays below 0xFFF80000: that includes every finite double,
 * the infinities, and signaling-NaN-pattern doubles, which are preserved
 * bitwise.  Positive-qNaN-pattern doubles (0x7FF8..0x7FFF prefixes) collide
 * with the tag range and are canonicalized via val_canon(); hardware SSE NaN
 * results are the negative canonical 0xFFF8000000000000, which is a number.
 */
#define LJX_TAG_NIL   0x7ff8u
#define LJX_TAG_FALSE 0x7ff9u
#define LJX_TAG_TRUE  0x7ffau
#define LJX_TAG_STR   0x7ffbu
#define LJX_TAG_TAB   0x7ffcu
#define LJX_TAG_CLO   0x7ffdu
#define LJX_TAG_CFUN  0x7ffe
#define LJX_TAG_LUD   0x7fffu

#define LJX_NIL   ((uint64_t)LJX_TAG_NIL << 48)
#define LJX_FALSE ((uint64_t)LJX_TAG_FALSE << 48)
#define LJX_TRUE  ((uint64_t)LJX_TAG_TRUE << 48)
#define LJX_NANCANON 0xfff8000000000000ULL

typedef uint64_t Value;

static inline uint32_t val_tag(Value v) { return (uint32_t)(v >> 48); }
static inline bool val_isnum(Value v) {
    return ((uint32_t)(v >> 32) ^ 0x80000000u) < 0xFFF80000u;
}
static inline Value val_canon(Value v) {
    /* map any NaN-pattern that collides with the tag range to canonical -nan */
    uint32_t u = (uint32_t)(v >> 32) ^ 0x80000000u;
    if (u >= 0xFFF80000u) { return LJX_NANCANON; }
    return v;
}
static inline Value box_ptr(uint32_t tag16, const void *p) {
    return ((uint64_t)tag16 << 48) | (uint64_t)(uintptr_t)p;
}
static inline void *unbox_ptr(Value v) {
    return (void *)(uintptr_t)(v & 0x0000ffffffffffffULL);
}
static inline bool val_isfalse(Value v) { return v == LJX_NIL || v == LJX_FALSE; }
static inline double val_num(Value v) {
    double d;
    memcpy(&d, &v, sizeof d);
    return d;
}
static inline Value box_num(double d) {
    Value v;
    memcpy(&v, &d, sizeof v);
    return val_canon(v);
}

/* GC object types */
enum {
    GO_STR = 1, GO_TAB, GO_CLO, GO_UVAL, GO_CFUN, GO_LUD
};

/* every GC object starts with this header; size is the allocation byte count
 * used by the sweeper; gnext chains all objects for sweeping */
typedef struct GCobj {
    uint32_t type;
    uint32_t flags;
    struct GCobj *gnext;
    uint32_t size;
    uint32_t pad_;
} GCobj;

typedef struct String {
    GCobj g;
    uint32_t hash;
    uint32_t len;
    char *data;         /* len bytes, NUL-terminated for C interop */
} String;

typedef struct Table {
    GCobj g;
    uint64_t epoch;      /* bumped on any storage (re)allocation; used by ICs */
    uint32_t asize;      /* array part slots */
    uint32_t hmask;      /* hash part size - 1 (power of two) */
    uint32_t used;       /* live entries in hash part */
    uint32_t pad_;
    Value *array;        /* asize slots or NULL */
    uint8_t *ctrl;       /* hmask+1 control bytes */
    Value *hkeys;        /* hmask+1 hash keys (separated from values) */
    Value *hvals;        /* hmask+1 hash values */
    struct Table *meta;  /* metatable or NULL (cold) */
} Table;

typedef struct Upval {
    GCobj g;
    uint32_t slot;   /* stack index while open, LJX_UV_CLOSED when closed */
    Value val;       /* value when closed */
    struct Upval *nextopen; /* open-upvalue chain; deliberately NOT g.gnext,
                             * which the all-object sweep chain owns */
} Upval;

#define LJX_UV_CLOSED UINT32_MAX

typedef struct Proto Proto;
typedef struct Closure Closure;

typedef struct UpvalDesc {
    uint8_t instack; /* 1: capture register idx of enclosing frame */
    uint8_t idx;
} UpvalDesc;

/* debug info: a local's live range, for tracebacks and debug APIs */
typedef struct LocInfo {
    String *name;     /* interned; owned by the intern table */
    uint32_t startpc;
    uint32_t endpc;
} LocInfo;

struct Proto {
    GCobj g;
    uint32_t *insns;
    uint32_t *lines;    /* per-instruction source line, nins entries */
    uint32_t nins;
    Value *consts;      /* boxed; numbers and interned strings */
    uint32_t nconst;
    Proto **protos;     /* child protos referenced by OP_CLOSURE */
    uint32_t nprotos;
    UpvalDesc *upvals;
    uint32_t nupvals;
    uint16_t framesize;
    uint8_t nparams;
    uint8_t flags;      /* PF_VARARG */
    String *dbgname;    /* function name when named, or NULL (anonymous) */
    LocInfo *locs;      /* debug local ranges, nlocs entries */
    uint32_t nlocs;
};

#define PF_VARARG 1u

struct Closure {
    GCobj g;
    Proto *p;
    Upval **upvals;    /* separate allocation, nupvals entries */
    uint32_t nupvals;
};

typedef struct lua_State lua_State;

/* C function call view: the interpreter fills one of these and hands it to
 * the CFunc entry; results are written back into the same window (LJX
 * 14.2).  nres reports how many window slots hold results. */
typedef struct CArgs {
    lua_State *L;
    Value *v;      /* base of the argument window */
    uint32_t n;    /* argument count */
    uint32_t want; /* result slots the caller expects (0: discard) */
    uint32_t nres; /* results written by the callee */
} CArgs;

typedef struct CFunc {
    GCobj g;
    int (*fn)(CArgs *a);
    const char *name;
} CFunc;

struct lua_State {
    Value *stack;
    uint32_t stacksize;   /* in slots */
    uint32_t top;         /* first free slot index */
    uint32_t base;        /* current frame register base index (for C helpers) */
    Table *gtab;
    Value errval;
    Upval *openupval;     /* open upvalues, ordered by stack index descending */
    void *strtab;         /* string intern table; owned by runtime/strtab.c */
    /* GC state */
    GCobj *all;           /* chain of all live GC objects */
    uint64_t bytes;       /* live payload bytes */
    uint64_t threshold;
    /* protected-call state: when a runtime error is raised inside pcall,
     * the unwound top and the error value are recorded here so the pcall
     * trampoline can re-enter the interpreter at the caller's level */
    int inpcall;          /* nesting depth of active pcalls */
    uint32_t savedtop;    /* L->top before the protected call window */
};

/*
 * Bytecode instruction word (32 bits):
 *
 *   31      26 25    18 17     9 8      0
 *  +----------+--------+-------+--------+
 *  | opcode(6)|  A (8) | C (9) | B (9) |   iABC
 *  +----------+--------+---------------+
 *  | opcode(6)|  A (8) |     Bx (18)   |   iABx / iAsBx
 *  +----------+--------+---------------+
 *  | opcode(6)|          Ax (26)       |   iAx (EXTRAARG payload)
 *  +----------+------------------------+
 *
 * RK operand: 1 selector bit (bit 8 of the field) + 8-bit constant index;
 * indices above the RK range load through a register instead.  B and C are
 * register numbers or RK operands depending on the opcode.  Valid register
 * numbers are 0..249.
 */
#define LJX_OP_BITS   6
#define LJX_A_BITS    8
#define LJX_B_BITS    9
#define LJX_Bx_BITS   18

#define MAXARG_B   0x1ffu    /* 511 */
#define MAXARG_C   0x1ffu
#define MAXARG_Bx  0x3ffffu /* 262143 */
#define OFFSET_sBx 0x1ffffu /* (MAXARG_Bx >> 1) == 131071 */
#define MAXARG_sBx  ((int32_t)OFFSET_sBx)
#define MAXARG_Ax   0x3ffffffu
#define MAXREGS     250      /* valid register numbers 0..249 */
#define MAXUPVAL    255
#define MAXARG_A    0xffu

/* RK selector: bit 8 set means constant index in the low 8 bits */
#define RK_K(x)  ((uint32_t)(x) | 0x100u)
#define ISK(x)   (((uint32_t)(x) & 0x100u) != 0u)
#define RK_INDEX(x) ((uint32_t)(x) & 0xffu)

static inline uint32_t mk_ABC(uint32_t op, uint32_t a, uint32_t b, uint32_t c) {
    return (op << 26) | (a << 18) | ((c & MAXARG_C) << 9) | (b & MAXARG_B);
}
static inline uint32_t mk_ABx(uint32_t op, uint32_t a, uint32_t bx) {
    return (op << 26) | (a << 18) | (bx & MAXARG_Bx);
}
static inline uint32_t mk_AsBx(uint32_t op, uint32_t a, int32_t sbx) {
    return mk_ABx(op, a, (uint32_t)(sbx + (int32_t)OFFSET_sBx));
}
static inline uint32_t mk_Ax(uint32_t op, uint32_t ax) {
    return (op << 26) | (ax & MAXARG_Ax);
}

static inline uint32_t insn_op(uint32_t i)  { return i >> 26; }
static inline uint32_t insn_a(uint32_t i)   { return (i >> 18) & MAXARG_A; }
static inline uint32_t insn_b(uint32_t i)   { return i & MAXARG_B; }
static inline uint32_t insn_c(uint32_t i)   { return (i >> 9) & MAXARG_C; }
static inline uint32_t insn_bx(uint32_t i)  { return i & MAXARG_Bx; }
static inline int32_t insn_sbx(uint32_t i)  {
    return (int32_t)(i & MAXARG_Bx) - (int32_t)OFFSET_sBx;
}
static inline uint32_t insn_ax(uint32_t i)  { return i & MAXARG_Ax; }

/* opcodes; per-op operand conventions in comments */
enum {
    /* move / load */
    OP_MOVE,     /* A B   R(A) := R(B) */
    OP_LOADK,    /* A Bx  R(A) := K(Bx) */
    OP_LOADKX,   /* A     R(A) := K(next EXTRAARG Ax) */
    OP_LOADNIL,  /* A B   R(A)..R(A+B) := nil */
    OP_LOADBOOL, /* A B C R(A) := Bool(B); if (C) pc++ */
    /* arithmetic; B and C are RK unless noted */
    OP_ADD,      /* A B C R(A) := RK(B) +  RK(C) */
    OP_SUB,      /* A B C R(A) := RK(B) -  RK(C) */
    OP_MUL,      /* A B C R(A) := RK(B) *  RK(C) */
    OP_DIV,      /* A B C R(A) := RK(B) /  RK(C) */
    OP_MOD,      /* A B C R(A) := RK(B) %  RK(C) */
    OP_POW,      /* A B C R(A) := RK(B) ^  RK(C) */
    OP_UNM,      /* A B   R(A) := -R(B) */
    /* logic / compare */
    OP_NOT,      /* A B   R(A) := not R(B) */
    OP_EQ,       /* A B C if ((RK(B) == RK(C)) != A) pc++ */
    OP_LT,       /* A B C if ((RK(B) <  RK(C)) != A) pc++ */
    OP_LE,       /* A B C if ((RK(B) <= RK(C)) != A) pc++ */
    OP_TEST,     /* A C   if !(R(A) <=> C) pc++ */
    OP_TESTSET,  /* A B C if (R(B) <=> C) then R(A) := R(B) else pc++ */
    /* control flow */
    OP_JMP,      /* A sBx pc += sBx */
    OP_FORPREP,  /* A sBx R(A) -= R(A+2); pc += sBx (to FORLOOP) */
    OP_FORLOOP,  /* A sBx R(A) += R(A+2); if in range { R(A+3) := R(A);
                  *         pc += sBx (to body) } */
    OP_TFORCALL, /* A C   R(A+3)..R(A+2+C) := R(A)(R(A+1), R(A+2)) */
    OP_TFORLOOP, /* A sBx if R(A+3) == nil { pc += sBx (to exit) } else
                  *         { R(A+2) := R(A+3); fall through to body } */
    /* tables */
    OP_NEWTABLE, /* A B C R(A) := {} with B array / C hash size hints */
    OP_GETTABLE, /* A B C R(A) := R(B)[RK(C)] */
    OP_SETTABLE, /* A B C R(A)[RK(B)] := RK(C) */
    OP_SELF,     /* A B C R(A+1) := R(B); R(A) := R(B)[RK(C)] */
    OP_SETLIST,  /* A B C R(A)[C*LJX_FPF+1 .. C*LJX_FPF+B] := R(A+1..A+B);
                  *         B == 0: items run to top (previous multret) */
    /* globals / upvalues */
    OP_GETGLOBAL, /* A Bx R(A) := Gbl[K(Bx)] */
    OP_SETGLOBAL, /* A Bx Gbl[K(Bx)] := R(A) */
    OP_GETUPVAL,  /* A B  R(A) := Uv(B) */
    OP_SETUPVAL,  /* A B  Uv(B) := R(A) */
    /* calls / returns; call results are written from R(A) (callee slot
     * is overwritten by the first result) */
    OP_CALL,      /* A B C R(A..A+C-2) := R(A)(R(A+1..A+B-1));
                   *      B == 0: args run to top; C == 0: multret to top */
    OP_TAILCALL,  /* A B   return R(A)(R(A+1..A+B-1)); B == 0: args to top */
    OP_RETURN,    /* A B   return R(A..A+B-2); B == 0: results to top */
    OP_VARARG,    /* A B   R(A..A+B-2) := ...; B == 0: multret to top */
    /* closures */
    OP_CLOSURE,   /* A Bx R(A) := closure(Pr(Bx)) */
    OP_CLOSE,     /* A     close upvalues >= R(A) */
    /* strings */
    OP_CONCAT,    /* A B C R(A) := R(B) .. ... .. R(B+C-1) (C operands from R(B)) */
    OP_LEN,       /* A B   R(A) := #R(B) */
    /* extension */
    OP_EXTRAARG,  /* Ax    payload word for LOADKX */
    OP__COUNT
};

/* fields per constructor flush; also the SETLIST page size */
#define LJX_FPF 50

/* ---- memory subsystem (memory/mem.c) ---- */
void *ljx_mem_alloc(size_t n);            /* zeroed */
void *ljx_mem_realloc(void *p, size_t n); /* contents preserved, tail unset */
/* deallocation accepts a const view: the qualifier describes the caller's
 * access path, not the allocation; ending a lifetime is allocation policy,
 * which this interface owns (HPCS 18.4) */
void ljx_mem_free(const void *p, size_t n);

/* ---- string interning (runtime/strtab.c) ---- */
String *ljx_str_new(lua_State *L, const char *p, uint32_t len);

/* ---- runtime objects (runtime/gc.c) ---- */
/* mark-and-sweep collection; roots: globals, whole value stack, open
 * upvalues, error value.  Called at allocation sites owned by the runtime
 * (LJX-ARCH-001 13.1). */
void ljx_gc_collect(lua_State *L);
/* open (stack-indexed) upvalue for slot; closes to a value cell */
Upval *ljx_upval_open(lua_State *L, uint32_t slot);
/* close every open upvalue at or above stack slot */
void ljx_upval_close(lua_State *L, uint32_t slot);
/* hybrid array/hash table (LJX-ARCH-001 12.1-12.3); size hints are
 * rounded to powers of two */
Table *ljx_tab_new(lua_State *L, uint32_t asize_hint, uint32_t hsize_hint);
Value ljx_tab_get(lua_State *L, const Table *t, Value key);
void ljx_tab_set(lua_State *L, Table *t, Value key, Value v);
uint32_t ljx_tab_len(const Table *t);
/* closure over a verified proto; upvalues are bound by the caller */
Closure *ljx_closure_new(lua_State *L, const Proto *p);
Value ljx_global_get(lua_State *L, const String *name);
void ljx_global_set(lua_State *L, const String *name, Value v);

/* ---- base library (runtime/lib.c) ---- */
/* installs print/write/clock/tonumber/tostring/type, math.*, string.format,
 * os.clock, os.time into the globals table */
void ljx_lib_init(lua_State *L);

/* ---- bytecode verification (bytecode/verify.c) ---- */
/* returns 1 when every operand, branch target, and child proto in p (and
 * all descendants) satisfies the encoding contract; on failure writes the
 * first defect to err (bounded by errsz) and returns 0 (LJX-ARCH-001 4.5) */
bool ljx_verify(const Proto *p, char *err, size_t errsz);

/* ---- front end (frontend/) ---- */
/* compiles source; returns main proto or NULL with *err set to a malloc'd
 * message the caller owns */
Proto *ljx_compile(lua_State *L, const char *src, size_t len,
                   const char *chunkname, char **err);

#endif
