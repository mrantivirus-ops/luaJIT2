/*
 * ljx x86-64 table-dispatch interpreter (LJX-ARCH-001 6.4/6.5).
 *
 * VM register convention (SysV AMD64):
 *   R15 = lua_State*            R14 = L->stack
 *   R13 = PC (byte pointer into insns)  R12 = frame base
 *   RBP = frame top slot index  RBX = dispatch table
 *   R11 = executing Closure*
 *   R10 = callwin (caller slot that results land at)
 *
 * The VMCtx (interp_asm.c) mirrors these for C slow paths; the C side
 * executes exactly ONE instruction per ljxai_step call:
 *   return 0: ok (frame unchanged, top may have moved)
 *   return 1: new Lua frame (vm->newcl/newbase/newtop, pc = 0)
 *   return 2: error
 *   return 3: TAILCALL of a C function behaved like RETURN 1 at
 *             vm->a_out (the value is already in place)
 * The asm loop keeps frame records on the machine stack (5 pushes:
 * callwin, cl, base, pc, top of the CALLER) and RETURN pops them.
 * Semantics mirror the portable C interpreter (oracle: portable.c).
 */

    .text
    .intel_syntax noprefix

/* opcodes (src/ljx.h enum order; verified) */
#define OP_MOVE      0
#define OP_LOADK     1
#define OP_ADD       5
#define OP_SUB       6
#define OP_MUL       7
#define OP_DIV       8
#define OP_MOD       9
#define OP_UNM      11
#define OP_NOT      12
#define OP_EQ       13
#define OP_LT       14
#define OP_LE       15
#define OP_TEST     16
#define OP_TESTSET  17
#define OP_JMP      18
#define OP_FORPREP  19
#define OP_FORLOOP  20
#define OP_GETGLOBAL 28
#define OP_SETGLOBAL 29
#define OP_GETUPVAL  30

/* struct offsets (verified against the C layouts) */


/* VMCtx field offsets (interp_asm.c) */

    .globl  ljx_asm_run
    .type   ljx_asm_run, @function
ljx_asm_run:
/* rdi = VMCtx*  rsi = callwin (NULL at top level) */
    push    rbx
    push    rbp
    push    r12
    push    r13
    push    r14
    push    r15
    push    rax                /* align: 7 pushes => rsp%16==0 in loop */
    mov     r15, [rdi + VM_L]
    mov     r14, [rdi + VM_STACK]
    mov     r12, [rdi + VM_BASE]
    mov     ebp, dword ptr [rdi + VM_TOP]
    mov     r11, [rdi + VM_CL]
    mov     rcx, [r11 + C_p]
    mov     rcx, [rcx + P_insns]
    mov     eax, dword ptr [rdi + VM_PC]
    lea     r13, [rcx + rax*4]      /* pc as byte pointer */
    mov     rbx, rdi                 /* rbx = VMCtx* for the whole run */
    mov     [rdi + 80], rsi          /* VM_CALLWIN = top-level win */
    jmp     .Ldispatch

.Ldispatch:
    mov     eax, dword ptr [r13]
    mov     edx, eax
    shr     edx, 26
    add     r13, 4
    lea     rcx, [rip + .Ldispatch_table]
    jmp     qword ptr [rcx + rdx*8]

/* ---------- hot handlers ---------- */

.Lh_MOVE:
    mov     edx, eax
    and     edx, 0x1ff             /* B */
    ror     eax, 18                 /* A -> low byte (stoke-verified) */
    movzx   ecx, al
    mov     r8, [r12 + rdx*8]
    mov     [r12 + rcx*8], r8
    jmp     .Ldispatch

.Lh_LOADK:
    mov     edx, eax
    and     edx, 0x3ffff           /* Bx */
    ror     eax, 18                 /* A -> low byte (stoke-verified) */
    movzx   ecx, al
    mov     r9, [r11 + C_p]
    mov     r8, [r9 + P_consts]
    mov     r8, [r8 + rdx*8]
    mov     [r12 + rcx*8], r8
    jmp     .Ldispatch

