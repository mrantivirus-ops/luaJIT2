import sys, time
sys.path.insert(0, 'scripts')
import stoke_asm as s

# kernel that loops forever
body = ['1:', 'jmp 1b']
code, err = s.assemble_kernel(body, tag='inf')
print('assemble:', err if code is None else 'ok')
page = s.Page(code)
vm = s.VM = s.FakeVM()
t0 = time.time()
r = s.run_case(page, vm, 0, 0x1000)
t1 = time.time()
print(f'returned r={hex(r)} after {t1-t0:.3f}s (SLOW={hex(s.SLOW)})')

# second wave: fault then re-call infinite loop to test alarm re-arm
for i in range(3):
    t0 = time.time()
    r = s.run_case(page, vm, 0, 0x1000)
    print(f'call {i}: r={hex(r)} after {time.time()-t0:.3f}s', flush=True)

# and a normal kernel after faults
code2, _ = s.assemble_kernel(['mov rax, r13'], tag='n2')
p2 = s.Page(code2)
t0 = time.time()
r = s.run_case(p2, vm, 0, 0x1000)
print(f'normal kernel after faults: r={hex(r)} after {time.time()-t0:.3f}s', flush=True)
