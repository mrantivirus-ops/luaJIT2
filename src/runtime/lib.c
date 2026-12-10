#include "ljx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <inttypes.h>

/* Base library: C functions installed into the globals table.  Each entry
 * reads the argument window through CArgs and writes its results back into
 * the same window (LJX-ARCH-001 14.2).  Formatted output stays out of the
 * hot path (HPCS 17); these helpers are invoked only from calls. */

static Value arg(const CArgs *a, uint32_t i) {
    return i < a->n ? a->v[i] : LJX_NIL;
}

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

/* number -> string with Lua 5.1's integral short form and %.14g */
static int fmt_num(double d, char *buf, size_t bufsz) {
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
            if (conv == 'f' && sl == 1) {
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
    reg(L, "os", "clock", cf_clock);
    reg(L, "os", "time", cf_time);
}