.Lh_LOADNIL:
    mov     edx, eax
    and     edx, 0x1ff            /* B = count-1 */
    ror     eax, 18                /* A -> low byte (stoke-verified) */
    movzx   ecx, al
    add     edx, ecx               /* end = A + B */
    mov     r9, 0x7ff8000000000000
.Lnil_loop:
    mov     [r12 + rcx*8], r9
    cmp     ecx, edx
    jae     .Ldispatch
    inc     ecx
    jmp     .Lnil_loop

.Lh_LOADBOOL:
    mov     r8d, eax
    and     r8d, 0x1ff            /* B value */
    ror     eax, 9                 /* C -> low 9 bits, A -> high (stoke-verified) */
    movzx   edx, ax
    and     edx, 0x1ff            /* C skip */
    shr     eax, 9
    movzx   ecx, al                /* A */
    mov     r9, 0x7ff9000000000000
    test    r8d, r8d
    jz      1f
    mov     r9, 0x7ffa000000000000
1:
    mov     [r12 + rcx*8], r9
    test    edx, edx
    jz      .Ldispatch
    add     r13, 4
    jmp     .Ldispatch

/* ---- arithmetic fast paths ----
 * val_isnum(v): ((uint32)(v>>32) ^ 0x80000000) < 0xFFF80000 */

.macro ARITH2 opname, insn
.Lh_\opname:
    mov     edx, eax
    and     edx, 0x1ff             /* B */
    ror     eax, 9                  /* C -> low 9 bits (stoke-verified) */
    movzx   r8d, ax
    and     r8d, 0x1ff              /* C */
    shr     eax, 9
    movzx   ecx, al                 /* A */
    test    edx, 0x100
    jz      1f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    and     edx, 0xff
    mov     rdx, [r9 + rdx*8]
    jmp     5f
1:
    mov     rdx, [r12 + rdx*8]
5:
    test    r8d, 0x100
    jz      6f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    mov     r8, [r9 + r8*8 - 0x800]
    jmp     7f
6:
    mov     r8, [r12 + r8*8]
7:
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r8
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    movq    xmm1, r8
    \insn
    movq    rdx, xmm0
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jb      8f
    mov     rdx, 0xfff8000000000000
8:
    mov     [r12 + rcx*8], rdx
    jmp     .Ldispatch
.endm

    ARITH2 "ADD", "addsd xmm0, xmm1"
    ARITH2 "SUB", "subsd xmm0, xmm1"
    ARITH2 "MUL", "mulsd xmm0, xmm1"
    ARITH2 "DIV", "divsd xmm0, xmm1"

.Lh_MOD:
    mov     edx, eax
    and     edx, 0x1ff
    ror     eax, 9                 /* C -> low 9 bits (stoke-verified) */
    movzx   r8d, ax
    and     r8d, 0x1ff
    shr     eax, 9
    movzx   ecx, al
    test    edx, 0x100
    jz      1f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    and     edx, 0xff
    mov     rdx, [r9 + rdx*8]
    jmp     5f
1:
    mov     rdx, [r12 + rdx*8]
5:
    test    r8d, 0x100
    jz      6f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    mov     r8, [r9 + r8*8 - 0x800]
    jmp     7f
6:
    mov     r8, [r12 + r8*8]
7:
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r8
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    movq    xmm1, r8
    call    ljx_mod_fast
    movq    rdx, xmm0
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jb      8f
    mov     rdx, 0xfff8000000000000
8:
    mov     [r12 + rcx*8], rdx
    jmp     .Ldispatch


/* GETTABLE fast path: array part, integer key 1..asize (hot in
 * table-heavy loops; hash/string keys fall back to the C slow path) */
.Lh_GETTABLE:
    mov     ecx, eax
    mov     edx, eax
    shr     ecx, 18
    and     ecx, 0xff              /* A */
    and     edx, 0x1ff             /* B: table reg */
    shr     eax, 9
    and     eax, 0x1ff             /* C: key (RK) */
    test    eax, 0x100
    jz      1f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    mov     rax, [r9 + rax*8 - 0x800]
    jmp     5f
