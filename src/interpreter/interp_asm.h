/*
 * ljx x86-64 table-dispatch interpreter (LJX-ARCH-001 6.4/6.5).
 *
 * Canonical VM register convention (SysV AMD64):
 *   R15 = lua_State*           R14 = stack base (L->stack)
 *   R13 = PC (bytecode words)  R12 = frame base (R(A) addressing)
 *   RBP = frame top slot       RBX = opcode dispatch table
 *
 * Everything the hot path needs lives in registers; cold and semantic
 * slow paths call C helpers in interp_asm.c through the SysV ABI with
 * the VM registers spilled to a persistent VMCtx.  Arithmetic fast
 * paths do NOT take the SSE slow path: numbers are tagged NaN-boxed
 * words, a numeric fast path is a tag-range compare + integer or
 * double math with val_canon applied to the result.
 *
 * Semantics are the portable switch interpreter's (src/interpreter/
 * portable.c), which is the oracle for this tier.
 */

#ifndef LJX_INTERP_ASM_H
#define LJX_INTERP_ASM_H

#include "ljx.h"

/* run `main` closure on the assembly table-dispatch tier; results and
 * exit codes mirror ljx_exec (vm.h) */
int ljx_exec_asm(lua_State *L, Closure *cl);

#endif
