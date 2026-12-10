#include "lex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const keywords[] = {
    "and", "break", "do", "else", "elseif", "end", "false", "for",
    "function", "if", "in", "local", "nil", "not", "or", "repeat",
    "return", "then", "true", "until", "while"
};

void ljx_lex_init(Lexer *lx, const char *src, size_t len, const char *name) {
    lx->src = src;
    lx->pos = 0;
    lx->len = len;
    lx->line = 1;
    lx->chunkname = name;
    lx->sbuf = NULL;
    lx->scap = 0;
    lx->errbuf[0] = '\0';
    lx->has_err = 0;
    lx->t.kind = TK_EOF;
}

const char *ljx_lex_err(Lexer *lx) { return lx->errbuf; }

static int fail(Lexer *lx, const char *msg) {
    lx->has_err = 1;
    if (!lx->has_err) {
        snprintf(lx->errbuf, sizeof lx->errbuf, "%s:%u: %s", lx->chunkname,
                 lx->line, msg);
    }
    lx->t.kind = TK_EOF;
    return 0;
}

static int buf_reserve(Lexer *lx, uint32_t n) {
    if (n <= lx->scap) { return 1; }
    if (n > 0x40000000u) { fail(lx, "string too long"); return 0; }
    uint32_t cap = lx->scap ? lx->scap : 64;
    while (cap < n) { cap *= 2; }
    char *p = (char *)ljx_mem_realloc(lx->sbuf, (size_t)cap);
    if (p == NULL) { fail(lx, "out of memory"); return 0; }
    lx->sbuf = p;
    lx->scap = cap;
    return 1;
}

static int cur(Lexer *lx) { return lx->pos < lx->len ? (unsigned char)lx->src[lx->pos] : -1; }
static int peek(Lexer *lx) { return lx->pos + 1 < lx->len ? (unsigned char)lx->src[lx->pos + 1] : -1; }

static void adv(Lexer *lx) {
    if (lx->src[lx->pos] == '\n') { lx->line++; }
    lx->pos++;
}

/* count '=' between the bracket at pos and its partner; returns level or -1 if
 * pos does not start a [=*[ opener */
static long bracket_level(Lexer *lx) {
    if (cur(lx) != '[') { return -1; }
    size_t p = lx->pos + 1;
    long n = 0;
    while (p < lx->len && lx->src[p] == '=') { n++; p++; }
    if (p < lx->len && lx->src[p] == '[') { return n; }
    return -1;
}

/* scan a long bracketed body; keep_body copies it into lx->sbuf.  returns the
 * level, or -2 on error */
static int scan_long(Lexer *lx, int keep_body) {
    long lvl = bracket_level(lx);
    if (lvl < 0) { return -1; }
    /* skip opening run: [ =* [ */
    lx->pos += 2 + (size_t)lvl;
    if (cur(lx) == '\r') { adv(lx); }
    if (cur(lx) == '\n') { adv(lx); }
    size_t start = lx->pos;
    uint32_t n = 0;
    for (;;) {
        if (lx->pos >= lx->len) { fail(lx, "unfinished long string/comment"); return -2; }
        char c = lx->src[lx->pos];
        if (c == ']') {
            size_t p = lx->pos + 1;
            long m = 0;
            while (p < lx->len && lx->src[p] == '=') { m++; p++; }
            if (m == lvl && p < lx->len && lx->src[p] == ']') {
                if (keep_body) {
                    n = (uint32_t)(lx->pos - start);
                    if (!buf_reserve(lx, n + 1)) { return -2; }
                    memcpy(lx->sbuf, lx->src + start, n);
                    lx->t.kind = TK_STR;
                    lx->t.str = lx->sbuf;
                    lx->t.len = n;
                }
                lx->pos = p + 1;
                return (int)lvl;
            }
        }
        adv(lx);
    }
}