1:
    mov     rax, [r12 + rax*8]
5:
    mov     r8, [r12 + rdx*8]      /* tv = base[B] */
    mov     r9, r8
    shr     r9, 48
    cmp     r9, 0x7ffc             /* tag == TAB? */
    jne     .Lslow
    /* key numeric? */
    mov     r10, rax
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rax              /* key */
    /* t = unbox(tv): tv & 0x0000ffffffffffff */
    mov     r8, r8
    mov     rdx, 0x0000ffffffffffff
    and     r8, rdx
    mov     edx, [r8 + 32]          /* asize */
    cvtsi2sd xmm1, rdx              /* (double)asize+1 */
    addsd   xmm1, [rip + .Lone]
    ucomisd xmm0, xmm1
    jae     .Lslow                  /* key >= asize+1 */
    movsd   xmm2, [rip + .Lone]
    ucomisd xmm0, xmm2
    jb      .Lslow                  /* key < 1 */
    comisd  xmm0, xmm2              /* NaN key? unordered falls to slow */
    jp      .Lslow
    cvttsd2si r9, xmm0              /* integral check via round-trip */
    cvtsi2sd xmm2, r9
    ucomisd xmm2, xmm0
    jp      .Lslow
    jne     .Lslow
    /* in-range integral: array[k-1] */
    mov     rdx, [r8 + 48]          /* t->array */
    mov     rax, [rdx + r9*8 - 8]
    mov     [r12 + rcx*8], rax
    jmp     .Ldispatch

.Lh_SETTABLE:
    mov     ecx, eax
    mov     edx, eax
    mov     r8d, eax
    shr     ecx, 18
    and     ecx, 0xff               /* A: table reg */
    and     edx, 0x1ff              /* B: key (RK) */
    shr     r8d, 9
    and     r8d, 0x1ff              /* C: value (RK) */
    test    edx, 0x100
    jz      1f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    and     edx, 0xff
    mov     rdx, [r9 + rdx*8]
    jmp     5f
1:
    mov     rdx, [r12 + rdx*8]
5:
    test    r8d, 0x100
    jz      6f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    mov     r8, [r9 + r8*8 - 0x800]
    jmp     7f
6:
    mov     r8, [r12 + r8*8]
7:
    mov     r9, [r12 + rcx*8]      /* tv = base[A] */
    mov     r10, r9
    shr     r10, 48
    cmp     r10, 0x7ffc
    jne     .Lslow
    mov     r9, r9
    mov     rax, 0x0000ffffffffffff
    and     r9, rax
    /* key fast checks (same as GETTABLE) */
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    mov     eax, [r9 + 32]         /* asize */
    cvtsi2sd xmm1, rax
    addsd   xmm1, [rip + .Lone]
    ucomisd xmm0, xmm1
    jae     .Lslow
    movsd   xmm2, [rip + .Lone]
    ucomisd xmm0, xmm2
    jb      .Lslow
    comisd  xmm0, xmm2
    jp      .Lslow
    cvttsd2si rax, xmm0
    cvtsi2sd xmm2, rax
    ucomisd xmm2, xmm0
    jp      .Lslow
    jne     .Lslow
    /* store: array[k-1] = v; bump epoch (T_epoch at 24) */
    mov     rdx, [r9 + 48]
    mov     [rdx + rax*8 - 8], r8
    add     qword ptr [r9 + 24], 1
    jmp     .Ldispatch

.Lh_UNM:
    mov     edx, eax
    and     edx, 0x1ff
    ror     eax, 18                 /* A -> low byte (stoke-verified) */
    movzx   ecx, al
    mov     rdx, [r12 + rdx*8]
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    xorps   xmm0, [rip + .Lsign]
    movq    rdx, xmm0
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jb      8f
    mov     rdx, 0xfff8000000000000
8:
    mov     [r12 + rcx*8], rdx
    jmp     .Ldispatch

.Lh_NOT:
    mov     edx, eax
    and     edx, 0x1ff
    ror     eax, 18                 /* A -> low byte (stoke-verified) */
    movzx   ecx, al
    mov     rdx, [r12 + rdx*8]
    mov     r9, 0x7ff9000000000000
    mov     r8, 0x7ff8000000000000
