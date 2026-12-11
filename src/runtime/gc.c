#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Runtime object graph: allocation, mark-and-sweep collection, upvalue
 * open/close, and the base library installed into the globals table.
 *
 * Object model (LJX-ARCH-001 5.3): every GC object starts with the common
 * header; the collector walks L->all, marks live objects, and frees the
 * rest.  Threshold grows with live bytes.  The collector runs only at
 * allocation sites owned by this module, so every root is stable: the
 * globals table, the value stack, open upvalues, and the main proto.
 *
 * Layout constants are shared with the x86-64 interpreter through the
 * offset macros at the bottom of this file. */

/* ---- allocation ---- */

static void *gc_alloc(lua_State *L, size_t n) {
    if (n == 0) { n = 1; }
    GCobj *o = (GCobj *)ljx_mem_alloc(n);
    o->gnext = L->all;
    L->all = o;
    return o;
}

/* every GC allocation lands here after the object's size is known;
 * the object is not yet referenced from any root, so it is marked
 * live across the triggered collection (HPCS: allocation contracts) */
static void gc_account(lua_State *L, GCobj *o, uint32_t size) {
    o->size = size;
    L->bytes += size;
    if (L->bytes > L->threshold) {
        o->flags |= 1u;
        ljx_gc_collect(L);
        o->flags &= (uint32_t)~1u;
    }
}

/* ---- marking ----
 * Explicit worklist instead of recursion: deep object graphs (long
 * linked structures, deep trees) must not overflow the C stack
 * during collection (LJX-ARCH-001 13.5). */

typedef struct MarkNode {
    GCobj *obj;
    uint32_t phase; /* 0: pre-scan, 1: post-scan (children done) */
    uint32_t next_idx;
} MarkNode;

typedef struct MarkStack {
    MarkNode *v;
    uint32_t n;
    uint32_t cap;
} MarkStack;

static int mpush(MarkStack *ms, GCobj *o, uint32_t phase) {
    if (ms->n == ms->cap) {
        uint32_t nc = ms->cap ? ms->cap * 2 : 256;
        MarkNode *nv = (MarkNode *)ljx_mem_realloc(ms->v,
            (size_t)nc * sizeof(MarkNode));
        ms->v = nv;
        ms->cap = nc;
    }
    ms->v[ms->n].obj = o;
    ms->v[ms->n].phase = phase;
    ms->v[ms->n].next_idx = 0;
    ms->n++;
    return 0;
}

static void mark(lua_State *L, MarkStack *ms, Value v);

/* returns the scan position for the next call; the node array may be
 * reallocated during the scan, so no pointers into it are held.
 * Values that cannot reference GC objects (numbers, nil, booleans) are
 * filtered inline; only pointer-tagged values reach mark() */
static bool mark_maybe(lua_State *L, MarkStack *ms, Value v) {
    if (val_isnum(v) || v < (Value)0x7ffb000000000000ULL) { return false; }
    mark(L, ms, v);
    return true;
}

static uint32_t mark_table_children(lua_State *L, MarkStack *ms, Table *t,
                                    uint32_t idx) {
    (void)L;
    while (idx < t->asize) {
        Value av = t->array[idx];
        idx++;
        mark_maybe(L, ms, av);
    }
    if (t->hmask == 0) { return idx; }
    uint32_t hi = idx - t->asize;
    while (hi <= t->hmask) {
        if (t->ctrl[hi] != 0) {
            mark_maybe(L, ms, t->hkeys[hi]);
            mark_maybe(L, ms, t->hvals[hi]);
        }
        hi++;
        idx = t->asize + hi;
    }
    return idx;
}

static void mark(lua_State *L, MarkStack *ms, Value v) {
    (void)L;
    switch (val_tag(v)) {
    case LJX_TAG_STR:
        ((GCobj *)unbox_ptr(v))->flags |= 1u;
        break;
    case LJX_TAG_TAB:
    case LJX_TAG_CLO:
    case LJX_TAG_CFUN: {
        GCobj *o = (GCobj *)unbox_ptr(v);
        if ((o->flags & 1u) == 0u) {
            o->flags |= 1u;
            if (o->type == GO_TAB) {
                mpush(ms, o, 0);
            } else if (o->type == GO_CLO) {
                mpush(ms, o, 2);
            }
        }
        break;
    }
    default:
        break;
    }
}

