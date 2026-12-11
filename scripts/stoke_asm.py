#!/usr/bin/env python3
"""STOKE-style stochastic superoptimizer run DIRECTLY on interp.S.

Unlike scripts/stoke_move.py (C stand-in kernels), this operates on the
REAL handler bodies extracted verbatim from src/interpreter/interp.S:

  1. EXTRACT   each pure-data handler (.Lh_MOVE, LOADK, LOADBOOL,
               LOADNIL, GETUPVAL, JMP, UNM, NOT, and the ARITH2 macro
               instantiated as ADD) as text, line ranges from the file.
  2. KERNELIZE wrap the verbatim body in a test kernel: entry prologue
               loads the VM register convention (r12=base, r13=pc,
               r11=closure, r14=stack, r15=L, eax=opcode word) exactly
               like ljx_asm_run does; .Ldispatch -> k_exit (capture
               r13), .Lslow -> k_slow (marker: fast-path guard taken).
  3. ORACLE    portable.c semantics modeled in Python (NaN-box format,
               val_isnum = ((hi^0x80000000) < 0xFFF80000), canonical
               NaN, LOADNIL range A..A+B, GETUPVAL open/closed, JMP
               sBx bias, LOADBOOL C-skip).
  4. EQUIV     exhaustive/randomized differential sweep per handler.
  5. SEARCH    seeds (incl. ror/movzx field-decode rewrites) + random
               line mutations (delete/dup/swap/insert/operand-mutate),
               greedy on static instruction count with plateau moves.
  6. APPLY     --apply rewrites interp.S winners in place (macro
               ARITH2 decode prefix edited once for all arith ops),
               rebuilds, and leaves re-verification to the caller.

Cost model: static instruction count of the body (deterministic, and
what the dispatch loop actually retires per instruction), measured ns
via a C dlopen harness as tie-break.
"""
import ctypes
import mmap
import random
import re
import struct
import subprocess
import sys
import os

SRC = os.path.join(os.path.dirname(__file__), '..', 'src', 'interpreter', 'interp.S')
SRC = os.path.abspath(SRC)

DEFSYMS = {
    'VM_L': 0, 'VM_STACK': 8, 'VM_PC': 16, 'VM_BASE': 24, 'VM_TOP': 32,
    'VM_CL': 40, 'VM_STATUS': 48, 'VM_AOUT': 52, 'VM_NEWCL': 56,
    'VM_NEWBASE': 64, 'VM_NEWTOP': 72, 'VM_CALLWIN': 80,
    'C_p': 24, 'C_upvals': 32, 'P_insns': 24, 'P_consts': 48,
    'L_gtab': 24, 'UV_slot': 24, 'UV_val': 32,
}

NIL = 0x7ff8000000000000
FALSE = 0x7ff9000000000000
TRUE = 0x7ffa0000000000000 if False else 0x7ffa000000000000
CNAN = 0xfff8000000000000   # canonical NaN box (numeric)

def d2b(d):
    return struct.unpack('<Q', struct.pack('<d', d))[0]

def b2d(b):
    return struct.unpack('<d', struct.pack('<Q', b))[0]

def isnum(v):
    return (((v >> 32) & 0xffffffff) ^ 0x80000000) < 0xFFF80000

# ---------------------------------------------------------------- kernels

KERNEL_TMPL = r""".intel_syntax noprefix
    .globl k_entry
k_entry:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov r12, rdi
    mov eax, esi
    mov r13, rdx
    mov r11, rcx
    mov r14, r8
    mov r15, r9
__BODY__
k_slow:
    mov rax, 0xdead000000000000
    jmp k_ret
k_exit:
    mov rax, r13
k_ret:
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret

/* constants in .text: objcopy -j .text keeps them, rip+ still resolves */
    .align 16
.Lsign:
    .quad 0x8000000000000000
.Lnan:
    .quad 0xfff8000000000000
.Lone:
    .quad 0x3ff0000000000000
"""

SLOW = 0xdead000000000000

def build_kernel(body):
    """body: list[str] handler lines with .Ldispatch/.Lslow renamed."""
    return KERNEL_TMPL.replace('__BODY__', '\n'.join(body))

