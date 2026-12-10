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

/* every GC allocation lands here after the object's size is known */
static void gc_account(lua_State *L, GCobj *o, uint32_t size) {
    o->size = size;
    L->bytes += size;
    if (L->bytes > L->threshold) {
        ljx_gc_collect(L);
    }
}

/* ---- marking ---- */

static void mark_value(lua_State *L, Value v);

static void mark_table(lua_State *L, Table *t) {
    if (t == NULL || (t->g.flags & 1u) != 0u) { return; }
    t->g.flags |= 1u;
    for (uint32_t i = 0; i < t->asize; i++) {
        mark_value(L, t->array[i]);
    }
    for (uint32_t i = 0; t->hmask != 0 && i <= t->hmask; i++) {
        if (t->ctrl[i] != 0) {
            mark_value(L, t->hkeys[i]);
            mark_value(L, t->hvals[i]);
        }
    }
    if (t->meta != NULL) { mark_table(L, t->meta); }
}

static void mark_proto(lua_State *L, Proto *p) {
    if (p == NULL || (p->g.flags & 1u) != 0u) { return; }
    p->g.flags |= 1u;
    for (uint32_t i = 0; i < p->nconst; i++) {
        mark_value(L, p->consts[i]);
    }
    for (uint32_t i = 0; i < p->nprotos; i++) {
        mark_proto(L, p->protos[i]);
    }
    for (uint32_t i = 0; i < p->nlocs; i++) {
        mark_value(L, box_ptr(LJX_TAG_STR, p->locs[i].name));
    }
}

static void mark_closure(lua_State *L, Closure *cl) {
    if ((cl->g.flags & 1u) != 0u) { return; }
    cl->g.flags |= 1u;
    mark_proto(L, cl->p);
    for (uint32_t i = 0; i < cl->nupvals; i++) {
        Upval *uv = cl->upvals[i];
        if (uv != NULL) {
            if ((uv->g.flags & 1u) == 0u) {
                uv->g.flags |= 1u;
                if (uv->slot == LJX_UV_CLOSED) {
                    mark_value(L, uv->val);
                }
            }
        }
    }
}

static void mark_value(lua_State *L, Value v) {
    switch (val_tag(v)) {
    case LJX_TAG_STR:
        ((GCobj *)unbox_ptr(v))->flags |= 1u;
        break;
    case LJX_TAG_TAB:
        mark_table(L, (Table *)unbox_ptr(v));
        break;
    case LJX_TAG_CLO:
        mark_closure(L, (Closure *)unbox_ptr(v));
        break;
    case LJX_TAG_CFUN:
        ((GCobj *)unbox_ptr(v))->flags |= 1u;
        break;
    default:
        break;
    }
}

void ljx_gc_collect(lua_State *L) {
    /* roots: globals, whole value stack (frames bound it), open upvalues,
     * and the error value */
    mark_table(L, L->gtab);
    for (uint32_t i = 0; i < L->top; i++) {
        mark_value(L, L->stack[i]);
    }
    for (Upval *uv = L->openupval; uv != NULL; uv = (Upval *)(uintptr_t)uv->g.gnext) {
        if ((uv->g.flags & 1u) == 0u) {
            uv->g.flags |= 1u;
            if (uv->slot == LJX_UV_CLOSED) { mark_value(L, uv->val); }
        }
    }
    mark_value(L, L->errval);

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

/* open upvalues are kept singly linked through g.gnext in descending
 * stack-slot order for O(1) close ranges; the chain nodes are Upval
 * objects, so the GCobj* link field is traversed with explicit casts */
Upval *ljx_upval_open(lua_State *L, uint32_t slot) {
    Upval *walk = L->openupval;
    Upval *prev = NULL;
    while (walk != NULL && walk->slot > slot) {
        prev = walk;
        walk = (Upval *)(uintptr_t)walk->g.gnext;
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
    uv->g.gnext = (GCobj *)(uintptr_t)walk;
    if (prev == NULL) {
        L->openupval = uv;
    } else {
        prev->g.gnext = (GCobj *)(uintptr_t)uv;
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
        uv = (Upval *)(uintptr_t)uv->g.gnext;
    }
    Upval **pp = &L->openupval;
    while (*pp != NULL && (*pp)->slot == LJX_UV_CLOSED) {
        *pp = (Upval *)(uintptr_t)(*pp)->g.gnext;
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
            memset(arr + t->asize, 0,
                (size_t)(na - t->asize) * sizeof(Value));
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