/* phase codes: 0 = table scan (idx tracks progress), 2 = closure */

void ljx_gc_collect(lua_State *L) {
    MarkStack ms;
    ms.v = NULL;
    ms.n = 0;
    ms.cap = 0;
    /* roots: globals, whole value stack (frames bound it), open
     * upvalues, and the error value */
    mark(L, &ms, box_ptr(LJX_TAG_TAB, L->gtab));
    for (uint32_t i = 0; i < L->top; i++) {
        mark(L, &ms, L->stack[i]);
    }
    for (Upval *uv = L->openupval; uv != NULL; uv = uv->nextopen) {
        if ((uv->g.flags & 1u) == 0u) {
            uv->g.flags |= 1u;
            if (uv->slot == LJX_UV_CLOSED) { mark(L, &ms, uv->val); }
        }
    }
    mark(L, &ms, L->errval);

    /* drain the worklist iteratively; nodes are addressed by index
     * because marking can grow (and reallocate) the node array.
     * A finished node is removed by swap-with-top, never by popping:
     * scanning a node's children pushes new nodes ABOVE it, so the
     * top slot may hold a fresh child, not this node. */
    while (ms.n > 0) {
        uint32_t ni = ms.n - 1;
        GCobj *o = ms.v[ni].obj;
        if (ms.v[ni].phase == 0) {
            Table *t = (Table *)o;
            uint32_t done = mark_table_children(L, &ms, t,
                                                ms.v[ni].next_idx);
            /* index addressing: ms.v may have been reallocated above */
            ms.v[ni].next_idx = done;
            uint32_t total = t->asize + (t->hmask != 0u ? t->hmask + 1u : 0u);
            if (done < total) {
                continue; /* more to scan: keep the node */
            }
            if (t->meta != NULL && (t->meta->g.flags & 1u) == 0u) {
                t->meta->g.flags |= 1u;
                mpush(&ms, (GCobj *)t->meta, 0);
            }
            /* phase 0's total check may have wrapped past the hash part
             * when hmask == 0; nothing else to scan here */
            ms.v[ni] = ms.v[ms.n - 1];
            ms.n--;
        } else if (ms.v[ni].phase == 2) {
            Closure *cl = (Closure *)o;
            /* proto: consts and child protos */
            Proto *pp = (Proto *)(uintptr_t)cl->p;
            if ((pp->g.flags & 1u) == 0u) {
                pp->g.flags |= 1u;
                for (uint32_t i = 0; i < pp->nconst; i++) {
                    mark(L, &ms, pp->consts[i]);
                }
                for (uint32_t i = 0; i < pp->nprotos; i++) {
                    Proto *cp = (Proto *)(uintptr_t)pp->protos[i];
                    if ((cp->g.flags & 1u) == 0u) {
                        cp->g.flags |= 1u;
                        for (uint32_t j = 0; j < cp->nconst; j++) {
                            mark(L, &ms, cp->consts[j]);
                        }
                        /* note: deeper protos reached only through live
                         * closures; the closure chain covers them */
                    }
                }
                for (uint32_t i = 0; i < pp->nlocs; i++) {
                    mark(L, &ms, box_ptr(LJX_TAG_STR, pp->locs[i].name));
                }
            }
            for (uint32_t i = 0; i < cl->nupvals; i++) {
                Upval *uv = cl->upvals[i];
                if (uv != NULL && (uv->g.flags & 1u) == 0u) {
                    uv->g.flags |= 1u;
                    if (uv->slot == LJX_UV_CLOSED) {
                        mark(L, &ms, uv->val);
                    }
                }
            }
            ms.v[ni] = ms.v[ms.n - 1];
            ms.n--;
        } else {
            ms.v[ni] = ms.v[ms.n - 1];
            ms.n--;
        }
    }
    if (ms.v != NULL) {
        ljx_mem_free(ms.v, (size_t)ms.cap * sizeof(MarkNode));
    }

    /* sweep: unlink dead objects from L->all and free them */
    GCobj **pp = &L->all;
    uint64_t live_bytes = 0;
    while (*pp != NULL) {
        GCobj *o = *pp;
        if ((o->flags & 1u) != 0u) {
            o->flags &= (uint32_t)~1u;
            live_bytes += o->size;
            pp = &o->gnext;
        } else {
            *pp = o->gnext;
            switch (o->type) {
            case GO_STR: {
                String *s = (String *)o;
                ljx_mem_free(s->data, (size_t)s->len + 1);
                break;
            }
            case GO_TAB: {
                Table *t = (Table *)o;
                ljx_mem_free(t->array, (size_t)t->asize * sizeof(Value));
                if (t->hmask != 0) {
                    ljx_mem_free(t->ctrl, (size_t)(t->hmask + 1));
                    ljx_mem_free(t->hkeys,
                        (size_t)(t->hmask + 1) * sizeof(Value));
                    ljx_mem_free(t->hvals,
                        (size_t)(t->hmask + 1) * sizeof(Value));
                }
                break;
            }
            case GO_CLO: {
                Closure *cl = (Closure *)o;
                ljx_mem_free(cl->upvals,
                    (size_t)cl->nupvals * sizeof(Upval *));
                break;
            }
            case GO_UVAL:
                break;
            default:
                break;
            }
            ljx_mem_free(o, o->size);
        }
    }
    L->bytes = live_bytes;
    L->threshold = live_bytes * 2 + (1u << 18);
}