def assemble_kernel(body, tag='cand'):
    src = build_kernel(body)
    sp = f'/tmp/stoke_{tag}.S'
    op = f'/tmp/stoke_{tag}.o'
    bp = f'/tmp/stoke_{tag}.bin'
    open(sp, 'w').write(src)
    cmd = ['as', '--64']
    for k, v in DEFSYMS.items():
        cmd += [f'--defsym', f'{k}={v}']
    cmd += ['-o', op, sp]
    r = subprocess.run(cmd, capture_output=True)
    if r.returncode != 0:
        return None, r.stderr.decode()
    r = subprocess.run(['objcopy', '-O', 'binary', '-j', '.text', op, bp],
                       capture_output=True)
    if r.returncode != 0:
        return None, r.stderr.decode()
    return open(bp, 'rb').read(), None

class Page:
    """mmap'd executable kernel; fn(base, word, pc, cl, stack)."""
    def __init__(self, code):
        self.p = mmap.mmap(-1, max(4096, len(code) + 64),
                           prot=mmap.PROT_READ | mmap.PROT_WRITE | mmap.PROT_EXEC)
        self.p.write(code)
        addr = ctypes.addressof(ctypes.c_char.from_buffer(self.p))
        self.fn = ctypes.CFUNCTYPE(
            ctypes.c_uint64,
            ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p,
            ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)(addr)
        self.addr = addr

def ins_count(body):
    n = 0
    for l in body:
        s = l.strip()
        if not s or s.startswith('/*') or s.startswith('//') or s.startswith('*') \
           or s.endswith(':') or s.startswith('#'):
            continue
        n += 1
    return n

def loop_safe(body):
    """reject bodies whose loops lost their conditional exits (hang risk).
    Rule: any backward jump target label must be closed by >=1
    conditional jump to k_exit/k_slow after the label."""
    labels = {}
    for i, l in enumerate(body):
        m = re.match(r'^([.0-9A-Za-z_]+):', l.strip())
        if m:
            labels[m.group(1)] = i
    for i, l in enumerate(body):
        m = re.search(r'\b(jmp|je|jne|jz|jnz|jae|jb|jbe|ja|js|jns)\s+([.0-9A-Za-z_]+)', l)
        if not m:
            continue
        tgt = m.group(2)
        if tgt not in labels:
            continue
        if labels[tgt] <= i:  # backward jump
            # require a conditional exit after the target
            ok = False
            for l2 in body[labels[tgt]:]:
                if re.search(r'\b(jae|jb|jbe|ja|je|jne|jz|jnz|js|jns)\s+(k_exit|k_slow)\b', l2):
                    ok = True
                    break
            if not ok:
                return False
    return True

# ---------------------------------------------------------------- extraction

def read_lines():
    return open(SRC).read().splitlines()

def top_labels(lines):
    out = []
    for i, l in enumerate(lines):
        if re.match(r'^\.[A-Za-z_]\w*:$', l) or re.match(r'^[A-Za-z_]\w*:$', l):
            out.append((i, l[:-1]))
    return out

def extract_handlers():
    """{name: (start, end)} body line ranges, end-exclusive. Two-pass:
    the hard boundary is the NEXT .Lh_ label; inside that region a
    label is internal iff it is referenced anywhere in the region
    (forward refs like `jmp .Lnil_loop` land after their own label).
    Also cut at .macro/.endm/comment banners."""
    lines = read_lines()
    labs = top_labels(lines)
    out = {}
    for idx, (i, name) in enumerate(labs):
        if not name.startswith('.Lh_'):
            continue
        hard_end = len(lines)
        for j in range(idx + 1, len(labs)):
            if labs[j][1].startswith('.Lh_'):
                hard_end = labs[j][0]
                break
        region = '\n'.join(lines[i + 1:hard_end])
        end = hard_end
        for j in range(idx + 1, len(labs)):
            cand, nxt = labs[j][1], labs[j][0]
            if nxt >= hard_end:
                break
            if cand not in region:
                end = nxt
                break
        # cut at .macro/.endm/comment banners inside the range
        for k in range(i + 1, end):
            l = lines[k].strip()
            if l.startswith('.macro') or l.startswith('.endm') \
               or l.startswith('/* ----'):
                end = k
                break
        out[name] = (i + 1, end)
    return lines, out

ARITH2_TEXT = """    mov     ecx, eax
    mov     edx, eax
    mov     r8d, eax
    shr     ecx, 18
    and     ecx, 0xff             /* A */
    and     edx, 0x1ff             /* B */
    shr     r8d, 9
    and     r8d, 0x1ff             /* C */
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
    __INSN__
    movq    rdx, xmm0
    mov     r10, rdx
    shr     r10, 32
    xor     r10d, 0x80000000
    cmp     r10d, 0xFFF80000
    jb      8f
    mov     rdx, 0xfff8000000000000
8:
    mov     [r12 + rcx*8], rdx
    jmp     .Ldispatch"""

