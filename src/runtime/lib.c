#include "ljx.h"
#include "vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <float.h>
#include <inttypes.h>
#include <ctype.h>

/* Base library: C functions installed into the globals table.  Each entry
 * reads the argument window through CArgs and writes its results back into
 * the same window (LJX-ARCH-001 14.2).  Formatted output stays out of the
 * hot path (HPCS 17); these helpers are invoked only from calls. */

static Value arg(const CArgs *a, uint32_t i) {
    return i < a->n ? a->v[i] : LJX_NIL;
}

/* allocate and link a C function object into the GC chain */
static CFunc *cfnew(lua_State *L, int (*fn)(CArgs *), const char *name);

static bool arg_num(const CArgs *a, uint32_t i, double *out) {
    Value v = arg(a, i);
    if (val_isnum(v)) {
        *out = val_num(v);
        return true;
    }
    if (val_tag(v) == LJX_TAG_STR) {
        const String *s = (const String *)unbox_ptr(v);
        char buf[64];
        size_t n = s->len < sizeof buf - 1 ? s->len : sizeof buf - 1;
        memcpy(buf, s->data, n);
        buf[n] = '\0';
        char *end = NULL;
        double d = strtod(buf, &end);
        if (end != buf && end != NULL) {
            *out = d;
            return true;
        }
    }
    return false;
}

/* number -> string with Lua 5.1's integral short form and %.14g;
 * NaN and infinities are literal "nan"/"inf" so the sign bit of the
 * canonical NaN-boxed pattern (always set by the tag scheme) does not
 * leak into the output */
static int fmt_num(double d, char *buf, size_t bufsz) {
    if (d != d) {
        return snprintf(buf, bufsz, "nan");
    }
    if (d == 0.0 && copysign(1.0, d) < 0.0) {
        return snprintf(buf, bufsz, "-0");
    }
    if (d > DBL_MAX) {
        return snprintf(buf, bufsz, "inf");
    }
    if (d < -DBL_MAX) {
        return snprintf(buf, bufsz, "-inf");
    }
    if (d == (double)(int64_t)d && fabs(d) < 1e15) {
        return snprintf(buf, bufsz, "%" PRId64, (int64_t)d);
    }
    return snprintf(buf, bufsz, "%.14g", d);
}

static void tostring(Value v, char *buf, size_t bufsz) {
    switch (val_tag(v)) {
    case LJX_TAG_NIL:
        snprintf(buf, bufsz, "nil");
        break;
    case LJX_TAG_FALSE:
        snprintf(buf, bufsz, "false");
        break;
    case LJX_TAG_TRUE:
        snprintf(buf, bufsz, "true");
        break;
    case LJX_TAG_STR: {
        const String *s = (const String *)unbox_ptr(v);
        snprintf(buf, bufsz, "%.*s",
                 (int)(s->len < bufsz - 1 ? s->len : bufsz - 1), s->data);
        break;
    }
    case LJX_TAG_TAB:
        snprintf(buf, bufsz, "table: %p", unbox_ptr(v));
        break;
    case LJX_TAG_CLO:
    case LJX_TAG_CFUN:
        snprintf(buf, bufsz, "function: %p", unbox_ptr(v));
        break;
    default:
        fmt_num(val_num(v), buf, bufsz);
        break;
    }
}

static int cf_print(CArgs *a) {
    for (uint32_t i = 0; i < a->n; i++) {
        char buf[128];
        if (i > 0) { putchar('\t'); }
        tostring(a->v[i], buf, sizeof buf);
        fputs(buf, stdout);
    }
    putchar('\n');
    return 0;
}

static int cf_write(CArgs *a) {
    for (uint32_t i = 0; i < a->n; i++) {
        char buf[128];
        tostring(a->v[i], buf, sizeof buf);
        fputs(buf, stdout);
    }
    return 0;
}

static int cf_clock(CArgs *a) {
    double t = (double)clock() / (double)CLOCKS_PER_SEC;
    a->v[0] = box_num(t);
    a->nres = 1;
    return 0;
}

static int cf_time(CArgs *a) {
    a->v[0] = box_num((double)time(NULL));
    a->nres = 1;
    return 0;
}

#define MATH1(NAME, EXPR)                                     \
    static int cf_##NAME(CArgs *a) {                          \
        double d = 0;                                         \
        if (!arg_num(a, 0, &d)) { return -1; }               \
        a->v[0] = box_num(EXPR);                              \
        a->nres = 1;                                          \
        return 0;                                            \
    }
MATH1(sqrt, sqrt(d))
MATH1(floor, floor(d))
MATH1(ceil, ceil(d))
MATH1(abs, fabs(d))
MATH1(sin, sin(d))
MATH1(cos, cos(d))
MATH1(tan, tan(d))
MATH1(exp, exp(d))
MATH1(log, log(d))

static int cf_pow(CArgs *a) {
    double x = 0, y = 0;
    if (!arg_num(a, 0, &x) || !arg_num(a, 1, &y)) { return -1; }
    a->v[0] = box_num(pow(x, y));
    a->nres = 1;
    return 0;
}

static int cf_fmod(CArgs *a) {
    double x = 0, y = 0;
    if (!arg_num(a, 0, &x) || !arg_num(a, 1, &y)) { return -1; }
    a->v[0] = box_num(fmod(x, y));
    a->nres = 1;
    return 0;
}

