import sys, random, time
sys.path.insert(0, 'scripts')
import stoke_asm as s

rng = random.Random(0x570EE)
vm = s.VM = s.FakeVM()
lines, handlers = s.extract_handlers()
for h, (gen, orac) in s.HANDLERS.items():
    if h == 'ADD':
        body = s.instantiate_arith()
    else:
        body = lines[handlers[h][0]:handlers[h][1]]
    words = s.full_words(rng, h)
    t0 = time.time()
    page, err = s.try_body(body, h, rng, vm, quick=False)
    t1 = time.time()
    print(f'{h}: {len(words)} words, full sweep {t1-t0:.1f}s {"OK" if page else err}', flush=True)