/* ---- upvalues ---- */

/* open upvalues are kept singly linked through nextopen in descending
 * stack-slot order for O(1) close ranges; a dedicated field, not g.gnext,
 * because the sweep chain in GCobj.gnext must stay untouched here */
Upval *ljx_upval_open(lua_State *L, uint32_t slot) {
    Upval *walk = L->openupval;
    Upval *prev = NULL;
    while (walk != NULL && walk->slot > slot) {
        prev = walk;
        walk = walk->nextopen;
    }
    if (walk != NULL && walk->slot == slot) {
        return walk;
    }
    Upval *uv = (Upval *)gc_alloc(L, sizeof(Upval));
    uv->g.type = GO_UVAL;
    uv->g.flags = 0;
    uv->g.size = sizeof(Upval);
    uv->slot = slot;
    uv->val = LJX_NIL;
    uv->nextopen = walk;
    if (prev == NULL) {
        L->openupval = uv;
    } else {
        prev->nextopen = uv;
    }
    L->bytes += sizeof(Upval);
    return uv;
}

void ljx_upval_close(lua_State *L, uint32_t slot) {
    Upval *uv = L->openupval;
    while (uv != NULL && uv->slot >= slot) {
        if (uv->slot < L->stacksize) {
            uv->val = L->stack[uv->slot];
        }
        uv->slot = LJX_UV_CLOSED;
        uv = uv->nextopen;
    }
    Upval **pp = &L->openupval;
    while (*pp != NULL && (*pp)->slot == LJX_UV_CLOSED) {
        *pp = (*pp)->nextopen;
    }
}

/* ---- tables ---- */

static uint64_t mixh(uint64_t h, uint64_t v) {
    h ^= v;
    h *= 0x9E3779B97F4A7C15ULL;
    h ^= h >> 29;
    return h;
}

static uint64_t value_hash(Value v) {
    switch (val_tag(v)) {
    case LJX_TAG_NIL:
        return 0;
    case LJX_TAG_FALSE:
        return 1;
    case LJX_TAG_TRUE:
        return 2;
    case LJX_TAG_STR: {
        const String *s = (const String *)unbox_ptr(v);
        uint64_t h = 0x100000001B3ULL;
        h ^= (uint64_t)s->hash;
        h = mixh(h, (uint64_t)s->len);
        return h;
    }
    case LJX_TAG_TAB:
    case LJX_TAG_CLO:
    case LJX_TAG_CFUN:
        return mixh(0x9E3779B97F4A7C15ULL, (uint64_t)(uintptr_t)unbox_ptr(v));
    default:
        /* numbers: hash the raw bits; -0.0 and 0.0 hash differently,
         * matching Lua 5.1's rawequal false for those keys */
        return mixh(0x51ED270BULL, v);
    }
}