static int cf_max(CArgs *a) {
    double best = 0;
    if (a->n == 0) { return -1; }
    for (uint32_t i = 0; i < a->n; i++) {
        double d = 0;
        if (!arg_num(a, i, &d)) { return -1; }
        if (i == 0 || d > best) { best = d; }
    }
    a->v[0] = box_num(best);
    a->nres = 1;
    return 0;
}

static int cf_min(CArgs *a) {
    double best = 0;
    if (a->n == 0) { return -1; }
    for (uint32_t i = 0; i < a->n; i++) {
        double d = 0;
        if (!arg_num(a, i, &d)) { return -1; }
        if (i == 0 || d < best) { best = d; }
    }
    a->v[0] = box_num(best);
    a->nres = 1;
    return 0;
}

/* string.format subset: %d %f %g %e %G %E %s %q %% with width/precision */
static int cf_format(CArgs *a) {
    if (a->n == 0) { return -1; }
    Value fv = a->v[0];
    if (val_tag(fv) != LJX_TAG_STR) { return -1; }
    const String *fmt = (const String *)unbox_ptr(fv);
    char out[2048];
    size_t olen = 0;
    uint32_t ai = 1;
    for (uint32_t fi = 0; fi < fmt->len && olen + 64 < sizeof out; fi++) {
        char ch = fmt->data[fi];
        if (ch != '%') {
            out[olen++] = ch;
            continue;
        }
        char spec[32];
        uint32_t sl = 0;
        spec[sl++] = '%';
        fi++;
        while (fi < fmt->len &&
               (fmt->data[fi] == '-' || fmt->data[fi] == '+' ||
                fmt->data[fi] == '0' || fmt->data[fi] == ' ' ||
                (fmt->data[fi] >= '0' && fmt->data[fi] <= '9') ||
                fmt->data[fi] == '.')) {
            if (sl + 2 < sizeof spec) { spec[sl++] = fmt->data[fi]; }
            fi++;
        }
        if (fi >= fmt->len) { break; }
        char conv = fmt->data[fi];
        spec[sl] = '\0';
        double d = 0;
        switch (conv) {
        case '%':
            out[olen++] = '%';
            continue;
        case 'd': {
            if (!arg_num(a, ai, &d)) { return -1; }
            char nb[32];
            int nl = snprintf(nb, sizeof nb, "%" PRId64, (int64_t)d);
            olen += (size_t)nl;
            if (olen < sizeof out) {
                memcpy(out + olen - (size_t)nl, nb, (size_t)nl);
            }
            ai++;
            break;
        }
        case 'f': case 'g': case 'e': case 'G': case 'E': {
            if (!arg_num(a, ai, &d)) { return -1; }
            char nb[64];
            int nl;
            if (d != d) {
                /* the boxed canonical NaN carries the sign bit; glibc
                 * would print -nan, LuaJIT prints nan */
                nl = snprintf(nb, sizeof nb, "nan");
            } else if (conv == 'f' && sl == 1) {
                nl = snprintf(nb, sizeof nb, "%f", d);
            } else if (conv == 'f' && sl == 3 && spec[1] == '.' &&
                       spec[2] >= '0' && spec[2] <= '9') {
                /* single-digit precision: one of ten literal formats */
                switch (spec[2]) {
                case '0': nl = snprintf(nb, sizeof nb, "%.0f", d); break;
                case '1': nl = snprintf(nb, sizeof nb, "%.1f", d); break;
                case '2': nl = snprintf(nb, sizeof nb, "%.2f", d); break;
                case '3': nl = snprintf(nb, sizeof nb, "%.3f", d); break;
                case '4': nl = snprintf(nb, sizeof nb, "%.4f", d); break;
                case '5': nl = snprintf(nb, sizeof nb, "%.5f", d); break;
                case '6': nl = snprintf(nb, sizeof nb, "%.6f", d); break;
                case '7': nl = snprintf(nb, sizeof nb, "%.7f", d); break;
                case '8': nl = snprintf(nb, sizeof nb, "%.8f", d); break;
                default:  nl = snprintf(nb, sizeof nb, "%.9f", d); break;
                }
            } else if (conv == 'g' && sl == 1) {
                nl = snprintf(nb, sizeof nb, "%g", d);
            } else if (conv == 'e' && sl == 1) {
                nl = snprintf(nb, sizeof nb, "%e", d);
            } else {
                nl = snprintf(nb, sizeof nb, "%.14g", d);
            }
            olen += (size_t)nl;
            if (olen < sizeof out) {
                memcpy(out + olen - (size_t)nl, nb, (size_t)nl);
            }
            ai++;
            break;
        }
        case 's': {
            char buf[256];
            tostring(arg(a, ai), buf, sizeof buf);
            size_t bl = strlen(buf);
            if (olen + bl < sizeof out) {
                memcpy(out + olen, buf, bl);
            }
            olen += bl;
            ai++;
            break;
        }
        default:
            return -1;
        }
    }
    out[olen] = '\0';
    String *s = ljx_str_new(a->L, out, (uint32_t)olen);
    a->v[0] = box_ptr(LJX_TAG_STR, s);
    a->nres = 1;
    return 0;
}

