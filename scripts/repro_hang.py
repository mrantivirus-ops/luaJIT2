import sys, random, time
sys.path.insert(0, 'scripts')
import stoke_asm as s

rng = random.Random(0x570EE)
vm = s.VM = s.FakeVM()
lines, handlers = s.extract_handlers()
hname = '.Lh_LOADNIL'
cur = s.kernelize(lines[handlers[hname][0]:handlers[hname][1]])
for it in range(3):
    cand = s.mutate([l for l in cur], rng)
    kb = s.kernelize(cand)
    if it == 1:
        print('--- hanging candidate body ---')
        print('\n'.join(kb))
        print('--- end body ---', flush=True)
    page, err = s.try_body(cand, hname, rng, vm, quick=True)
    print(f'iter {it}: {"OK" if page else (err or "none")[:50]}', flush=True)
    cur = cand
print('done')