def instantiate_arith(insn='addsd xmm0, xmm1'):
    return [l for l in ARITH2_TEXT.replace('__INSN__', insn).splitlines()]

# ---------------------------------------------------------------- oracles

def fextract(w):
    A = (w >> 18) & 0xff
    B = w & 0x1ff
    C = (w >> 9) & 0x1ff
    Bx = w & 0x3ffff
    return A, B, C, Bx

def oracle_move(base, w):
    A, B, _, _ = fextract(w)
    o = list(base)
    o[A] = o[B]
    return o, None

def oracle_loadk(base, w, consts):
    A, _, _, Bx = fextract(w)
    o = list(base)
    o[A] = consts[Bx]
    return o, None

def oracle_loadbool(base, w, pc=0x1000):
    A, B, C, _ = fextract(w)
    o = list(base)
    o[A] = TRUE if B else FALSE
    npc = pc + 4 if C else pc
    return o, npc

def oracle_loadnil(base, w):
    A, B, _, _ = fextract(w)
    o = list(base)
    for i in range(A, A + B + 1):
        o[i] = NIL
    return o, None

def oracle_getupval(base, w, upvals, stack):
    A, B, _, _ = fextract(w)
    o = list(base)
    slot, val = upvals[B & 7]
    o[A] = val if slot == 0xffffffff else stack[slot]
    return o, None

def oracle_jmp(base, w, pc=0x1000):
    off = (w & 0x3ffff) - 0x1ffff
    return None, pc + 4 * off

def oracle_unm(base, w):
    A, B, _, _ = fextract(w)
    v = base[B]
    if not isnum(v):
        return 'SLOW', None
    o = list(base)
    r = d2b(-b2d(v))
    if not isnum(r):
        r = CNAN
    o[A] = r
    return o, None

def oracle_not(base, w):
    A, B, _, _ = fextract(w)
    v = base[B]
    falsy = (v == NIL) or (v == FALSE)
    o = list(base)
    o[A] = TRUE if falsy else FALSE
    return o, None

def oracle_add(base, w, consts):
    A, B, C, _ = fextract(w)
    vb = consts[B & 0xff] if B & 0x100 else base[B]
    vc = consts[C & 0xff] if C & 0x100 else base[C]
    if not (isnum(vb) and isnum(vc)):
        return 'SLOW', None
    o = list(base)
    r = d2b(b2d(vb) + b2d(vc))
    if not isnum(r):
        r = CNAN
    o[A] = r
    return o, None

# ---------------------------------------------------------------- test rigs