cmp     rdx, r8
    je      1f
    mov     r8, 0x7ff9000000000000
cmp     rdx, r8
    jne     2f
1:
    mov     r9, 0x7ffa000000000000
2:
    mov     [r12 + rcx*8], r9
    jmp     .Ldispatch

/* ---- comparisons ---- */
.Lh_EQ:
    mov     edx, eax
    and     edx, 0x1ff
    ror     eax, 9                 /* C -> low 9 bits (stoke-verified) */
    movzx   r8d, ax
    and     r8d, 0x1ff
    shr     eax, 9
    movzx   ecx, al                /* A */
    test    edx, 0x100
    jz      1f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    and     edx, 0xff
    mov     rdx, [r9 + rdx*8]
    jmp     5f
1:
    mov     rdx, [r12 + rdx*8]
5:
    test    r8d, 0x100
    jz      6f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    mov     r8, [r9 + r8*8 - 0x800]
    jmp     7f
6:
    mov     r8, [r12 + r8*8]
7:
    /* numeric fast compare: -0.0 == 0.0 true, NaN != NaN (oracle) */
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     1f
    mov     r10, r8
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     1f
    movq    xmm0, rdx
    movq    xmm1, r8
    comisd  xmm0, xmm1
    setnp   r9b
    sete    r10b
    and     r9b, r10b
    jmp     3f
1:
    cmp     rdx, r8
    sete    r9b
3:
    test    ecx, ecx
    jz      8f
    test    r9b, r9b
    jz      9f
    jmp     .Ldispatch
8:
    test    r9b, r9b
    jnz     9f
    jmp     .Ldispatch
9:
    add     r13, 4
    jmp     .Ldispatch

.macro CMPNUM opname, cc, guard
.Lh_\opname:
    mov     edx, eax
    and     edx, 0x1ff
    ror     eax, 9                 /* C -> low 9 bits (stoke-verified) */
    movzx   r8d, ax
    and     r8d, 0x1ff
    shr     eax, 9
    movzx   ecx, al                /* A */
    test    edx, 0x100
    jz      1f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    and     edx, 0xff
    mov     rdx, [r9 + rdx*8]
    jmp     5f
1:
    mov     rdx, [r12 + rdx*8]
5:
    test    r8d, 0x100
    jz      6f
    mov     r9, [r11 + C_p]
    mov     r9, [r9 + P_consts]
    mov     r8, [r9 + r8*8 - 0x800]
    jmp     7f
6:
    mov     r8, [r12 + r8*8]
7:
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r8
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    movq    xmm1, r8
    comisd  xmm0, xmm1
    .ifb    guard
    \cc r9b
    .else
    setnp   r10b
    \cc r9b
    and     r9b, r10b
    .endif
    test    ecx, ecx
    jz      8f
    test    r9b, r9b
    jz      9f
    jmp     .Ldispatch
8:
    test    r9b, r9b
    jnz     9f
    jmp     .Ldispatch
9:
    add     r13, 4
    jmp     .Ldispatch
.endm

    CMPNUM LT, setb, "np"
    CMPNUM LE, setbe, ""

.Lh_TEST:
    mov     ecx, eax
    mov     edx, eax
    shr     ecx, 18
    and     ecx, 0xff
    shr     edx, 9
    and     edx, 0x1ff            /* C */
    mov     rdx, [r12 + rcx*8]
    mov     r9, 1                  /* isfalse */
    mov     r8, 0x7ff8000000000000
cmp     rdx, r8
    je      1f
    mov     r8, 0x7ff9000000000000
cmp     rdx, r8
    je      1f
    xor     r9, r9
1:
    cmp     r9, rdx                /* isfalse != C ? skip */
    jne     2f
    jmp     .Ldispatch
2:
    add     r13, 4
    jmp     .Ldispatch

