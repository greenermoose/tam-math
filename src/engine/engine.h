/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared inside the engine only. */
#ifndef TM_ENGINE_H
#define TM_ENGINE_H
#include "tmath.h"

enum tm_tok {
	TK_END, TK_NUM, TK_IDENT,
	TK_PLUS, TK_MINUS, TK_STAR, TK_SLASH, TK_CARET, TK_BANG, TK_PERCENT,
	TK_LPAREN, TK_RPAREN, TK_COMMA, TK_BAR, TK_AMP, TK_TILDE,
	TK_SHL, TK_SHR, TK_EQ, TK_NE, TK_LT, TK_LE, TK_GT, TK_GE,
	TK_SQRT, TK_CBRT, TK_SQUARE, TK_CUBE, TK_DEGREE,
	TK_BAD
};

struct tm_token {
	enum tm_tok type;
	size_t pos, len;     /* in the source */
	tm_num num;          /* TK_NUM */
	unsigned base;       /* TK_NUM */
	char text[32];       /* TK_IDENT, normalized to UTF-8 */
};

/* Read the token at *pos and advance past it. Spaces are skipped. */
void tm_lex(const char *s, size_t *pos, struct tm_token *t);

/* Built-in lookup. */
struct tm_builtin {
	const char *name;
	int min_args, max_args;  /* max -1: any number */
	int id;
};
const struct tm_builtin *tm_builtin_find(const char *name);
bool tm_constant_find(const char *name, tm_num *value);
tm_num tm_call_builtin(int id, const tm_num *a, size_t n, struct tm_ctx *c,
	struct tm_error *err);

void tm_set_err(struct tm_error *err, enum tm_err code, size_t pos,
	const char *fmt, ...) __attribute__((format(printf, 4, 5)));

#define TM_MAX_DEPTH 200
#endif