static int cf_tonumber(CArgs *a) {
    double d = 0;
    if (arg_num(a, 0, &d)) {
        a->v[0] = box_num(d);
    } else {
        a->v[0] = LJX_NIL;
    }
    a->nres = 1;
    return 0;
}

static int cf_tostring(CArgs *a) {
    char buf[128];
    tostring(arg(a, 0), buf, sizeof buf);
    String *s = ljx_str_new(a->L, buf, (uint32_t)strlen(buf));
    a->v[0] = box_ptr(LJX_TAG_STR, s);
    a->nres = 1;
    return 0;
}

static int cf_type(CArgs *a) {
    const char *t = "nil";
    switch (val_tag(arg(a, 0))) {
    case LJX_TAG_NIL: t = "nil"; break;
    case LJX_TAG_FALSE:
    case LJX_TAG_TRUE: t = "boolean"; break;
    case LJX_TAG_STR: t = "string"; break;
    case LJX_TAG_TAB: t = "table"; break;
    case LJX_TAG_CLO:
    case LJX_TAG_CFUN: t = "function"; break;
    default: t = "number"; break;
    }
    String *s = ljx_str_new(a->L, t, (uint32_t)strlen(t));
    a->v[0] = box_ptr(LJX_TAG_STR, s);
    a->nres = 1;
    return 0;
}

/* ---- base library extensions ---- */

static int cf_select(CArgs *a) {
    if (a->n < 1) { return -1; }
    Value n = a->v[0];
    if (val_tag(n) == LJX_TAG_STR) {
        /* select('#', ...) returns the argument count */
        const String *s = (const String *)unbox_ptr(n);
        if (s->len == 1 && s->data[0] == '#') {
            a->v[0] = box_num((double)(a->n - 1));
            a->nres = 1;
            return 0;
        }
        return -1;
    }
    if (!val_isnum(n)) { return -1; }
    double d = val_num(n);
    int64_t k = (int64_t)d;
    if (k < 0) { k = (int64_t)(a->n - 1) + k + 1; }
    if (k < 1) { return -1; }
    uint32_t from = (uint32_t)k;
    if (from >= a->n) {
        a->v[0] = LJX_NIL;
        a->nres = 1;
        return 0;
    }
    uint32_t m = a->n - from;
    for (uint32_t i = 0; i < m; i++) { a->v[i] = a->v[from + i]; }
    a->nres = m;
    return 0;
}

static int cf_unpack(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    const Table *t = (const Table *)unbox_ptr(tv);
    uint32_t n = ljx_tab_len(t);
    double i = 1, j = (double)n;
    if (arg_num(a, 2, &i) && i >= 1) {
        if (arg_num(a, 3, &j)) {
            if (j < i) { a->nres = 0; return 0; }
        } else {
            j = (double)n;
        }
    } else {
        i = 1;
    }
    uint32_t from = (uint32_t)i;
    uint32_t cnt = (uint32_t)((int64_t)j - (int64_t)i + 1);
    if (cnt > a->want) { cnt = a->want; }
    for (uint32_t k = 0; k < cnt; k++) {
        a->v[k] = (from + k <= n) ? t->array[from + k - 1] : LJX_NIL;
    }
    a->nres = cnt;
    return 0;
}

/* ipairs iterator triple (array part walk; stops at first nil) */
static int cf_iarray_next(CArgs *a) {
    Value tv = a->v[0];
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    const Table *t = (const Table *)unbox_ptr(tv);
    double d = 0;
    if (!arg_num(a, 1, &d)) { return -1; }
    uint64_t i = (uint64_t)d + 1;
    if (i >= t->asize || t->array[i] == LJX_NIL) {
        a->v[0] = LJX_NIL;
        a->nres = 1;
        return 0;
    }
    a->v[0] = box_num((double)i + 1);
    a->v[1] = t->array[i];
    a->nres = 2;
    return 0;
}

static int cf_ipairs(CArgs *a) {
    if (a->n < 1 || val_tag(a->v[0]) != LJX_TAG_TAB) { return -1; }
    Value t = a->v[0];
    a->v[0] = box_ptr(LJX_TAG_CFUN, cfnew(a->L, cf_iarray_next, "inext"));
    a->v[1] = t;
    a->v[2] = box_num(0.0);
    a->nres = 3;
    return 0;
}

static int cf_error(CArgs *a) {
    /* raise through the VM: value errors pass through unchanged, string
     * errors gain position info in the interpreter's error path */
    ljx_throw(a->L, arg(a, 0));
    return -1;
}

static int cf_pcall(CArgs *a) {
    if (a->n < 1) { return -1; }
    /* arguments start at a->v[1]; run protected */
    uint32_t got = 0;
    int rc = ljx_pcall(a->L, a->v, a->n - 1, &got);
    if (rc != 0) {
        a->v[0] = LJX_FALSE;
        a->v[1] = a->L->errval;
        a->L->errval = LJX_NIL;
        a->nres = 2;
        return 0;
    }
    a->v[0] = LJX_TRUE;
    for (uint32_t k = 0; k < got; k++) { a->v[1 + k] = a->v[k]; }
    a->nres = got + 1;
    return 0;
}