.Lh_TESTSET:
    mov     ecx, eax
    mov     edx, eax
    mov     r8d, eax
    shr     ecx, 18
    and     ecx, 0xff              /* A */
    and     edx, 0x1ff             /* B */
    shr     r8d, 9
    and     r8d, 0x1ff             /* C */
    mov     rdx, [r12 + rdx*8]
    mov     r9, 1
    mov     r8, 0x7ff8000000000000
cmp     rdx, r8
    je      1f
    mov     r8, 0x7ff9000000000000
cmp     rdx, r8
    je      1f
    xor     r9, r9
1:
    cmp     r9, r8
    jne     2f
    mov     [r12 + rcx*8], rdx
    jmp     .Ldispatch
2:
    add     r13, 4
    jmp     .Ldispatch

.Lh_JMP:
    mov     edx, eax
    and     edx, 0x3ffff           /* sBx field is bits 0..17 */
    sub     edx, 0x1ffff           /* bias */
    movsxd  rdx, edx
    lea     r13, [r13 + rdx*4]
    jmp     .Ldispatch

/* ---- numeric for ---- */
.macro SGNJMPFIELD target
    mov     edx, eax
    and     edx, 0x3ffff           /* sBx field is bits 0..17 */
    sub     edx, 0x1ffff           /* bias */
    movsxd  rdx, edx
.endm

.Lh_FORPREP:
    mov     ecx, eax
    shr     ecx, 18
    and     ecx, 0xff
    mov     rdx, [r12 + rcx*8]     /* init */
    mov     r8, [r12 + rcx*8 + 16] /* step */
    mov     r9, [r12 + rcx*8 + 8]  /* limit */
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r8
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r9
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    movq    xmm1, r8
    subsd   xmm0, xmm1
    movq    rdx, xmm0
    mov     [r12 + rcx*8], rdx
    SGNJMPFIELD .Ldispatch
    lea     r13, [r13 + rdx*4]
    jmp     .Ldispatch

.Lh_FORLOOP:
    mov     ecx, eax
    shr     ecx, 18
    and     ecx, 0xff
    mov     rdx, [r12 + rcx*8]      /* idx */
    mov     r8, [r12 + rcx*8 + 16] /* step */
    mov     r9, [r12 + rcx*8 + 8]  /* limit */
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r8
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    mov     r10, r9
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jae     .Lslow
    movq    xmm0, rdx
    movq    xmm1, r8
    addsd   xmm0, xmm1
    movq    rdx, xmm0
    mov     [r12 + rcx*8], rdx
    /* branch decision: step > 0 ?  idx <= limit :  idx >= limit */
    movq    xmm2, r8
    xorpd   xmm2, [rip + .Lsign]   /* -step */
    xorpd   xmm3, xmm3             /* zero */
    comisd  xmm2, xmm3
    ja      1f                     /* -step > 0 i.e. step < 0 */
    jp      3f                     /* step NaN -> exit */
    comisd  xmm2, xmm3
    jp      3f
    /* step == 0 -> exit (oracle: neither branch taken) */
    jz      3f
    /* step > 0: continue while idx <= limit */
    movq    xmm2, rdx
    movq    xmm3, r9
    comisd  xmm2, xmm3
    jp      3f
    jbe     2f
    jmp     3f
1:
    /* step < 0: continue while idx >= limit */
    movq    xmm2, rdx
    movq    xmm3, r9
    comisd  xmm2, xmm3
    jp      3f
    jae     2f
    jmp     3f
2:
    mov     [r12 + rcx*8 + 24], rdx /* R(A+3) := idx */
    SGNJMPFIELD .Ldispatch
    lea     r13, [r13 + rdx*4]
3:
    jmp     .Ldispatch

