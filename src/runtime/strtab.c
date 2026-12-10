#include "ljx.h"
#include <string.h>

/* per-state string intern table: open addressing over a power-of-two slot
 * array; interned String objects carry their cached hash.  The runtime seed
 * is fixed for now; per-state randomized seeding belongs to the runtime
 * state init.  Strings are not freed until the collector exists. */

typedef struct StrTab {
    String **slots;
    uint32_t mask;   /* slot count - 1, 0 when empty */
    uint32_t used;
} StrTab;

/* address-derived entropy makes the seed per state; a random source
 * belongs to the runtime state init */
static uint64_t seed_mix(uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 29;
    return x;
}

static uint64_t str_hash_seed(lua_State *L, const char *p, uint32_t len) {
    uint64_t h = 0x9E3779B97F4A7C15ULL ^ seed_mix((uint64_t)(uintptr_t)L);
    uint32_t i = 0;
    for (; i + 8 <= len; i += 8) {
        uint64_t w;
        memcpy(&w, p + i, 8);
        h = (h ^ w) * 0x100000001B3ULL;
        h ^= h >> 29;
    }
    for (; i < len; i++) {
        h ^= (uint64_t)(unsigned char)p[i];
        h *= 0x100000001B3ULL;
    }
    h ^= (uint64_t)len;
    h *= 0xFF51AFD7ED558CCDULL;
    h ^= h >> 32;
    return h;
}

static uint64_t str_hash(lua_State *L, const char *p, uint32_t len) {
    return str_hash_seed(L, p, len);
}

static void strtab_grow(StrTab *t) {
    uint32_t oldn = t->slots == NULL ? 0 : t->mask + 1;
    uint32_t ncap = oldn * 2;
    if (ncap < 64) { ncap = 64; }
    String **ns = (String **)ljx_mem_alloc((size_t)ncap * sizeof(String *));
    for (uint32_t i = 0; i < oldn; i++) {
        String *s = t->slots[i];
        if (s == NULL) { continue; }
        uint32_t j = s->hash & (ncap - 1);
        while (ns[j] != NULL) { j = (j + 1) & (ncap - 1); }
        ns[j] = s;
    }
    if (t->slots != NULL) {
        ljx_mem_free(t->slots, (size_t)oldn * sizeof(String *));
    }
    t->slots = ns;
    t->mask = ncap - 1;
}

String *ljx_str_new(lua_State *L, const char *p, uint32_t len) {
    StrTab *t = (StrTab *)L->strtab;
    if (t == NULL) {
        t = (StrTab *)ljx_mem_alloc(sizeof(StrTab));
        L->strtab = t;
    }
    uint64_t h = str_hash(L, p, len);
    uint32_t hash = (uint32_t)(h >> 32) ^ (uint32_t)h;
    if (t->mask != 0) {
        uint32_t i = hash & t->mask;
        for (;;) {
            String *s = t->slots[i];
            if (s == NULL) { break; }
            if (s->hash == hash && s->len == len && memcmp(s->data, p, len) == 0) {
                return s;
            }
            i = (i + 1) & t->mask;
        }
    }
    if ((uint64_t)(t->used + 1) * 2 > (uint64_t)(t->mask + 1)) {
        strtab_grow(t);
    }
    String *s = (String *)ljx_mem_alloc(sizeof(String));
    s->g.type = GO_STR;
    s->g.size = 0; /* filled by the collector when it owns lifetimes */
    s->hash = hash;
    s->len = len;
    s->data = (char *)ljx_mem_alloc((size_t)len + 1);
    if (len > 0) { memcpy(s->data, p, len); }
    s->data[len] = '\0';
    uint32_t i = hash & t->mask;
    while (t->slots[i] != NULL) { i = (i + 1) & t->mask; }
    t->slots[i] = s;
    t->used++;
    return s;
}