Table *ljx_tab_new(lua_State *L, uint32_t asize_hint, uint32_t hsize_hint) {
    uint32_t asize = 0;
    if (asize_hint != 0) {
        asize = 8;
        while (asize < asize_hint && asize < (1u << 24)) { asize *= 2; }
    }
    Table *t = (Table *)gc_alloc(L, sizeof(Table));
    t->g.type = GO_TAB;
    t->g.flags = 0;
    t->epoch = 1;
    t->asize = asize;
    t->hmask = 0;
    t->used = 0;
    t->array = NULL;
    t->ctrl = NULL;
    t->hkeys = NULL;
    t->hvals = NULL;
    t->meta = NULL;
    if (asize != 0) {
        t->array = (Value *)ljx_mem_alloc((size_t)asize * sizeof(Value));
        for (uint32_t k = 0; k < asize; k++) {
            t->array[k] = LJX_NIL;
        }
    }
    uint32_t hsize = 0;
    if (hsize_hint != 0) {
        hsize = 8;
        while (hsize < hsize_hint && hsize < (1u << 24)) { hsize *= 2; }
    }
    if (hsize != 0) {
        t->hmask = hsize - 1;
        t->ctrl = (uint8_t *)ljx_mem_alloc(hsize);
        t->hkeys = (Value *)ljx_mem_alloc((size_t)hsize * sizeof(Value));
        t->hvals = (Value *)ljx_mem_alloc((size_t)hsize * sizeof(Value));
    }
    gc_account(L, &t->g, sizeof(Table));
    return t;
}

/* hash lookup; returns entry index or -(probe count) on miss */
static int64_t hfind(const Table *t, Value key) {
    const uint64_t h = value_hash(key);
    uint32_t i = (uint32_t)(h >> 20) & t->hmask;
    const uint8_t fp = (uint8_t)((h >> 32) & 0x7fu) | 0x80u;
    for (uint32_t k = 0; k <= t->hmask; k++) {
        if (t->ctrl[i] == 0) { return -(int64_t)(k + 1); }
        if (t->ctrl[i] == fp && t->hkeys[i] == key) {
            return (int64_t)i;
        }
        i = (i + 1) & t->hmask;
    }
    return -(int64_t)(t->hmask + 1);
}

static void hgrow(lua_State *L, Table *t) {
    (void)L;
    uint32_t oldn = (t->ctrl != NULL) ? t->hmask + 1 : 0;
    uint32_t n = oldn * 2;
    if (n == 0) { n = 8; }
    uint8_t *ctrl = (uint8_t *)ljx_mem_alloc(n);
    Value *hkeys = (Value *)ljx_mem_alloc((size_t)n * sizeof(Value));
    Value *hvals = (Value *)ljx_mem_alloc((size_t)n * sizeof(Value));
    for (uint32_t i = 0; i < oldn; i++) {
        if (t->ctrl[i] != 0) {
            Value k = t->hkeys[i];
            uint64_t h = value_hash(k);
            uint32_t j = (uint32_t)(h >> 20) & (n - 1);
            while (ctrl[j] != 0) { j = (j + 1) & (n - 1); }
            ctrl[j] = (uint8_t)((h >> 32) & 0x7fu) | 0x80u;
            hkeys[j] = k;
            hvals[j] = t->hvals[i];
        }
    }
    if (oldn != 0) {
        ljx_mem_free(t->ctrl, oldn);
        ljx_mem_free(t->hkeys, (size_t)oldn * sizeof(Value));
        ljx_mem_free(t->hvals, (size_t)oldn * sizeof(Value));
    }
    t->ctrl = ctrl;
    t->hkeys = hkeys;
    t->hvals = hvals;
    t->hmask = n - 1;
    t->epoch++;
}

/* returns 1 when key is a number with integral value in 1..asize */
static bool array_key(Value v, uint32_t asize, uint64_t *out) {
    if (val_tag(v) != LJX_TAG_NIL && val_isnum(v)) {
        const double d = val_num(v);
        if (!(d >= 1.0 && d < (double)(asize + 1))) { return false; }
        double r = (double)(int64_t)d;
        if (r == d) {
            *out = (uint64_t)(int64_t)d;
            return true;
        }
    }
    return false;
}

Value ljx_tab_get(lua_State *L, const Table *t, Value key) {
    (void)L;
    uint64_t idx;
    if (array_key(key, t->asize, &idx)) {
        return t->array[idx - 1];
    }
    if (t->hmask != 0) {
        int64_t f = hfind(t, key);
        if (f >= 0) { return t->hvals[f]; }
    }
    return LJX_NIL;
}