class FakeVM:
    """ctypes-backed fake object graph for kernels.

    Domain discipline: registers and consts must contain the FULL value
    spectrum — numbers, nil, false, true, NaN-boxed, inf/-inf, -0.0,
    and pointer-tagged lookalikes (STR/TAB/CLO/CFUN tags) — so that
    guard-elision mutants (dropped isnum tests, dropped falsy checks)
    get caught by the differential sweep instead of exploiting a
    degenerate all-numeric domain."""
    def __init__(self):
        special = [
            NIL, FALSE, TRUE, CNAN,
            d2b(0.0), d2b(-0.0), d2b(float('inf')), d2b(float('-inf')),
            d2b(1.0), d2b(-1.0), d2b(1e308), d2b(-1e308),
            d2b(5e-324), d2b(0.1),
            0x7ff5000000000000,            # PTR-tagged lookalike
            0x7ff6000000000001,
            0x7ffc000000000000,            # TAB-tagged lookalike
            0x7ffd000000000000,            # CLO-tagged lookalike
            0xfff9000000000000,            # unboxed junk pattern
        ]
        self.base = []
        for i in range(1024):
            if i % 8 == 0:            # 1-in-8 special boxes (all 18 cycle)
                self.base.append(special[(i // 8) % len(special)])
            else:
                self.base.append(
                    ((i * 0x9E3779B97F4A7C15) ^ (i * i))
                    & 0xFFFFFFFFFFFFFFFF)
        # const pool: numbers PLUS non-number boxes so RK fast paths
        # hit both sides of their 0x100 guard
        self.consts = []
        for i in range(256):
            if i % 4 == 0:
                self.consts.append(special[(i // 4) % len(special)])
            else:
                self.consts.append(d2b(i * 1.5 - 3.25))
        self.stack = [d2b(100.0 + i) for i in range(32)]
        self.upvals = [(0xffffffff, d2b(7.75)),   # closed
                       (0xffffffff, d2b(8.75)),
                       (3, 0),                     # open -> stack[3]
                       (11, 0),                    # open -> stack[11]
                       (0xffffffff, d2b(9.75)),
                       (2, 0),
                       (0xffffffff, d2b(10.75)),
                       (7, 0)]
        self._base_a = (ctypes.c_uint64 * 1024)(*self.base)
        self._consts_a = (ctypes.c_uint64 * 256)(*self.consts)
        self._stack_a = (ctypes.c_uint64 * 32)(*self.stack)
        # Closure: [24]=p, [32]=upvals
        self._clo = (ctypes.c_uint64 * 8)()
        # Proto: [24]=insns, [48]=consts
        self._proto = (ctypes.c_uint64 * 16)()
        self._proto[6] = ctypes.addressof(self._consts_a)   # P_consts = 48
        self._clo[3] = ctypes.addressof(self._proto)        # C_p = 24
        self._uv = (ctypes.c_uint64 * 64)()  # 8 upvals, 8 words each
        ups = []
        for k, (slot, val) in enumerate(self.upvals):
            a = ctypes.addressof(self._uv) + k * 64
            arr = (ctypes.c_uint64 * 8).from_address(a)
            arr[3] = slot   # UV_slot = 24
            arr[4] = val    # UV_val = 32
            ups.append(a)
        self._uparr = (ctypes.c_uint64 * 8)(*ups)
        self._clo[4] = ctypes.addressof(self._uparr)        # C_upvals = 32

    def args(self, word, pc):
        return (ctypes.addressof(self._base_a), word, pc,
                ctypes.addressof(self._clo), ctypes.addressof(self._stack_a), 0)

    def read_base(self):
        return list(self._base_a)

# SIGSEGV guard: candidates may run off the rails; a fault must reject
# the mutant, not kill the search. Built once from scripts/segv_guard.c.
def _build_guard():
    here = os.path.abspath(os.path.dirname(__file__))
    src = os.path.join(here, 'segv_guard.c')
    so = os.path.join(here, 'segv_guard.so')
    if not os.path.exists(so) or os.path.getmtime(src) > os.path.getmtime(so):
        subprocess.run(['gcc', '-O2', '-shared', '-fPIC', '-o', so, src],
                       check=True, capture_output=True)
    return ctypes.CDLL(so)

_GUARD = _build_guard()
_GUARD.guarded_call.restype = ctypes.c_uint64
_GUARD.guarded_call.argtypes = [ctypes.c_void_p] + [ctypes.c_void_p] * 6 + [
    ctypes.POINTER(ctypes.c_uint32)]
_fault = ctypes.c_uint32(0)
def run_case(page, vm, word, pc):
    a = vm.args(word, pc)   # (base, word, pc, clo, stack, 0)
    r = _GUARD.guarded_call(page.addr, a[0], word, a[2], a[3], a[4], a[5],
                            ctypes.byref(_fault))
    if _fault.value:
        return SLOW  # treat fault like a slow-path marker => mismatch
    return r

# per-handler case generators --------------------------------------------

def cases_move(rng, n=None):
    if n is None:  # exhaustive
        for a in range(256):
            for b in range(512):
                yield (a << 18) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield rng.getrandbits(32)

def cases_loadk(rng, n=None):
    if n is None:
        for a in range(256):
            for bx in range(256):
                yield (a << 18) | bx | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            a = rng.randrange(256)
            bx = rng.randrange(256)
            yield (a << 18) | bx | (rng.getrandbits(6) << 26)

def cases_loadbool(rng, n=None):
    if n is None:
        for a in range(0, 256, 5):
            for b in range(0, 512, 7):
                for c in (0, 1, 2, 257):
                    yield (a << 18) | (c << 9) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            a = rng.randrange(256)
            yield (a << 18) | (rng.getrandbits(18))

def cases_loadnil(rng, n=None):
    if n is None:
        for a in range(256):
            for b in range(32):
                yield (a << 18) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield rng.getrandbits(32)

def cases_getupval(rng, n=None):
    # B is bounded by the proto's nupvals (verifier); FakeVM has 8
    if n is None:
        for a in range(0, 256, 3):
            for b in range(8):
                yield (a << 18) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield (rng.randrange(256) << 18) | rng.randrange(8) \
                | (rng.getrandbits(5) << 26)

def cases_jmp(rng, n=None):
    # valid domain: the verifier bounds sBx so pc+sBx lands inside the
    # proto; test the full 18-bit field though (kernels do wraparound
    # arithmetic) — oracle compares pc mod 2^64
    if n is None:
        for off in range(0, 0x40000, 5):
            yield off | (rng.getrandbits(5) << 26)
        for off in range(0x3ffff, 0x3ff00, -5):
            yield off | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield rng.getrandbits(32)

def cases_unm(rng, n=None):
    pool = [0.0, -0.0, 1.0, -1.0, 1e308, -1e308, 5e-324, -5e-324,
                0.1, -0.1, 123456.789, -9876.54321, 3.0, 0.5]
    if n is None:
        for a in range(256):
            for b in range(512):
                if isnum(VM.base[b]):
                    yield (a << 18) | b | (rng.getrandbits(5) << 26)
                else:  # non-num operand: slow guard must fire
                    yield (a << 18) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield rng.getrandbits(32)

def cases_not(rng, n=None):
    if n is None:
        for a in range(0, 256, 5):
            for b in range(0, 512, 5):
                yield (a << 18) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield rng.getrandbits(32)

def cases_add(rng, n=None):
    if n is None:
        for a in range(0, 256, 7):
            for b in range(0, 512, 11):
                for c in (0, 1, 257, 300):
                    yield (a << 18) | (c << 9) | b | (rng.getrandbits(5) << 26)
    else:
        for _ in range(n):
            yield rng.getrandbits(32)

# ---------------------------------------------------------------- differential

def diff_test(page, vm, words, oracle, pc=0x1000):
    """Returns (ok, n_run). Oracle: fn(base, w[, extras]) -> (out|'SLOW', npc)."""
    base0 = list(vm.base)
    for w in words:
        # reset memory each case (self-modifying aliasing safety)
        vm._base_a[:] = base0
        res = oracle(base0, w)
        want_mem, want_pc = res
        got_pc = run_case(page, vm, w, pc)
        if want_mem == 'SLOW':
            if got_pc != SLOW:
                return False, w
            continue
        if got_pc == SLOW:
            return False, w
        # pc equality modulo 2^64 (JMP sBx wraps for out-of-proto words)
        if want_pc is not None \
           and (got_pc - want_pc) % (1 << 64) != 0:
            return False, w
        got_mem = vm.read_base()
        if want_mem is not None and got_mem != want_mem:
            return False, w
    return True, None

# ---------------------------------------------------------------- mutation

R32 = ['eax', 'ecx', 'edx', 'r8d', 'r9d', 'r10d']
R64 = ['rax', 'rcx', 'rdx', 'r8', 'r9', 'r10']
IDX64 = ['rcx', 'rdx', 'r8', 'r9', 'r10', 'rax']
MASKS = [0xff, 0x1ff, 0x3ffff, 0x3fe00, 0xffff, 0x1f, 0x3f, 0x7f, 0x7ff]

TEMPLATES = [
    'mov {r}, eax', 'mov {r}, {r2}', 'movzx {r}, al', 'movzx {r}, ax',
    'movzx {r64}, al', 'ror eax, {n}', 'rol eax, {n}',
    'shr {r}, {n}', 'shl {r}, {n}', 'and {r}, {m}', 'or {r}, {m}',
    'xor {r}, {r2}', 'lea r13, [r13+{r64}*4]', 'movsxd {r64}, {r}',
    'mov {r64}, [r12+{i64}*8]', 'mov [r12+{i64}*8], {r64}',
    'mov {r64}, [r11+24]', 'mov {r64}, [r11+32]', 'nop',
    'mov {r64}, {r64b}', 'add {r}, {m}', 'sub {r}, {m}',
    'test {r}, {m}', 'cmp {r}, {m}', 'xchg {r}, {r2}',
]

def rand_template(rng):
    t = rng.choice(TEMPLATES)
    return t.format(r=rng.choice(R32), r2=rng.choice(R32),
                    r64=rng.choice(R64), r64b=rng.choice(R64),
                    i64=rng.choice(IDX64), n=rng.randrange(1, 25),
                    m=rng.choice(MASKS))

def is_instr(l):
    s = l.strip()
    return bool(s) and not s.endswith(':') and not s.startswith(('/*', '*', '//', '#'))

def mutate(body, rng):
    b = list(body)
    idx = [i for i, l in enumerate(b) if is_instr(l)]
    if not idx:
        return b
    op = rng.randrange(6)
    i = rng.choice(idx)
    if op == 0 and len(idx) > 1:            # delete
        del b[i]
    elif op == 1:                            # duplicate
        b.insert(i + 1, b[i])
    elif op == 2:                            # replace with vocab
        b[i] = '    ' + rand_template(rng)
    elif op == 3 and i + 1 < len(b):         # swap adjacent
        j = i + 1
        while j < len(b) and not is_instr(b[j]):
            j += 1
        if j < len(b) and is_instr(b[j]):
            b[i], b[j] = b[j], b[i]
    elif op == 4:                            # insert
        b.insert(i, '    ' + rand_template(rng))
    else:                                    # operand mutation
        l = b[i]
        regs = re.findall(r'\b(eax|ecx|edx|r8d|r9d|r10d|rax|rcx|rdx|r8|r9|r10)\b', l)
        if regs:
            r = rng.choice(regs)
            pool = R32 if r in R32 else R64
            l = re.sub(r'\b' + re.escape(r) + r'\b', rng.choice(pool), l, count=1)
        else:
            mm = re.findall(r'0x[0-9a-fA-F]+', l)
            if mm:
                l = l.replace(mm[0], hex(rng.choice(MASKS)), 1)
        b[i] = l
    return b

# ---------------------------------------------------------------- seeds

def seed_ror_move():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x1ff',
        '    ror     eax, 18',
        '    movzx   ecx, al',
        '    mov     r8, [r12 + rdx*8]',
        '    mov     [r12 + rcx*8], r8',
    ]

def seed_ror_loadk():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x3ffff',
        '    ror     eax, 18',
        '    movzx   ecx, al',
        '    mov     r9, [r11 + C_p]',
        '    mov     r8, [r9 + P_consts]',
        '    mov     r8, [r8 + rdx*8]',
        '    mov     [r12 + rcx*8], r8',
    ]

def seed_ror_loadbool():
    # B via mask copy, C via ror9+movzx+mask, A via shr9+movzx
    return [
        '    mov     r8d, eax',
        '    and     r8d, 0x1ff',
        '    ror     eax, 9',
        '    movzx   edx, ax',
        '    and     edx, 0x1ff',
        '    shr     eax, 9',
        '    movzx   ecx, al',
        '    mov     r9, 0x7ff9000000000000',
        '    test    r8d, r8d',
        '    jz      1f',
        '    mov     r9, 0x7ffa000000000000',
        '1:',
        '    mov     [r12 + rcx*8], r9',
        '    test    edx, edx',
        '    jz      k_exit',
        '    add     r13, 4',
    ]

def seed_ror_loadnil():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x1ff',
        '    ror     eax, 18',
        '    movzx   ecx, al',
        '    add     edx, ecx',
        '    mov     r9, 0x7ff8000000000000',
        '.Lnil_loop:',
        '    mov     [r12 + rcx*8], r9',
        '    cmp     ecx, edx',
        '    jae     k_exit',
        '    inc     ecx',
        '    jmp     .Lnil_loop',
    ]

def seed_ror_getupval():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x1ff',
        '    ror     eax, 18',
        '    movzx   ecx, al',
        '    mov     r9, [r11 + C_upvals]',
        '    mov     r9, [r9 + rdx*8]',
        '    mov     eax, dword ptr [r9 + UV_slot]',
        '    cmp     eax, 0xffffffff',
        '    je      1f',
        '    mov     rdx, r14',
        '    mov     rax, [rdx + rax*8]',
        '    jmp     2f',
        '1:',
        '    mov     rax, [r9 + UV_val]',
        '2:',
        '    mov     [r12 + rcx*8], rax',
    ]

def seed_ror_unm():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x1ff',
        '    ror     eax, 18',
        '    movzx   ecx, al',
        '    mov     rdx, [r12 + rdx*8]',
        '    mov     r10, rdx',
        '    shr     r10, 32',
        '    xor     r10d, 0x80000000',
        '    cmp     r10d, 0xFFF80000',
        '    jae     k_slow',
        '    movq    xmm0, rdx',
        '    xorps   xmm0, [rip + .Lsign]',
        '    movq    rdx, xmm0',
        '    mov     r10, rdx',
        '    shr     r10, 32',
        '    xor     r10d, 0x80000000',
        '    cmp     r10d, 0xFFF80000',
        '    jb      8f',
        '    mov     rdx, 0xfff8000000000000',
        '8:',
        '    mov     [r12 + rcx*8], rdx',
    ]

def seed_ror_not():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x1ff',
        '    ror     eax, 18',
        '    movzx   ecx, al',
        '    mov     rdx, [r12 + rdx*8]',
        '    mov     r9, 0x7ff9000000000000',
        '    mov     r8, 0x7ff8000000000000',
        '    cmp     rdx, r8',
        '    je      1f',
        '    mov     r8, 0x7ff9000000000000',
        '    cmp     rdx, r8',
        '    jne     2f',
        '1:',
        '    mov     r9, 0x7ffa000000000000',
        '2:',
        '    mov     [r12 + rcx*8], r9',
    ]