static int cf_assert(CArgs *a) {
    if (a->n < 1 || val_isfalse(a->v[0])) {
        Value msg = arg(a, 1);
        if (val_tag(msg) != LJX_TAG_STR) {
            msg = box_ptr(LJX_TAG_STR,
                ljx_str_new(a->L, "assertion failed!", 17));
        }
        ljx_throw(a->L, msg);
        return -1;
    }
    for (uint32_t k = 0; k < a->n; k++) { a->v[k] = a->v[k]; }
    a->nres = a->n;
    return 0;
}

static int cf_rawget(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    a->v[0] = ljx_tab_get(a->L, (const Table *)unbox_ptr(tv), arg(a, 1));
    a->nres = 1;
    return 0;
}

static int cf_rawset(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    ljx_tab_set(a->L, (Table *)unbox_ptr(tv), arg(a, 1), arg(a, 2));
    a->v[0] = a->v[0];
    a->nres = 1;
    return 0;
}

static int cf_rawequal(CArgs *a) {
    Value x = arg(a, 0), y = arg(a, 1);
    bool r;
    if (val_isnum(x) && val_isnum(y)) {
        r = val_num(x) == val_num(y);
    } else {
        r = x == y;
    }
    a->v[0] = r ? LJX_TRUE : LJX_FALSE;
    a->nres = 1;
    return 0;
}

static int cf_setmetatable(CArgs *a) {
    Value tv = arg(a, 0);
    Value mv = arg(a, 1);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    Table *t = (Table *)unbox_ptr(tv);
    if (val_tag(mv) == LJX_TAG_TAB) {
        t->meta = (Table *)unbox_ptr(mv);
    } else if (mv == LJX_NIL) {
        t->meta = NULL;
    } else {
        return -1;
    }
    a->v[0] = tv;
    a->nres = 1;
    return 0;
}

static int cf_getmetatable(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) {
        a->v[0] = LJX_NIL;
        a->nres = 1;
        return 0;
    }
    const Table *t = (const Table *)unbox_ptr(tv);
    if (t->meta == NULL) {
        a->v[0] = LJX_NIL;
    } else {
        a->v[0] = box_ptr(LJX_TAG_TAB, t->meta);
    }
    a->nres = 1;
    return 0;
}

/* ---- table library ---- */

static int cf_tab_insert(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    Table *t = (Table *)unbox_ptr(tv);
    uint32_t n = ljx_tab_len(t);
    if (a->n >= 3) {
        double d = 0;
        if (!arg_num(a, 1, &d)) { return -1; }
        uint32_t pos = (uint32_t)d;
        if (pos < 1 || pos > n + 1) { return -1; }
        if (n + 1 > t->asize) {
            uint32_t na = t->asize == 0 ? 8 : t->asize * 2;
            if (na < n + 1) { na = (n + 1) * 2; }
            Value *arr = (Value *)ljx_mem_realloc(t->array,
                (size_t)na * sizeof(Value));
            for (uint32_t z = t->asize; z < na; z++) { arr[z] = LJX_NIL; }
            t->array = arr;
            t->asize = na;
        }
        for (uint32_t k = n; k >= pos; k--) { t->array[k] = t->array[k - 1]; }
        t->array[pos - 1] = a->v[2];
        t->epoch++;
        return 0;
    }
    if (a->n >= 2) {
        if (n + 1 > t->asize) {
            uint32_t na = t->asize == 0 ? 8 : t->asize * 2;
            if (na < n + 1) { na = (n + 1) * 2; }
            Value *arr = (Value *)ljx_mem_realloc(t->array,
                (size_t)na * sizeof(Value));
            for (uint32_t z = t->asize; z < na; z++) { arr[z] = LJX_NIL; }
            t->array = arr;
            t->asize = na;
        }
        t->array[n] = a->v[1];
        t->epoch++;
        return 0;
    }
    return -1;
}

static int cf_tab_remove(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    Table *t = (Table *)unbox_ptr(tv);
    uint32_t n = ljx_tab_len(t);
    uint32_t pos = n;
    if (a->n >= 2) {
        double d = 0;
        if (!arg_num(a, 1, &d)) { return -1; }
        if (d < 1 || d > (double)n) {
            a->v[0] = LJX_NIL;
            a->nres = 1;
            return 0;
        }
        pos = (uint32_t)d;
    }
    Value removed = t->array[pos - 1];
    for (uint32_t k = pos - 1; k < n - 1; k++) { t->array[k] = t->array[k + 1]; }
    if (n > 0) { t->array[n - 1] = LJX_NIL; }
    t->epoch++;
    a->v[0] = removed;
    a->nres = 1;
    return 0;
}