static int scan_esc(Lexer *lx) {
    int c = cur(lx);
    switch (c) {
    case 'a': lx->pos++; return 7;
    case 'b': lx->pos++; return 8;
    case 'f': lx->pos++; return 12;
    case 'n': lx->pos++; return 10;
    case 'r': lx->pos++; return 13;
    case 't': lx->pos++; return 9;
    case 'v': lx->pos++; return 11;
    case '\\': case '"': case '\'': lx->pos++; return c;
    case '\n': adv(lx); return 10;
    case '\r':
        if (peek(lx) == '\n') { lx->pos += 2; lx->line++; return 10; }
        lx->pos++; return 13;
    default: break;
    }
    if (c >= '0' && c <= '9') {
        int v = 0;
        int nd = 0;
        while (nd < 3 && cur(lx) >= '0' && cur(lx) <= '9') {
            v = v * 10 + (cur(lx) - '0');
            if (v > 255) { return -1; }
            lx->pos++;
            nd++;
        }
        return v;
    }
    return -1;
}

static int scan_string(Lexer *lx, int q) {
    /* the caller already consumed the opening quote */
    uint32_t n = 0;
    for (;;) {
        if (!buf_reserve(lx, n + 1)) { return 0; }
        if (lx->pos >= lx->len) { return fail(lx, "unfinished string"); }
        char c = lx->src[lx->pos];
        if (c == q) {
            lx->pos++;
            lx->t.kind = TK_STR;
            lx->t.str = lx->sbuf;
            lx->t.len = n;
            return 1;
        }
        if (c == '\n') { return fail(lx, "unfinished string"); }
        if (c == '\\') {
            lx->pos++;
            int e = scan_esc(lx);
            if (e < 0) { return fail(lx, "invalid escape sequence"); }
            lx->sbuf[n++] = (char)e;
            continue;
        }
        if (c == '\r' && peek(lx) == '\n') {
            lx->sbuf[n++] = '\n';
            adv(lx);
            adv(lx);
            continue;
        }
        lx->sbuf[n++] = c;
        adv(lx);
    }
}

static int scan_number(Lexer *lx) {
    char buf[224];
    uint32_t n = 0;
    if (cur(lx) == '0' && (peek(lx) == 'x' || peek(lx) == 'X')) {
        lx->pos += 2;
        while (n + 2 < sizeof buf) {
            int c = cur(lx);
            if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                (c >= 'A' && c <= 'F')) {
                buf[n++] = (char)c;
                lx->pos++;
            } else { break; }
        }
        if (n == 0) { return fail(lx, "malformed number"); }
        if (n > 16) { return fail(lx, "malformed number"); }
        uint64_t v = 0;
        for (uint32_t i = 0; i < n; i++) {
            unsigned char ch = (unsigned char)buf[i];
            uint32_t d = (uint32_t)((ch <= '9') ? ch - '0' : (ch | 0x20) - 'a' + 10);
            if (v > (UINT64_MAX >> 4)) { return fail(lx, "malformed number"); }
            v = v * 16u + d;
        }
        lx->t.kind = TK_NUM;
        lx->t.num = (double)v;
        return 1;
    }
    while (n + 2 < sizeof buf && cur(lx) >= '0' && cur(lx) <= '9') {
        buf[n++] = (char)cur(lx);
        lx->pos++;
    }
    if (cur(lx) == '.' && peek(lx) != '.') {
        if (n + 1 >= sizeof buf) { return fail(lx, "malformed number"); }
        buf[n++] = '.';
        lx->pos++;
        while (n + 2 < sizeof buf && cur(lx) >= '0' && cur(lx) <= '9') {
            buf[n++] = (char)cur(lx);
            lx->pos++;
        }
    }
    if (cur(lx) == 'e' || cur(lx) == 'E') {
        if (n + 3 >= sizeof buf) { return fail(lx, "malformed number"); }
        size_t save = lx->pos;
        uint32_t nsave = n;
        buf[n++] = 'e';
        lx->pos++;
        if (cur(lx) == '+' || cur(lx) == '-') { buf[n++] = (char)cur(lx); lx->pos++; }
        int nd = 0;
        while (n + 2 < sizeof buf && cur(lx) >= '0' && cur(lx) <= '9') {
            buf[n++] = (char)cur(lx);
            lx->pos++;
            nd++;
        }
        if (nd == 0) { lx->pos = save; n = nsave; }
    }
    if (n == 0) { return fail(lx, "malformed number"); }
    if (buf[n - 1] == 'e' || buf[n - 1] == '+' || buf[n - 1] == '-') {
        return fail(lx, "malformed number");
    }
    buf[n] = '\0';
    char *end = NULL;
    double d = strtod(buf, &end);
    if (end == NULL || *end != '\0') { return fail(lx, "malformed number"); }
    lx->t.kind = TK_NUM;
    lx->t.num = d;
    return 1;
}

