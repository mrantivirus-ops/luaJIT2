#ifndef LJX_VM_H
#define LJX_VM_H

#include "ljx.h"

/* VM entry: executes a main closure to completion; returns 0 on success.
 * Error reporting is through stderr and the return code for now. */
int ljx_exec(lua_State *L, Closure *cl);

/* protected call primitive shared with the base library (pcall): runs
 * the function at win[0] with narg args at win[1..]; on error returns 1
 * and stores the error value in L->errval; on success results are at
 * win[0..*got). */
int ljx_pcall(lua_State *L, Value *win, uint32_t narg, uint32_t *got);

/* raise a runtime error from library code: records v in L->errval and
 * aborts the protected call in flight (returns to the nearest pcall) */
void ljx_throw(lua_State *L, Value v);

#endif
