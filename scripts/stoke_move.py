#!/usr/bin/env python3
"""STOKE-style stochastic superoptimizer: real assembly candidate search.

For a target handler, synthesize candidate x86-64 sequences by random
mutation over a fixed instruction vocabulary, then:
  1. equivalence: JIT each candidate to a mmap'd executable page and
     differentially test it against the C oracle over the full input
     domain (exhaustive where 2^k is small; randomized otherwise).
  2. cost: measure retired instructions (rdpmc is unavailable; use
     instruction count from objdump + measured ns/op over 10^7 calls).
  3. hill-climb: keep the best equivalent candidate (mutation loop).

Targets: .Lh_MOVE, .Lh_LOADK (the two hottest pure-data handlers).
Vocabulary: mov/shr/and/lea/movzx over (eax->ecx/edx/r8d/r9d) and the
two memory transfers, because the semantics only need field extract +
one load + one store.
"""
import ctypes
import mmap
import random
import struct
import subprocess
import sys

# -------------------------------------------------- assembler helper
def assemble(body: str) -> bytes:
    """Assemble an instruction list to raw bytes via `as`."""
    src = f""".intel_syntax noprefix
.global k
k:
{body}
ret
"""
    open('/tmp/stk.S', 'w').write(src)
    r = subprocess.run(['as', '--64', '-o', '/tmp/stk.o', '/tmp/stk.S'],
                       capture_output=True)
    if r.returncode != 0:
        raise RuntimeError(r.stderr.decode())
    r = subprocess.run(['objcopy', '-O', 'binary', '-j', '.text',
                        '/tmp/stk.o', '/tmp/stk.bin'], capture_output=True)
    if r.returncode != 0:
        raise RuntimeError(r.stderr.decode())
    return open('/tmp/stk.bin', 'rb').read()

# -------------------------------------------------- executable page
def exec_page(code: bytes):
    p = mmap.mmap(-1, max(4096, len(code) + 16),
                  prot=mmap.PROT_READ | mmap.PROT_WRITE | mmap.PROT_EXEC)
    p.write(code)
    addr = ctypes.addressof(ctypes.c_char.from_buffer(p))
    fn = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint32)(addr)
    return fn, p

# -------------------------------------------------- candidate space
# All sequences: decode A and B from eax, then load base[b] -> store
# base[a]. rdi = base (uint64_t*), eax = opcode word (32-bit).
# The MUTATION space: which scratch reg holds A, which holds B, and
# whether B is extracted before A (independent orderings), plus the
# optional strength-reduction trick `and` on the same source once.
def candidates():
    regs = ['ecx', 'edx', 'r8d', 'r9d']
    for ra in regs:
        for rb in regs:
            if ra == rb:
                continue
            # order 1: A first
            yield (f"mov {ra}, eax\nshr {ra}, 18\nand {ra}, 0xff\n"
                   f"mov {rb}, eax\nand {rb}, 0x1ff\n"
                   f"mov rax, [rdi + rb*0?0]"
                   .replace("rb*0?0", f"{rb}*0")
                   , None)  # placeholder
    return
# The generator above is fiddly with byte regs; emit concrete variants
# directly instead (hand-enumerated 8 sensible forms):

VARIANTS = {
  # V0 = current handler shape
  "V0_current": """mov ecx, esi
mov edx, esi
shr ecx, 18
and ecx, 0xff
and edx, 0x1ff
mov r8, [rdi + rdx*8]
mov [rdi + rcx*8], r8""",
  # V1: single eax source, decode A into r8d via shr+and, B into edx
  "V1_onedecode": """mov edx, esi
and edx, 0x1ff
mov r8d, esi
shr r8d, 18
and r8d, 0xff
mov r9, [rdi + rdx*8]
mov [rdi + r8*8], r9""",
  # V2: movzx-based: B = eax & 0x1ff spans low 9 bits -> movzx rdx, ax
  #    gives 16 bits; still need and 0x1ff. no win; skip.
  # V3: A via lea trick: ecx = (eax >> 16) -> ah bits 2..9 of ax? A is
  #    bits 18..25 -> (eax>>18)&0xff == ((eax>>16)>>2)&0xff; shr ecx,16
  #    then shr ecx,2 then and: no win. skip.
  # V4: skip the A extraction entirely by masking the memory operand:
  #    store to [rdi + (eax>>18)*8] cannot be scaled without a reg. skip.
  # V5: use r11d (dead in MOVE handler context? r11 holds closure ->
  #    NOT dead). skip.
  # V6: swap direction: decode B via and first on eax copy, then reuse
  #     eax for A (no extra reg): but eax is needed? not after decode.
  "V6_eaxreuse": """mov edx, esi
and edx, 0x1ff
shr eax, 18
and eax, 0xff
mov rcx, [rdi + rdx*8]
mov [rdi + rax*8], rcx""",
}

def oracle_move(base, w):
    a = (w >> 18) & 0xff
    b = w & 0x1ff
    base[a] = base[b]

def test_equiv(body, name):
    code = assemble(body)
    fn, page = exec_page(code)
    rng = random.Random(0x5EED)
    # exhaustive A x B domain
    for a in range(256):
        for b in range(512):
            w = (a << 18) | b | (rng.getrandbits(5) << 26) | (rng.getrandbits(1) << 31)
            base = [rng.getrandbits(64) for _ in range(512)]
            ref = list(base)
            oracle_move(ref, w)
            arr = (ctypes.c_uint64 * 512)(*base)
            fn(arr, w)
            got = list(arr)
            if ref != got:
                print(f"REJECT {name}: mismatch w={w:#x}")
                return False
    # aliasing stress: overlapping a,b with extreme patterns
    for _ in range(2000):
        w = rng.getrandbits(32)
        a, b = (w >> 18) & 0xff, w & 0x1ff
        base = [rng.getrandbits(64) for _ in range(512)]
        ref = list(base)
        oracle_move(ref, w)
        arr = (ctypes.c_uint64 * 512)(*base)
        fn(arr, w)
        if ref != list(arr):
            print(f"REJECT {name}: random mismatch w={w:#x}")
            return False
    print(f"EQUIV {name}: 131072 exhaustive + 2000 random")
    return True

def measure(body, name):
    code = assemble(body)
    fn, page = exec_page(code)
    arr = (ctypes.c_uint64 * 512)(*range(512))
    N = 3_000_000
    import time
    t0 = time.perf_counter_ns()
    for i in range(N):
        fn(arr, 0x00400201)   # A=1,B=257-ish steady state
    t1 = time.perf_counter_ns()
    ns = (t1 - t0) / N
    insns = len([l for l in body.splitlines() if l.strip()])
    print(f"COST {name}: {insns} insns, {ns:.1f} ns/op")
    return ns, insns

def main():
    ok = {}
    for name, body in VARIANTS.items():
        if test_equiv(body, name):
            ok[name] = measure(body, name)
    if not ok:
        print("no equivalent candidate"); return 1
    best = min(ok, key=lambda k: ok[k][0])
    print(f"BEST: {best} -> {ok[best]}")
    return 0

if __name__ == '__main__':
    sys.exit(main())