static int cf_tab_concat(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    const Table *t = (const Table *)unbox_ptr(tv);
    const char *sep = "";
    uint32_t seplen = 0;
    Value sv = arg(a, 1);
    if (val_tag(sv) == LJX_TAG_STR) {
        const String *s = (const String *)unbox_ptr(sv);
        sep = s->data;
        seplen = s->len;
    }
    uint32_t n = ljx_tab_len(t);
    uint64_t total = 0;
    for (uint32_t i = 0; i < n; i++) {
        char buf[64];
        Value v = t->array[i];
        if (val_isnum(v)) {
            tostring(v, buf, sizeof buf);
            total += strlen(buf);
        } else if (val_tag(v) == LJX_TAG_STR) {
            total += ((const String *)unbox_ptr(v))->len;
        } else {
            return -1;
        }
        if (i + 1 < n) { total += seplen; }
    }
    char *out = (char *)ljx_mem_alloc((size_t)total + 1);
    uint64_t off = 0;
    for (uint32_t i = 0; i < n; i++) {
        Value v = t->array[i];
        if (val_isnum(v)) {
            char buf[64];
            tostring(v, buf, sizeof buf);
            size_t l = strlen(buf);
            memcpy(out + off, buf, l);
            off += l;
        } else {
            const String *s = (const String *)unbox_ptr(v);
            memcpy(out + off, s->data, s->len);
            off += s->len;
        }
        if (i + 1 < n) {
            memcpy(out + off, sep, seplen);
            off += seplen;
        }
    }
    out[total] = '\0';
    String *rs = ljx_str_new(a->L, out, (uint32_t)total);
    ljx_mem_free(out, (size_t)total + 1);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

static int cf_tab_getn(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    a->v[0] = box_num((double)ljx_tab_len((const Table *)unbox_ptr(tv)));
    a->nres = 1;
    return 0;
}

/* insertion sort: stable, adequate for the battery's small arrays */
static int cf_tab_sort(CArgs *a) {
    Value tv = arg(a, 0);
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    Table *t = (Table *)unbox_ptr(tv);
    uint32_t n = ljx_tab_len(t);
    bool hascmp = val_tag(arg(a, 1)) == LJX_TAG_CLO ||
                  val_tag(arg(a, 1)) == LJX_TAG_CFUN;
    for (uint32_t i = 1; i < n; i++) {
        Value key = t->array[i];
        int64_t j = (int64_t)i - 1;
        while (j >= 0) {
            bool less;
            if (hascmp) {
                /* call the comparator through the protected VM entry */
                Value argv[3];
                argv[0] = arg(a, 1);
                argv[1] = t->array[j];
                argv[2] = key;
                uint32_t got = 0;
                if (ljx_pcall(a->L, argv, 2, &got) != 0) { return -1; }
                less = !val_isfalse(argv[0]);
            } else {
                /* raw compare: numbers and strings only */
                Value x = t->array[j], y = key;
                if (val_isnum(x) && val_isnum(y)) {
                    less = val_num(x) < val_num(y);
                } else if (val_tag(x) == LJX_TAG_STR &&
                           val_tag(y) == LJX_TAG_STR) {
                    const String *sx = (const String *)unbox_ptr(x);
                    const String *sy = (const String *)unbox_ptr(y);
                    uint32_t m = sx->len < sy->len ? sx->len : sy->len;
                    int c = memcmp(sx->data, sy->data, m);
                    less = c < 0 || (c == 0 && sx->len < sy->len);
                } else {
                    return -1;
                }
            }
            if (!less) { break; }
            t->array[j + 1] = t->array[j];
            j--;
        }
        t->array[j + 1] = key;
    }
    t->epoch++;
    a->nres = 0;
    return 0;
}

/* ---- string library ---- */

static int cf_str_rep(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    double d = 0;
    if (!arg_num(a, 1, &d) || d < 0) { return -1; }
    uint64_t n = (uint64_t)d;
    if (n > (1u << 20)) { return -1; }
    uint64_t total = (uint64_t)s->len * n;
    char *out = (char *)ljx_mem_alloc((size_t)total + 1);
    for (uint64_t k = 0; k < n; k++) {
        memcpy(out + k * s->len, s->data, s->len);
    }
    out[total] = '\0';
    String *rs = ljx_str_new(a->L, out, (uint32_t)total);
    ljx_mem_free(out, (size_t)total + 1);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

static int cf_str_sub(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    int64_t len = (int64_t)s->len;
    int64_t i = 1, j = len;
    double d = 0;
    if (arg_num(a, 1, &d)) {
        i = (int64_t)d;
        if (i < 0) { i += len + 1; }
        if (i < 1) { i = 1; }
        if (i > len + 1) { i = len + 1; }
    }
    if (arg_num(a, 2, &d)) {
        j = (int64_t)d;
        if (j < 0) { j += len + 1; }
        if (j > len) { j = len; }
        if (j < 0) { j = 0; }
    }
    if (i > j) {
        a->v[0] = box_ptr(LJX_TAG_STR, ljx_str_new(a->L, "", 0));
        a->nres = 1;
        return 0;
    }
    uint64_t n = (uint64_t)(j - i + 1);
    String *rs = ljx_str_new(a->L, s->data + (i - 1), (uint32_t)n);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

static int cf_str_upper(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    char *buf = (char *)ljx_mem_alloc((size_t)s->len + 1);
    for (uint32_t i = 0; i < s->len; i++) {
        buf[i] = (char)toupper((unsigned char)s->data[i]);
    }
    buf[s->len] = '\0';
    String *rs = ljx_str_new(a->L, buf, s->len);
    ljx_mem_free(buf, (size_t)s->len + 1);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

static int cf_str_lower(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    char *buf = (char *)ljx_mem_alloc((size_t)s->len + 1);
    for (uint32_t i = 0; i < s->len; i++) {
        buf[i] = (char)tolower((unsigned char)s->data[i]);
    }
    buf[s->len] = '\0';
    String *rs = ljx_str_new(a->L, buf, s->len);
    ljx_mem_free(buf, (size_t)s->len + 1);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

static int cf_str_len(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    a->v[0] = box_num((double)((const String *)unbox_ptr(sv))->len);
    a->nres = 1;
    return 0;
}

static int cf_str_byte(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    int64_t i = 1, j = 1;
    double d = 0;
    if (arg_num(a, 1, &d)) { i = (int64_t)d; }
    if (arg_num(a, 2, &d)) { j = (int64_t)d; }
    if (i < 1) { i = 1; }
    if (j > (int64_t)s->len) { j = s->len; }
    uint32_t cnt = 0;
    for (int64_t k = i; k <= j && k <= (int64_t)s->len; k++) {
        if (cnt < a->want || a->want == 0) {
            a->v[cnt] = box_num((double)(unsigned char)s->data[k - 1]);
            cnt++;
        }
    }
    a->nres = cnt;
    return 0;
}

static int cf_str_char(CArgs *a) {
    char buf[256];
    uint32_t n = a->n < sizeof buf ? a->n : (uint32_t)sizeof buf;
    for (uint32_t i = 0; i < n; i++) {
        double d = 0;
        if (!arg_num(a, i, &d)) { return -1; }
        buf[i] = (char)(int64_t)d;
    }
    String *rs = ljx_str_new(a->L, buf, n);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

static int cf_str_reverse(CArgs *a) {
    Value sv = arg(a, 0);
    if (val_tag(sv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    char *buf = (char *)ljx_mem_alloc((size_t)s->len + 1);
    for (uint32_t i = 0; i < s->len; i++) {
        buf[i] = s->data[s->len - 1 - i];
    }
    buf[s->len] = '\0';
    String *rs = ljx_str_new(a->L, buf, s->len);
    ljx_mem_free(buf, (size_t)s->len + 1);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}

/* plain substring find: returns start,end indexes or nil */
static int cf_str_find(CArgs *a) {
    Value sv = arg(a, 0);
    Value pv = arg(a, 1);
    if (val_tag(sv) != LJX_TAG_STR || val_tag(pv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    const String *pat = (const String *)unbox_ptr(pv);
    if (pat->len == 0) {
        a->v[0] = box_num(1.0);
        a->v[1] = box_num(0.0);
        a->nres = 2;
        return 0;
    }
    double d = 0;
    int64_t init = 1;
    if (arg_num(a, 2, &d)) { init = (int64_t)d; }
    if (init < 1) { init = 1; }
    if (init > (int64_t)s->len + 1) {
        a->v[0] = LJX_NIL;
        a->nres = 1;
        return 0;
    }
    for (uint32_t i = (uint32_t)init - 1; i + pat->len <= s->len; i++) {
        if (memcmp(s->data + i, pat->data, pat->len) == 0) {
            a->v[0] = box_num((double)(i + 1));
            a->v[1] = box_num((double)(i + pat->len));
            a->nres = 2;
            return 0;
        }
    }
    a->v[0] = LJX_NIL;
    a->nres = 1;
    return 0;
}

/* gsub over literal (non-pattern) search strings, function/replacement
 * values: string.gsub("hello world","o","0") -> "hell0 w0rld", 2 */
static int cf_str_gsub(CArgs *a) {
    Value sv = arg(a, 0);
    Value pv = arg(a, 1);
    if (val_tag(sv) != LJX_TAG_STR || val_tag(pv) != LJX_TAG_STR) { return -1; }
    const String *s = (const String *)unbox_ptr(sv);
    const String *pat = (const String *)unbox_ptr(pv);
    Value rep = arg(a, 2);
    uint32_t maxn = (uint32_t)~0u;
    double d = 0;
    if (arg_num(a, 3, &d)) { maxn = (uint32_t)d; }
    /* pass 1: count matches */
    uint32_t count = 0;
    uint64_t outlen = 0;
    uint32_t i = 0;
    while (i + pat->len <= s->len && count < maxn) {
        if (pat->len > 0 && memcmp(s->data + i, pat->data, pat->len) == 0) {
            count++;
            if (val_tag(rep) == LJX_TAG_STR) {
                outlen += ((const String *)unbox_ptr(rep))->len;
            } else {
                char buf[128];
                tostring(rep, buf, sizeof buf);
                outlen += strlen(buf);
            }
            i += pat->len > 0 ? pat->len : 1;
        } else {
            outlen++;
            i++;
        }
    }
    outlen += s->len - i;
    char *out = (char *)ljx_mem_alloc((size_t)outlen + 1);
    uint64_t off = 0;
    i = 0;
    uint32_t done = 0;
    while (i + pat->len <= s->len && done < maxn) {
        if (pat->len > 0 && memcmp(s->data + i, pat->data, pat->len) == 0) {
            done++;
            if (val_tag(rep) == LJX_TAG_STR) {
                const String *r = (const String *)unbox_ptr(rep);
                memcpy(out + off, r->data, r->len);
                off += r->len;
            } else {
                char buf[128];
                tostring(rep, buf, sizeof buf);
                size_t l = strlen(buf);
                memcpy(out + off, buf, l);
                off += l;
            }
            i += pat->len > 0 ? pat->len : 1;
        } else {
            out[off++] = s->data[i++];
        }
    }
    memcpy(out + off, s->data + i, s->len - i);
    outlen = off + (s->len - i);
    out[outlen] = '\0';
    String *rs = ljx_str_new(a->L, out, (uint32_t)outlen);
    ljx_mem_free(out, (size_t)outlen + 1);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->v[1] = box_num((double)done);
    a->nres = 2;
    return 0;
}

/* os.date: fixed subset (format string with %Y %m %d %H %M %S, !UTC when
 * the format starts with '!'; no locale) */
static int cf_date(CArgs *a) {
    const char *fmt = "%c";
    time_t now = time(NULL);
    bool utc = false;
    Value fv = arg(a, 0);
    if (val_tag(fv) == LJX_TAG_STR) {
        const String *s = (const String *)unbox_ptr(fv);
        if (s->len > 0 && s->data[0] == '!') {
            utc = true;
            fmt = s->data + 1;
        } else {
            fmt = s->data;
        }
    }
    struct tm tmv;
    if (utc) {
        gmtime_r(&now, &tmv);
    } else {
        localtime_r(&now, &tmv);
    }
    char out[128];
    size_t olen = 0;
    for (uint32_t i = 0; fmt[i] != '\0' && olen + 16 < sizeof out; i++) {
        if (fmt[i] != '%') {
            out[olen++] = fmt[i];
            continue;
        }
        i++;
        switch (fmt[i]) {
        case 'Y': olen += (size_t)snprintf(out + olen, sizeof out - olen,
                     "%d", tmv.tm_year + 1900); break;
        case 'm': olen += (size_t)snprintf(out + olen, sizeof out - olen,
                     "%02d", tmv.tm_mon + 1); break;
        case 'd': olen += (size_t)snprintf(out + olen, sizeof out - olen,
                     "%02d", tmv.tm_mday); break;
        case 'H': olen += (size_t)snprintf(out + olen, sizeof out - olen,
                     "%02d", tmv.tm_hour); break;
        case 'M': olen += (size_t)snprintf(out + olen, sizeof out - olen,
                     "%02d", tmv.tm_min); break;
        case 'S': olen += (size_t)snprintf(out + olen, sizeof out - olen,
                     "%02d", tmv.tm_sec); break;
        default: out[olen++] = fmt[i]; break;
        }
    }
    out[olen] = '\0';
    String *rs = ljx_str_new(a->L, out, (uint32_t)olen);
    a->v[0] = box_ptr(LJX_TAG_STR, rs);
    a->nres = 1;
    return 0;
}


static CFunc *cfnew(lua_State *L, int (*fn)(CArgs *), const char *name) {
    CFunc *cf = (CFunc *)ljx_mem_alloc(sizeof(CFunc));
    cf->g.type = GO_CFUN;
    cf->g.flags = 0;
    cf->g.gnext = L->all;
    L->all = (GCobj *)cf;
    cf->g.size = sizeof(CFunc);
    cf->fn = fn;
    cf->name = name;
    L->bytes += sizeof(CFunc);
    return cf;
}

/* pairs iterator: next(state=t, control=prev_key or nil)
 * walks array keys then hash entries; returns k, v or nil to stop */
static int cf_next(CArgs *a) {
    if (a->n < 1) { return -1; }
    Value tv = a->v[0];
    if (val_tag(tv) != LJX_TAG_TAB) { return -1; }
    const Table *t = (const Table *)unbox_ptr(tv);
    Value ctl = a->n >= 2 ? a->v[1] : LJX_NIL;
    uint64_t from = 0;
    bool have = false;
    if (ctl == LJX_NIL) {
        from = 0;
    } else if (val_isnum(ctl)) {
        double d = val_num(ctl);
        from = (d >= 1.0) ? (uint64_t)d : 0;
        have = true;
    } else {
        /* string/other key: hash phase; find its slot to resume after */
        have = true;
        from = UINT64_MAX;
    }
    /* array part scan */
    if (!have || from < t->asize) {
        uint64_t start = have ? from : 0;
        for (uint64_t i = start; i < t->asize; i++) {
            if (t->array[i] != LJX_NIL) {
                a->v[0] = box_num((double)(i + 1));
                a->v[1] = t->array[i];
                a->nres = 2;
                return 0;
            }
        }
    }
    /* hash part scan: order is an implementation detail (LJX 12.1);
     * resume after the control key wherever it lives: numeric keys that
     * fell outside the array part are located directly */
    if (t->hmask != 0) {
        uint32_t hs = 0;
        if (have) {
            for (uint32_t i = 0; i <= t->hmask; i++) {
                if (t->ctrl[i] != 0 && t->hkeys[i] == ctl) { hs = i + 1; }
            }
        }
        for (uint32_t i = hs; i <= t->hmask; i++) {
            if (t->ctrl[i] != 0 && t->hkeys[i] != LJX_NIL) {
                a->v[0] = t->hkeys[i];
                a->v[1] = t->hvals[i];
                a->nres = 2;
                return 0;
            }
        }
    }
    a->v[0] = LJX_NIL;
    a->nres = 1;
    return 0;
}

static int cf_pairs(CArgs *a) {
    if (a->n < 1 || val_tag(a->v[0]) != LJX_TAG_TAB) { return -1; }
    /* generic-for triple: iterator, state, initial control; the state
     * is the table argument itself */
    Value t = a->v[0];
    a->v[0] = box_ptr(LJX_TAG_CFUN, cfnew(a->L, cf_next, "next"));
    a->v[1] = t;
    a->v[2] = LJX_NIL;
    a->nres = 3;
    return 0;
}

/* register name.f where name is a string-keyed subtable in globals */
static void reg(lua_State *L, const char *table, const char *fname,
                int (*fn)(CArgs *)) {
    Value tv = ljx_global_get(L, ljx_str_new(L, table,
                                             (uint32_t)strlen(table)));
    Table *t;
    if (val_tag(tv) != LJX_TAG_TAB) {
        t = ljx_tab_new(L, 0, 8);
        ljx_global_set(L, ljx_str_new(L, table, (uint32_t)strlen(table)),
                       box_ptr(LJX_TAG_TAB, t));
    } else {
        t = (Table *)unbox_ptr(tv);
    }
    String *k = ljx_str_new(L, fname, (uint32_t)strlen(fname));
    ljx_tab_set(L, t, box_ptr(LJX_TAG_STR, k),
                box_ptr(LJX_TAG_CFUN, cfnew(L, fn, fname)));
}

void ljx_lib_init(lua_State *L) {
    ljx_global_set(L, ljx_str_new(L, "print", 5),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_print, "print")));
    ljx_global_set(L, ljx_str_new(L, "write", 5),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_write, "write")));
    ljx_global_set(L, ljx_str_new(L, "clock", 5),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_clock, "clock")));
    ljx_global_set(L, ljx_str_new(L, "time", 4),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_time, "time")));
    ljx_global_set(L, ljx_str_new(L, "tonumber", 8),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_tonumber, "tonumber")));
    ljx_global_set(L, ljx_str_new(L, "tostring", 8),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_tostring, "tostring")));
    ljx_global_set(L, ljx_str_new(L, "type", 4),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_type, "type")));
    ljx_global_set(L, ljx_str_new(L, "pairs", 5),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_pairs, "pairs")));
    ljx_global_set(L, ljx_str_new(L, "ipairs", 6),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_ipairs, "ipairs")));
    ljx_global_set(L, ljx_str_new(L, "select", 6),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_select, "select")));
    ljx_global_set(L, ljx_str_new(L, "unpack", 6),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_unpack, "unpack")));
    ljx_global_set(L, ljx_str_new(L, "error", 5),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_error, "error")));
    ljx_global_set(L, ljx_str_new(L, "pcall", 5),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_pcall, "pcall")));
    ljx_global_set(L, ljx_str_new(L, "assert", 6),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_assert, "assert")));
    ljx_global_set(L, ljx_str_new(L, "rawget", 6),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_rawget, "rawget")));
    ljx_global_set(L, ljx_str_new(L, "rawset", 6),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_rawset, "rawset")));
    ljx_global_set(L, ljx_str_new(L, "rawequal", 8),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_rawequal, "rawequal")));
    ljx_global_set(L, ljx_str_new(L, "setmetatable", 12),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_setmetatable, "setmetatable")));
    ljx_global_set(L, ljx_str_new(L, "getmetatable", 12),
        box_ptr(LJX_TAG_CFUN, cfnew(L, cf_getmetatable, "getmetatable")));

    reg(L, "math", "sqrt", cf_sqrt);
    reg(L, "math", "floor", cf_floor);
    reg(L, "math", "ceil", cf_ceil);
    reg(L, "math", "abs", cf_abs);
    reg(L, "math", "sin", cf_sin);
    reg(L, "math", "cos", cf_cos);
    reg(L, "math", "tan", cf_tan);
    reg(L, "math", "exp", cf_exp);
    reg(L, "math", "log", cf_log);
    reg(L, "math", "pow", cf_pow);
    reg(L, "math", "fmod", cf_fmod);
    reg(L, "math", "max", cf_max);
    reg(L, "math", "min", cf_min);

    /* math.pi is a plain value entry */
    Value mv = ljx_global_get(L, ljx_str_new(L, "math", 4));
    if (val_tag(mv) == LJX_TAG_TAB) {
        Table *mt = (Table *)unbox_ptr(mv);
        ljx_tab_set(L, mt,
            box_ptr(LJX_TAG_STR, ljx_str_new(L, "pi", 2)),
            box_num(3.14159265358979323846));
    }
    reg(L, "string", "format", cf_format);
    reg(L, "string", "rep", cf_str_rep);
    reg(L, "string", "sub", cf_str_sub);
    reg(L, "string", "upper", cf_str_upper);
    reg(L, "string", "lower", cf_str_lower);
    reg(L, "string", "len", cf_str_len);
    reg(L, "string", "byte", cf_str_byte);
    reg(L, "string", "char", cf_str_char);
    reg(L, "string", "reverse", cf_str_reverse);
    reg(L, "string", "find", cf_str_find);
    reg(L, "string", "gsub", cf_str_gsub);

    reg(L, "table", "insert", cf_tab_insert);
    reg(L, "table", "remove", cf_tab_remove);
    reg(L, "table", "concat", cf_tab_concat);
    reg(L, "table", "getn", cf_tab_getn);
    reg(L, "table", "sort", cf_tab_sort);

    reg(L, "io", "write", cf_write);
    reg(L, "os", "clock", cf_clock);
    reg(L, "os", "time", cf_time);
    reg(L, "os", "date", cf_date);

    /* _G: the globals table itself (5.1 idiom for self-reference) */
    ljx_global_set(L, ljx_str_new(L, "_G", 2),
                   box_ptr(LJX_TAG_TAB, L->gtab));
}
