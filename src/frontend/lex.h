#ifndef LJX_LEX_H
#define LJX_LEX_H

#include "ljx.h"

enum {
    TK_EOF = 0,
    /* printable single-char tokens keep their ASCII code */
    TK_NAME = 256, TK_NUM, TK_STR,
    TK_AND, TK_BREAK, TK_DO, TK_ELSE, TK_ELSEIF, TK_END, TK_FALSE,
    TK_FOR, TK_FUNCTION, TK_IF, TK_IN, TK_LOCAL, TK_NIL, TK_NOT,
    TK_OR, TK_REPEAT, TK_RETURN, TK_THEN, TK_TRUE, TK_UNTIL, TK_WHILE,
    TK_EQ, TK_NE, TK_LE, TK_GE, TK_CONCAT, TK_DOTS
};

typedef struct Token {
    int kind;
    double num;      /* TK_NUM */
    const char *str; /* TK_NAME: not zero terminated, use len; TK_STR: buf */
    uint32_t len;
    uint32_t line;
} Token;

typedef struct Lexer {
    const char *src;
    size_t pos, len;
    uint32_t line;
    const char *chunkname;
    char *sbuf;      /* growable scratch for the current TK_STR */
    uint32_t scap;
    char errbuf[192];
    int has_err;
    Token t;         /* current token */
} Lexer;

void ljx_lex_init(Lexer *lx, const char *src, size_t len, const char *name);
/* fills lx->t; on error sets has_err and t.kind = TK_EOF */
void ljx_lex_next(Lexer *lx);
const char *ljx_lex_err(Lexer *lx); /* returns message when has_err */

#endif