void ljx_tab_set(lua_State *L, Table *t, Value key, Value v) {
    /* NaN keys are rejected (LJX-ARCH-001 12.1) */
    if (val_isnum(key) && val_num(key) != val_num(key)) {
        return;
    }
    uint64_t idx;
    if (array_key(key, t->asize, &idx)) {
        t->array[idx - 1] = v;
        t->epoch++;
        return;
    }
    if (v == LJX_NIL) {
        /* delete */
        if (t->hmask != 0) {
            int64_t f = hfind(t, key);
            if (f >= 0) {
                t->ctrl[f] = 0; /* open addressing tombstone-free: mark empty */
                t->hkeys[f] = LJX_NIL;
                t->hvals[f] = LJX_NIL;
                t->used--;
                t->epoch++;
            }
        }
        return;
    }
    if (t->hmask == 0) {
        hgrow(L, t); /* creates the first hash part */
    }
    int64_t f = hfind(t, key);
    if (f >= 0) {
        t->hvals[f] = v;
        return;
    }
    if ((uint64_t)(t->used + 1) * 2 > (uint64_t)(t->hmask + 1)) {
        hgrow(L, t);
        f = hfind(t, key);
        /* after growth the slot is guaranteed free */
    }
    /* insert at the first empty slot from the probe */
    const uint64_t h = value_hash(key);
    uint32_t i = (uint32_t)(h >> 20) & t->hmask;
    while (t->ctrl[i] != 0) { i = (i + 1) & t->hmask; }
    t->ctrl[i] = (uint8_t)((h >> 32) & 0x7fu) | 0x80u;
    t->hkeys[i] = key;
    t->hvals[i] = v;
    t->used++;
    t->epoch++;
    /* array growth boundary: consecutive integer keys past asize move into
     * the array part when they extend it densely; kept conservative */
    if (val_isnum(key)) {
        const double d = val_num(key);
        if (d == (double)((uint64_t)d) && d == (double)(t->asize + 1)) {
            uint32_t na = t->asize == 0 ? 8 : t->asize * 2;
            Value *arr = (Value *)ljx_mem_realloc(t->array,
                (size_t)na * sizeof(Value));
            /* NIL is a tagged pattern, not all-zero bits: fill explicitly */
            for (uint32_t z = t->asize; z < na; z++) { arr[z] = LJX_NIL; }
            t->array = arr;
            t->asize = na;
            /* move the stored entry into the array part */
            t->ctrl[i] = 0;
            t->hkeys[i] = LJX_NIL;
            t->hvals[i] = LJX_NIL;
            t->used--;
            t->array[(uint32_t)d - 1] = v;
            t->epoch++;
        }
    }
}

uint32_t ljx_tab_len(const Table *t) {
    /* array part length when its tail is non-nil; otherwise binary search
     * the border like Lua 5.1 (kept simple: count from the array part) */
    uint32_t n = t->asize;
    while (n > 0 && t->array[n - 1] == LJX_NIL) { n--; }
    return n;
}

/* ---- closures ---- */

Closure *ljx_closure_new(lua_State *L, const Proto *p) {
    Closure *cl = (Closure *)gc_alloc(L, sizeof(Closure));
    cl->g.type = GO_CLO;
    cl->g.flags = 0;
#if defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wcast-qual"
#endif
    /* protos are logically immutable once verified; the mark bit lives in
     * the shared header, so the collector needs a mutable view */
    cl->p = (Proto *)(uintptr_t)p;
#if defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif
    cl->nupvals = p->nupvals;
    cl->upvals = NULL;
    if (p->nupvals != 0) {
        cl->upvals = (Upval **)ljx_mem_alloc(
            (size_t)p->nupvals * sizeof(Upval *));
    }
    gc_account(L, &cl->g, sizeof(Closure));
    return cl;
}

/* ---- globals ---- */

Value ljx_global_get(lua_State *L, const String *name) {
    return ljx_tab_get(L, L->gtab, box_ptr(LJX_TAG_STR, name));
}

void ljx_global_set(lua_State *L, const String *name, Value v) {
    ljx_tab_set(L, L->gtab, box_ptr(LJX_TAG_STR, name), v);
}