/* ---- globals / upvalues ---- */
.Lh_GETGLOBAL:
    mov     ecx, eax
    mov     edx, eax
    shr     ecx, 18
    and     ecx, 0xff
    and     edx, 0x3ffff           /* Bx */
    mov     r9, [r11 + C_p]
    mov     r8, [r9 + P_consts]
    mov     r8, [r8 + rdx*8]       /* key: interned string (boxed) */
    /* inline hash-part lookup; string keys never take the array part.
     * value_hash(str) = ((0x100000001B3 ^ s->hash) ^ s->len) * K;
     *                      h ^= h >> 29
     * scratch regs here: rax, rdx, rsi, rdi, r9, r10 only — r11 holds
     * the closure and stays untouched on the fast path */
    mov     rax, 0x0000ffffffffffff
    and     rax, r8                /* String* */
    mov     r9d, [rax + 24]        /* s->hash */
    mov     r10d, [rax + 28]       /* s->len (upper 32 zeroed) */
    mov     rax, 0x100000001B3
    xor     rax, r9
    xor     rax, r10
    mov     r9, 0x9E3779B97F4A7C15
    imul    rax, r9
    mov     r9, rax
    shr     r9, 29
    xor     rax, r9                /* rax = value_hash(key) */
    mov     r9, [r15 + L_gtab]    /* gtab */
    mov     edx, [r9 + 36]         /* hmask */
    mov     rsi, rax
    shr     rsi, 20
    and     esi, edx               /* slot i */
    mov     rdi, rax
    shr     rdi, 32
    and     edi, 0x7f
    or      edi, 0x80              /* fp byte */
    mov     r10, [r9 + 56]         /* ctrl */
1:
    movzx   eax, byte ptr [r10 + rsi]
    test    eax, eax
    jz      5f                     /* miss -> C lookup */
    cmp     eax, edi
    jne     2f
    mov     rax, [r9 + 64]         /* hkeys */
    cmp     [rax + rsi*8], r8     /* interned: pointer equality */
    je      3f
2:
    inc     esi
    and     esi, edx
    jmp     1b
3:
    mov     r10, [r9 + 72]         /* hvals */
    mov     rax, [r10 + rsi*8]
    mov     [r12 + rcx*8], rax
    jmp     .Ldispatch
5:
    /* miss: fall back to ljx_tab_get (metatable, absent -> NIL) */
    sub     rsp, 32
    mov     [rsp], rcx
    mov     [rsp + 8], r11
    mov     [rsp + 16], r13
    mov     rdi, r15
    mov     rsi, [r15 + L_gtab]
    mov     rdx, r8
    call    ljx_tab_get@PLT
    mov     rcx, [rsp]
    mov     r11, [rsp + 8]
    mov     r13, [rsp + 16]
    add     rsp, 32
    mov     [r12 + rcx*8], rax
    jmp     .Ldispatch

.Lh_SETGLOBAL:
    mov     ecx, eax
    mov     edx, eax
    shr     ecx, 18
    and     ecx, 0xff
    and     edx, 0x3ffff
    mov     r9, [r11 + C_p]
    mov     r8, [r9 + P_consts]
    mov     r8, [r8 + rdx*8]
    mov     rdx, r8                /* key */
    mov     rsi, [r15 + L_gtab]   /* t */
    mov     rcx, [r12 + rcx*8]    /* v = base[A] */
    mov     rdi, r15               /* L */
    sub     rsp, 32
    mov     [rsp], r11
    mov     [rsp + 8], r13
    call    ljx_tab_set@PLT
    mov     r11, [rsp]
    mov     r13, [rsp + 8]
    add     rsp, 32
    jmp     .Ldispatch

.Lh_GETUPVAL:
    mov     edx, eax
    and     edx, 0x1ff
    ror     eax, 18                 /* A -> low byte (stoke-verified) */
    movzx   ecx, al
    mov     r9, [r11 + C_upvals]
    mov     r9, [r9 + rdx*8]
    mov     eax, dword ptr [r9 + UV_slot]
    cmp     eax, 0xffffffff
    je      1f
    mov     rdx, r14               /* stack */
    mov     rax, [rdx + rax*8]      /* open: stack[slot] */
    jmp     2f
1:
    mov     rax, [r9 + UV_val]
2:
    mov     [r12 + rcx*8], rax
    jmp     .Ldispatch