void ljx_lex_next(Lexer *lx) {
    for (;;) {
        if (lx->pos >= lx->len) { lx->t.kind = TK_EOF; lx->t.line = lx->line; return; }
        char c = lx->src[lx->pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f') { lx->pos++; continue; }
        if (c == '\n') { adv(lx); continue; }
        lx->t.line = lx->line;
        if (c == '-' && peek(lx) == '-') {
            lx->pos += 2;
            if (bracket_level(lx) >= 0) {
                if (scan_long(lx, 0) == -2) { return; }
                continue;
            }
            while (lx->pos < lx->len && lx->src[lx->pos] != '\n') { lx->pos++; }
            continue;
        }
        if (c == '[') {
            if (bracket_level(lx) >= 0) {
                if (scan_long(lx, 1) == -2) { return; }
                return;
            }
            lx->t.kind = '[';
            lx->pos++;
            return;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            size_t s = lx->pos;
            while (lx->pos < lx->len) {
                char d = lx->src[lx->pos];
                if ((d >= 'a' && d <= 'z') || (d >= 'A' && d <= 'Z') ||
                    (d >= '0' && d <= '9') || d == '_') { lx->pos++; continue; }
                break;
            }
            size_t n = lx->pos - s;
            for (uint32_t k = 0; k < sizeof keywords / sizeof keywords[0]; k++) {
                if (strlen(keywords[k]) == n && memcmp(keywords[k], lx->src + s, n) == 0) {
                    lx->t.kind = TK_AND + (int)k;
                    return;
                }
            }
            lx->t.kind = TK_NAME;
            lx->t.str = lx->src + s;
            lx->t.len = (uint32_t)n;
            return;
        }
        if (c >= '0' && c <= '9') { scan_number(lx); return; }
        if (c == '.') {
            int p = peek(lx);
            if (p == '.') {
                if (lx->pos + 2 < lx->len && lx->src[lx->pos + 2] == '.') {
                    lx->pos += 3;
                    lx->t.kind = TK_DOTS;
                    return;
                }
                lx->pos += 2;
                lx->t.kind = TK_CONCAT;
                return;
            }
            if (p >= '0' && p <= '9') { scan_number(lx); return; }
            lx->t.kind = '.';
            lx->pos++;
            return;
        }
        lx->pos++;
        switch (c) {
        case '+': case '-': case '*': case '/': case '%': case '^':
        case '#': case '(': case ')': case '{': case '}': case ']':
        case ';': case ':': case ',':
            lx->t.kind = c;
            return;
        case '=':
            if (cur(lx) == '=') { lx->pos++; lx->t.kind = TK_EQ; return; }
            lx->t.kind = '=';
            return;
        case '~':
            if (cur(lx) == '=') { lx->pos++; lx->t.kind = TK_NE; return; }
            fail(lx, "unexpected symbol");
            return;
        case '<':
            if (cur(lx) == '=') { lx->pos++; lx->t.kind = TK_LE; return; }
            lx->t.kind = '<';
            return;
        case '>':
            if (cur(lx) == '=') { lx->pos++; lx->t.kind = TK_GE; return; }
            lx->t.kind = '>';
            return;
        case '"': case '\'':
            scan_string(lx, c);
            return;
        default:
            fail(lx, "unexpected symbol");
            return;
        }
    }
}