def seed_ror_add():
    return [
        '    mov     edx, eax',
        '    and     edx, 0x1ff',
        '    ror     eax, 9',
        '    movzx   r8d, ax',
        '    and     r8d, 0x1ff',
        '    shr     eax, 9',
        '    movzx   ecx, al',
        '    test    edx, 0x100',
        '    jz      1f',
        '    mov     r9, [r11 + C_p]',
        '    mov     r9, [r9 + P_consts]',
        '    and     edx, 0xff',
        '    mov     rdx, [r9 + rdx*8]',
        '    jmp     5f',
        '1:',
        '    mov     rdx, [r12 + rdx*8]',
        '5:',
        '    test    r8d, 0x100',
        '    jz      6f',
        '    mov     r9, [r11 + C_p]',
        '    mov     r9, [r9 + P_consts]',
        '    mov     r8, [r9 + r8*8 - 0x800]',
        '    jmp     7f',
        '6:',
        '    mov     r8, [r12 + r8*8]',
        '7:',
        '    mov     r10, rdx',
        '    shr     r10, 32',
        '    xor     r10d, 0x80000000',
        '    cmp     r10d, 0xFFF80000',
        '    jae     k_slow',
        '    mov     r10, r8',
        '    shr     r10, 32',
        '    xor     r10d, 0x80000000',
        '    cmp     r10d, 0xFFF80000',
        '    jae     k_slow',
        '    movq    xmm0, rdx',
        '    movq    xmm1, r8',
        '    addsd   xmm0, xmm1',
        '    movq    rdx, xmm0',
        '    mov     r10, rdx',
        '    shr     r10, 32',
        '    xor     r10d, 0x80000000',
        '    cmp     r10d, 0xFFF80000',
        '    jb      8f',
        '    mov     rdx, 0xfff8000000000000',
        '8:',
        '    mov     [r12 + rcx*8], rdx',
    ]