/* ---------- slow path: one full instruction through C ---------- */
.Lslow:
    mov     rax, rbx
    mov     [rax + VM_L], r15
    mov     [rax + VM_STACK], r14
    mov     [rax + VM_BASE], r12
    mov     [rax + VM_TOP], ebp
    mov     [rax + VM_CL], r11
    /* pc = (r13 - insns)/4 - 1: dispatch already advanced */
    mov     rcx, [r11 + C_p]
    mov     rcx, [rcx + P_insns]
    mov     rdx, r13
    sub     rdx, rcx
    sar     rdx, 2
    sub     rdx, 1
    mov     [rax + VM_PC], rdx
    mov     rdi, rax
    call    ljxai_step@PLT
    mov     rsi, rax                /* code */
    mov     rax, rbx
    cmp     esi, 2
    je      .Lerr
    cmp     esi, 5
    je      .Lret5                  /* RETURN: exit this frame */
    cmp     esi, 1
    je      .Lnewframe
    /* code 0: top may have moved; PLT calls clobber volatile r11, so
     * the closure register is reloaded from the context */
    mov     ebp, dword ptr [rax + VM_TOP]
    mov     r11, [rax + VM_CL]
    mov     r14, [rax + VM_STACK]
    mov     r12, [rax + VM_BASE]
    /* rbx (ctx) and r15 (L) are callee-saved: they survive C calls;
     * the 88/96 slots are stale across nested runs - never reload them */
    /* r13 recomputed from ctx.pc (C may have moved it) */
    mov     rdx, [rax + VM_PC]
    mov     rcx, [r11 + C_p]
    mov     rcx, [rcx + P_insns]
    lea     r13, [rcx + rdx*4]
    jmp     .Ldispatch

.Lnewframe:
    /* save the caller frame record, then switch */
    push    qword ptr [rax + 80]     /* callwin of the caller */
    push    r11
    push    r12
    push    r13
    push    rbp
    mov     r11, [rax + VM_NEWCL]
    mov     r12, [rax + VM_NEWBASE]
    mov     ebp, dword ptr [rax + VM_NEWTOP]
    mov     rcx, [r11 + C_p]
    mov     rcx, [rcx + P_insns]
    mov     r13, rcx                /* pc 0 */
    mov     edx, 0
    mov     [rax + VM_PC], rdx
    lea     rcx, [r12 - 8]           /* callwin = newbase - 1 */
    mov     [rax + 80], rcx
    jmp     .Ldispatch
.Lret5:
    /* RETURN handled in C: results copied, upvalues closed; exit frame */
    xor     eax, eax
    jmp     .Lexit

/* ---------- RETURN ---------- */
.Lh_RETURN:
    mov     ecx, eax
    mov     edx, eax
    shr     ecx, 18
    and     ecx, 0xff               /* A */
    and     edx, 0x1ff              /* B */
    /* n = (B==0) ? 1 : B-1 */
    mov     r8d, 1
    test    edx, edx
    jz      1f
    lea     r8d, [rdx - 1]
1:
    /* close upvalues at this frame, then copy n values to callwin */
    mov     rax, rbx
    mov     [rax + VM_AOUT], r8     /* report n to the C caller */
    mov     [rax + VM_L], r15
    mov     [rax + VM_STACK], r14
    mov     [rax + VM_BASE], r12
    mov     [rax + VM_TOP], ebp
    mov     [rax + VM_CL], r11
    mov     rdi, rax
    call    ljxai_close@PLT
    mov     rax, rbx
    mov     r10, [rax + 80]         /* dst = callwin */
    lea     rsi, [r12 + rcx*8]      /* src = base[a] */
    mov     rcx, r8
    rep movsq
/* .Lpop retired: frames are managed by C (interp_asm.c) */

.Ldo_return1:
    /* tailcall-to-C result at register ecx: RETURN 1 semantics */
    mov     rax, rbx
    mov     [rax + VM_L], r15
    mov     [rax + VM_STACK], r14
    mov     [rax + VM_BASE], r12
    mov     [rax + VM_TOP], ebp
    mov     [rax + VM_CL], r11
    mov     rdi, rax
    call    ljxai_close@PLT
    mov     rax, rbx
    mov     r10, [rax + 80]
    mov     rdx, [r12 + rcx*8]
    mov     [r10], rdx
    xor     eax, eax
    jmp     .Lexit

