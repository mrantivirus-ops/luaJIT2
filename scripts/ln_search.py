import sys, random, time
sys.path.insert(0, 'scripts')
import stoke_asm as s

rng = random.Random(0x570EE)
vm = s.VM = s.FakeVM()
lines, handlers = s.extract_handlers()
hname = '.Lh_LOADNIL'
body = lines[handlers[hname][0]:handlers[hname][1]]
page, err = s.try_body(body, hname, rng, vm, quick=False)
print('current:', 'OK' if page else err, flush=True)

cur = s.kernelize(s.seed_ror_loadnil())
print('seed len', s.ins_count(cur), flush=True)

archive = {s.ins_count(cur): cur}
best = (s.ins_count(cur), cur)
for it in range(50):
    base_list = cur if rng.random() < 0.7 else rng.choice(list(archive.values()))
    cand = s.mutate([l for l in base_list], rng)
    t0 = time.time()
    page, err = s.try_body(cand, hname, rng, vm, quick=True)
    t1 = time.time()
    if page is None:
        if t1 - t0 > 1.0:
            print(f'[{it}] SLOW reject {t1-t0:.1f}s: {err[:40]}', flush=True)
        cur = base_list if rng.random() < 0.5 else cur
        continue
    kb = s.kernelize(cand)
    cc = s.ins_count(kb)
    if cc < best[0]:
        page2, err2 = s.try_body(cand, hname, rng, vm, quick=False)
        if page2 is None:
            print(f'[{it}] full-sweep reject: {err2[:40]}', flush=True)
            continue
        best = (cc, kb)
        archive[cc] = kb
        cur = kb
        print(f'[{it}] improved -> {cc}', flush=True)
print('best', best[0], flush=True)