SEEDS = {
    '.Lh_MOVE': seed_ror_move,
    '.Lh_LOADK': seed_ror_loadk,
    '.Lh_LOADBOOL': seed_ror_loadbool,
    '.Lh_LOADNIL': seed_ror_loadnil,
    '.Lh_GETUPVAL': seed_ror_getupval,
    '.Lh_UNM': seed_ror_unm,
    '.Lh_NOT': seed_ror_not,
    'ADD': seed_ror_add,
}

# ---------------------------------------------------------------- driver

HANDLERS = {
    '.Lh_MOVE':    (cases_move,    oracle_move),
    '.Lh_LOADK':   (cases_loadk,  oracle_loadk),
    '.Lh_LOADBOOL':(cases_loadbool, oracle_loadbool),
    '.Lh_LOADNIL': (cases_loadnil, oracle_loadnil),
    '.Lh_GETUPVAL':(cases_getupval, oracle_getupval),
    '.Lh_JMP':     (cases_jmp,     oracle_jmp),
    '.Lh_UNM':     (cases_unm,     oracle_unm),
    '.Lh_NOT':     (cases_not,     oracle_not),
    'ADD':         (cases_add,     oracle_add),
}

def kernelize(body_lines):
    """Rewrite label refs; ensure the body ends by branching to k_exit
    (handler bodies from the file end with `jmp .Ldispatch`; seeds and
    mutants may not — fall-through must exit, not hit k_slow)."""
    b = []
    for l in body_lines:
        l = l.replace('.Ldispatch', 'k_exit').replace('.Lslow', 'k_slow')
        b.append(l)
    # find last real instruction
    last = None
    for i in range(len(b) - 1, -1, -1):
        if is_instr(b[i]):
            last = i
            break
    if last is not None:
        l = b[last].strip()
        if not re.match(r'\b(jmp|ret|jae|jb|jbe|ja|je|jne|jz|jnz|js|jns|jp|jnp)\b', l):
            b.insert(last + 1, '    jmp     k_exit')
    return b