.Ltop_exit:
    xor     eax, eax
    jmp     .Lexit

.Lerr:
    mov     eax, 1
    jmp     .Lexit

.Lexit:
    mov     rcx, rbx
    mov     [rcx + VM_STATUS], eax
    add     rsp, 8              /* drop alignment pad */
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     rbp
    pop     rbx
    ret

/* floor-mod helper: xmm0 = a, xmm1 = b -> xmm0 (b==0 -> canonical nan) */
    .globl  ljx_mod_fast
    .type   ljx_mod_fast, @function
ljx_mod_fast:
    movq    rax, xmm1
    test    rax, rax
    jz      1f
    movsd   xmm2, xmm0          /* a */
    divsd   xmm0, xmm1          /* q = a/b */
    roundsd xmm0, xmm0, 1       /* floor(q) */
    mulsd   xmm0, xmm1          /* floor(q)*b */
    subsd   xmm2, xmm0          /* a - floor(a/b)*b */
    movsd   xmm0, xmm2
    ret
1:
    movq    xmm0, [rip + .Lnan]
    ret


    .data
    .align 16
.Lsign:
    .quad   0x8000000000000000
.Lnan:
    .quad   0xfff8000000000000
.Lone:
    .quad   0x3ff0000000000000

    .align 64
.Ldispatch_table:
    .quad   .Lh_MOVE        /* 0 MOVE */
    .quad   .Lh_LOADK        /* 1 LOADK */
    .quad   .Lslow           /* 2 LOADKX */
    .quad   .Lh_LOADNIL      /* 3 */
    .quad   .Lh_LOADBOOL     /* 4 */
    .quad   .Lh_ADD          /* 5 */
    .quad   .Lh_SUB          /* 6 */
    .quad   .Lh_MUL          /* 7 */
    .quad   .Lh_DIV          /* 8 */
    .quad   .Lh_MOD          /* 9 */
    .quad   .Lslow           /* 10 POW */
    .quad   .Lh_UNM          /* 11 */
    .quad   .Lh_NOT          /* 12 */
    .quad   .Lh_EQ           /* 13 */
    .quad   .Lh_LT           /* 14 */
    .quad   .Lh_LE           /* 15 */
    .quad   .Lslow           /* 16 TEST (rare outside branches) */
    .quad   .Lslow           /* 17 TESTSET */
    .quad   .Lh_JMP          /* 18 */
    .quad   .Lh_FORPREP      /* 19 */
    .quad   .Lh_FORLOOP      /* 20 */
    .quad   .Lslow           /* 21 TFORCALL */
    .quad   .Lslow           /* 22 TFORLOOP */
    .quad   .Lslow           /* 23 NEWTABLE */
    .quad   .Lh_GETTABLE      /* 24 */
    .quad   .Lh_SETTABLE      /* 25 */
    .quad   .Lslow           /* 26 SELF */
    .quad   .Lslow           /* 27 SETLIST */
    .quad   .Lh_GETGLOBAL    /* 28 */
    .quad   .Lh_SETGLOBAL    /* 29 */
    .quad   .Lslow           /* 30 GETUPVAL (C: handles NULL guard) */
    .quad   .Lslow           /* 31 SETUPVAL */
    .quad   .Lslow           /* 32 CALL */
    .quad   .Lslow           /* 33 TAILCALL */
    .quad   .Lslow           /* 34 RETURN (C: frame exit) */
    .quad   .Lslow           /* 35 VARARG */
    .quad   .Lslow           /* 36 CLOSURE */
    .quad   .Lslow           /* 37 CLOSE */
    .quad   .Lslow           /* 38 CONCAT */
    .quad   .Lslow           /* 39 LEN */
    .quad   .Lerr            /* 40 EXTRAARG */
    .quad   .Lerr
    .quad   .Lerr
    .quad   .Lerr
    .quad   .Lerr
    .quad   .Lerr
    .quad   .Lerr
    .quad   .Lerr
    .quad   .Lerr
