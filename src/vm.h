#ifndef LJX_VM_H
#define LJX_VM_H

#include "ljx.h"

/* VM entry: executes a main closure to completion; returns 0 on success.
 * Error reporting is through stderr and the return code for now. */
int ljx_exec(lua_State *L, Closure *cl);

#endif