def quick_words(rng, hname, n=240):
    gen = HANDLERS[hname][0]
    return list(gen(rng, n))

def full_words(rng, hname):
    gen = HANDLERS[hname][0]
    return list(gen(rng, None))

def try_body(body, hname, rng, vm, quick=True):
    """Returns (page, None) if body passes, else (None, err)."""
    kb = kernelize(body)
    if not loop_safe(kb):
        return None, 'loop-hazard'
    if ins_count(kb) > 60:
        return None, 'too-long'
    code, err = assemble_kernel(kb)
    if code is None:
        return None, err[:80]
    page = Page(code)
    words = quick_words(rng, hname) if quick else full_words(rng, hname)
    oracle = HANDLERS[hname][1]
    # extra oracle args
    if hname == '.Lh_GETUPVAL':
        base_or = lambda b, w: oracle(b, w, vm.upvals, vm.stack)
    elif hname in ('.Lh_LOADK', 'ADD'):
        base_or = lambda b, w: oracle(b, w, vm.consts)
    else:
        base_or = oracle
    ok, bad = diff_test(page, vm, words, base_or)
    if not ok:
        return None, f'mismatch w={bad:#x}'
    return page, None

def main():
    rng = random.Random(0x570EE)
    global VM
    VM = FakeVM()
    vm = VM
    lines, handlers = extract_handlers()
    print(f'extracted {len(handlers)} handlers from interp.S')
    results = {}
    only = os.environ.get('HANDLER')   # comma-separated filter
    todo = [h for h in HANDLERS if not only or h in only.split(',')]
    for hname in todo:
        gen, oracle = HANDLERS[hname]
        if hname == 'ADD':
            orig = instantiate_arith()
        else:
            s, e = handlers[hname]
            orig = lines[s:e]
        body = kernelize(orig)
        c0 = ins_count(body)
        page, err = try_body(orig, hname, rng, vm, quick=False)
        if page is None:
            print(f'{hname}: CURRENT HANDLER FAILS ORACLE: {err}')
            return 1
        print(f'{hname}: current {c0} insns — oracle-equivalent (full sweep) OK')

        # search: seeds + mutations
        best = (c0, [l for l in body])
        archive = {c0: best[1]}
        seedfn = SEEDS.get(hname)
        if seedfn:
            sd = kernelize(seedfn())
            code, err = assemble_kernel(sd)
            if code:
                p2 = Page(code)
                words = quick_words(rng, hname)
                o = oracle
                if hname == '.Lh_GETUPVAL':
                    o = lambda b, w: oracle(b, w, vm.upvals, vm.stack)
                elif hname in ('.Lh_LOADK', 'ADD'):
                    o = lambda b, w: oracle(b, w, vm.consts)
                ok, bad = diff_test(p2, vm, words, o)
                if ok:
                    ok, bad = diff_test(p2, vm, full_words(rng, hname), o)
                if ok:
                    cc = ins_count(sd)
                    print(f'  seed: {cc} insns — equivalent')
                    if cc < best[0]:
                        best = (cc, sd)
                        archive[cc] = sd
                else:
                    print(f'  seed REJECTED: mismatch w={bad:#x}')
            else:
                print(f'  seed assemble fail: {err[:60]}')

        cur = best[1]
        iters = int(os.environ.get("ITERS", "400"))
        for it in range(iters):
            if os.environ.get('TRACE') and it % 20 == 0:
                print(f'  ..iter {it}/{iters}', flush=True)
            base_list = cur if rng.random() < 0.7 else rng.choice(list(archive.values()))
            cand = mutate([l for l in base_list], rng)
            page, err = try_body(cand, hname, rng, vm, quick=True)
            if page is None:
                continue
            kb = kernelize(cand)
            cc = ins_count(kb)
            if cc < best[0]:
                # full sweep before promoting
                page2, err2 = try_body(cand, hname, rng, vm, quick=False)
                if page2 is None:
                    continue
                best = (cc, kb)
                archive[cc] = kb
                cur = kb
                print(f'  [{it}] improved -> {cc} insns')
            elif cc == best[0] and rng.random() < 0.35 and cc not in archive:
                # plateau diversity: quick sweep suffices (full sweep of
                # e.g. MOVE is 131k words = ~20s; not worth it here)
                archive[cc] = kb
                cur = kb
        results[hname] = (c0, best[0], best[1])
        print(f'{hname}: {c0} -> {best[0]} insns')

    # summary + dump winners
    print('\n==== summary ====')
    wins = {}
    for h, (c0, c1, body) in results.items():
        d = c0 - c1
        print(f'{h:16s} {c0:3d} -> {c1:3d}  ({d:+d})')
        if d > 0:
            wins[h] = body
    if wins:
        out = os.environ.get('WINNERS', '/tmp/stoke_winners.txt')
        with open(out, 'w') as f:
            for h, b in wins.items():
                f.write(f'== {h} ==\n')
                f.write('\n'.join(b) + '\n')
        print(f'winners written to {out}')
    else:
        print('no handler beat the file code')
    return 0

if __name__ == '__main__':
    sys.exit(main())
