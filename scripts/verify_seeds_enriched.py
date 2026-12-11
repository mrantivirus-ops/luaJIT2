import sys, random
sys.path.insert(0, 'scripts')
import stoke_asm as s

rng = random.Random(0x570EE)
vm = s.VM = s.FakeVM()

# re-verify all seeds on the enriched domain (guards, NaN, falsy, ptr tags)
seeds = {
    '.Lh_MOVE': s.seed_ror_move,
    '.Lh_LOADK': s.seed_ror_loadk,
    '.Lh_LOADBOOL': s.seed_ror_loadbool,
    '.Lh_LOADNIL': s.seed_ror_loadnil,
    '.Lh_GETUPVAL': s.seed_ror_getupval,
    '.Lh_UNM': s.seed_ror_unm,
    '.Lh_NOT': s.seed_ror_not,
    'ADD': s.seed_ror_add,
}
for h, fn in seeds.items():
    page, err = s.try_body(fn(), h, rng, vm, quick=False)
    print(f'seed {h}: {"EQUIV (full sweep, enriched domain)" if page else f"REJECTED: {err}"}',
          flush=True)
