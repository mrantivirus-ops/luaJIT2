import sys, random, time
sys.path.insert(0, 'scripts')
import stoke_asm as s

rng = random.Random(0x570EE)
vm = s.VM = s.FakeVM()
lines, handlers = s.extract_handlers()
hname = '.Lh_LOADNIL'
cur = s.kernelize(lines[handlers[hname][0]:handlers[hname][1]])

for it in range(8):
    cand = s.mutate([l for l in cur], rng)
    kb = s.kernelize(cand)
    code, err = s.assemble_kernel(kb, tag='prof')
    print(f'iter {it} assemble: {"ok" if code is not None else err[:60]}', flush=True)
    if code is None:
        cur = cand
        continue
    page = s.Page(code)
    words = s.quick_words(rng, hname)
    hung = False
    for j, w in enumerate(words):
        vm._base_a[:] = list(vm.base)
        r = s.run_case(page, vm, w, 0x1000)
        if j % 40 == 0:
            print(f'  word {j}/{len(words)} r={hex(r)}', flush=True)
    if not hung:
        print(f'  iter {it} all words done', flush=True)
    cur = cand
print('done')
