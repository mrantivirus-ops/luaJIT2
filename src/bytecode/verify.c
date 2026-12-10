#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Bytecode verifier (LJX-ARCH-001 4.5).
 *
 * One pass over a Proto's code array checks every instruction's operand
 * ranges, branch bounds, and EXTRAARG placement, then descends into child
 * protos.  Used on compiler output in debug/sanitized builds and always on
 * bytecode loads; the first defect is reported through err/errsz and 0 is
 * returned.  Branch targets must land on instruction boundaries inside
 * 0..nins and must not be an EXTRAARG payload word. */

typedef struct Ver {
    char *err;
    size_t errsz;
    uint32_t depth;
} Ver;

static int vfail(Ver *v, uint32_t pc, const char *why) {
    if (v->err != NULL && v->errsz > 0) {
        snprintf(v->err, v->errsz, "proto:%u: %s", pc, why);
    }
    return 0;
}

static int vcheck(Ver *v, const Proto *p) {
    const uint32_t nins = p->nins;
    const uint32_t fs = p->framesize;

    if (nins == 0) {
        return vfail(v, 0, "empty code array");
    }
    if (fs == 0 || fs > MAXREGS) {
        return vfail(v, 0, "bad framesize");
    }
    if (p->nparams > fs) {
        return vfail(v, 0, "nparams exceeds framesize");
    }

    /* entry marks for branch targets; instruction 0 is always an entry */
    uint8_t *entry = (uint8_t *)ljx_mem_alloc((size_t)nins + 1);
    memset(entry, 0, (size_t)nins + 1);
    entry[0] = 1;

    for (uint32_t pc = 0; pc < nins; pc++) {
        const uint32_t i = p->insns[pc];
        const uint32_t op = insn_op(i);
        if (op >= OP__COUNT) {
            vfail(v, pc, "opcode out of range");
            ljx_mem_free(entry, (size_t)nins + 1);
            return 0;
        }
        const uint32_t a = insn_a(i);
        const uint32_t b = insn_b(i);
        const uint32_t c = insn_c(i);
        const int32_t sbx = insn_sbx(i);
        int bad = 0;

        switch (op) {
        case OP_MOVE: case OP_NOT: case OP_UNM: case OP_LEN:
        case OP_GETUPVAL: case OP_SETUPVAL: case OP_TEST:
        case OP_LOADK: case OP_GETGLOBAL: case OP_SETGLOBAL:
        case OP_CLOSURE: case OP_CLOSE: case OP_NEWTABLE:
            /* A, and B where present, single registers or indices */
            if (a >= fs) { bad = 1; break; }
            if (op == OP_MOVE || op == OP_NOT || op == OP_UNM ||
                op == OP_LEN || op == OP_TEST) {
                if (b >= fs) { bad = 1; }
            } else if (op == OP_GETUPVAL || op == OP_SETUPVAL) {
                if (b >= p->nupvals) { bad = 1; }
            } else if (op == OP_LOADK) {
                if (insn_bx(i) >= p->nconst) { bad = 1; }
            } else if (op == OP_GETGLOBAL || op == OP_SETGLOBAL) {
                if (insn_bx(i) >= p->nconst) { bad = 1; }
            } else if (op == OP_CLOSURE) {
                if (insn_bx(i) >= p->nprotos) { bad = 1; }
            }
            break;

        case OP_TESTSET:
            if (a >= fs || b >= fs) { bad = 1; }
            break;

        case OP_LOADNIL:
            if ((uint64_t)a + (uint64_t)b >= fs) { bad = 1; }
            break;

        case OP_LOADBOOL:
            if (a >= fs) { bad = 1; }
            break;

        case OP_LOADKX:
            if (a >= fs) { bad = 1; break; }
            if (pc + 1 >= nins ||
                insn_op(p->insns[pc + 1]) != OP_EXTRAARG) {
                vfail(v, pc, "LOADKX not followed by EXTRAARG");
                ljx_mem_free(entry, (size_t)nins + 1);
                return 0;
            }
            if (insn_ax(p->insns[pc + 1]) >= p->nconst) { bad = 1; }
            break;

        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        case OP_MOD: case OP_POW: case OP_EQ: case OP_LT: case OP_LE:
            if (a >= fs) { bad = 1; break; }
            if (ISK(b) ? RK_INDEX(b) >= p->nconst : b >= fs) { bad = 1; }
            if (ISK(c) ? RK_INDEX(c) >= p->nconst : c >= fs) { bad = 1; }
            break;

        case OP_GETTABLE: case OP_SELF:
            if (a >= fs || b >= fs) { bad = 1; break; }
            if (op == OP_SELF && a + 1 >= fs) { bad = 1; }
            if (ISK(c) ? RK_INDEX(c) >= p->nconst : c >= fs) { bad = 1; }
            break;

        case OP_SETTABLE:
            if (a >= fs) { bad = 1; break; }
            if (ISK(b) ? RK_INDEX(b) >= p->nconst : b >= fs) { bad = 1; }
            if (ISK(c) ? RK_INDEX(c) >= p->nconst : c >= fs) { bad = 1; }
            break;

        case OP_CONCAT:
            /* C is the operand count: R(B)..R(B+C-1) must fit the frame */
            if (a >= fs || c == 0 ||
                (uint64_t)b + (uint64_t)c - 1 >= fs) { bad = 1; }
            break;

        case OP_JMP: case OP_FORPREP: case OP_FORLOOP: case OP_TFORLOOP: {
            const int64_t t = (int64_t)pc + 1 + (int64_t)sbx;
            if (t < 0 || t > (int64_t)nins) { bad = 1; break; }
            entry[t] = 1;
            if (op != OP_JMP && (a + 3 >= fs)) { bad = 1; }
            break;
        }

        case OP_TFORCALL:
            if ((uint64_t)a + 2 + (uint64_t)c >= fs) { bad = 1; }
            break;

        case OP_CALL: case OP_TAILCALL: {
            /* B == 0: args run to top; else B-1 args at R(a+1)..R(a+B-1) */
            uint64_t hi = a;
            if (b != 0) { hi = (uint64_t)a + (uint64_t)b - 1; }
            if (op == OP_CALL && c >= 2) {
                const uint64_t chi = (uint64_t)a + (uint64_t)c - 2;
                if (chi > hi) { hi = chi; }
            }
            if (hi >= fs) { bad = 1; }
            break;
        }

        case OP_RETURN:
            /* B == 0: results run to top (dynamic); B == 1: no values;
             * B >= 2: B-1 values at R(a)..R(a+B-2) */
            if (b >= 2 && (uint64_t)a + (uint64_t)b - 2 >= fs) { bad = 1; }
            break;

        case OP_VARARG:
            if (b >= 2 && (uint64_t)a + (uint64_t)b - 2 >= fs) { bad = 1; }
            break;

        case OP_SETLIST:
            if (b != 0 && (uint64_t)a + (uint64_t)b >= fs) { bad = 1; }
            break;

        case OP_EXTRAARG:
            if (pc == 0 || insn_op(p->insns[pc - 1]) != OP_LOADKX) {
                bad = 1;
            }
            break;

        default:
            bad = 1;
            break;
        }

        if (bad) {
            vfail(v, pc, "operand out of range");
            ljx_mem_free(entry, (size_t)nins + 1);
            return 0;
        }
    }

    /* branch targets must not land on EXTRAARG payload words */
    for (uint32_t pc = 0; pc < nins; pc++) {
        if (entry[pc] && insn_op(p->insns[pc]) == OP_EXTRAARG) {
            vfail(v, pc, "branch target on EXTRAARG payload");
            ljx_mem_free(entry, (size_t)nins + 1);
            return 0;
        }
    }
    ljx_mem_free(entry, (size_t)nins + 1);

    if (v->depth >= 200) {
        return vfail(v, 0, "proto nesting too deep");
    }
    for (uint32_t k = 0; k < p->nprotos; k++) {
        if (p->protos[k] == NULL) {
            return vfail(v, 0, "null child proto");
        }
        if (!vcheck(v, p->protos[k])) {
            return 0;
        }
    }
    return 1;
}

bool ljx_verify(const Proto *p, char *err, size_t errsz) {
    if (p == NULL) {
        if (err != NULL && errsz > 0) {
            snprintf(err, errsz, "null proto");
        }
        return false;
    }
    Ver v = { err, errsz, 0 };
    return vcheck(&v, p);
}
