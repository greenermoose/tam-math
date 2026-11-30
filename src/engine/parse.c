/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A recursive-descent parser to a tree (arch/engine.md has the
 * grammar). Lowest to highest:
 *
 *   relation   sum (= ≠ < ≤ > ≥) sum ...      chains: 0 < x < 1
 *   bits       shift (& and or xor) shift ...
 *   shift      sum (<< >>) sum ...
 *   sum        product (+ -) product ...
 *   product    unary (* / mod, or nothing: 2x, 3(x+1)) unary ...
 *   unary      - + ~ not √ ∛, then power
 *   power      postfix ^ unary                 right to left: 2^3^2
 *   postfix    primary ! % ² ³ °
 *   primary    number, name, name(args), (expr), (a, b[, c]), |expr|
 *
 * A function name with no parenthesis takes the implicit product that
 * follows it: sin 2x is sin(2x), and sin x / 2 is sin(x) / 2. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <tam_arena.h>

#include "engine.h"

struct parser {
	const char *src;
	size_t pos;
	struct tm_token tok;
	tam_arena_t *arena;
	struct tm_error *err;
	int depth;
	int abs_depth;
	bool failed;
};

void tm_set_err(struct tm_error *err, enum tm_err code, size_t pos,
	const char *fmt, ...)
{
	if (err == NULL || err->code != TM_OK)
		return;
	err->code = code;
	err->pos = pos;
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(err->msg, sizeof err->msg, fmt, ap);
	va_end(ap);
}

static void next(struct parser *p)
{
	tm_lex(p->src, &p->pos, &p->tok);
}

static bool fail(struct parser *p, size_t pos, const char *fmt, const char *arg)
{
	if (!p->failed) {
		p->failed = true;
		tm_set_err(p->err, TM_ERR_SYNTAX, pos, fmt, arg);
	}
	return false;
}

static struct tm_node *node(struct parser *p, enum tm_kind kind, size_t pos,
	size_t nargs)
{
	struct tm_node *n = tam_arena_alloc_zero(p->arena, sizeof *n);
	if (n == NULL)
		return NULL;
	n->kind = kind;
	n->pos = pos;
	n->nargs = nargs;
	if (nargs > 0) {
		n->args = tam_arena_alloc_zero(p->arena, nargs * sizeof *n->args);
		if (n->args == NULL)
			return NULL;
	}
	return n;
}

static struct tm_node *binary(struct parser *p, enum tm_kind kind, size_t pos,
	struct tm_node *a, struct tm_node *b)
{
	if (a == NULL || b == NULL)
		return NULL;
	struct tm_node *n = node(p, kind, pos, 2);
	if (n != NULL) {
		n->args[0] = a;
		n->args[1] = b;
	}
	return n;
}

static struct tm_node *unary_node(struct parser *p, enum tm_kind kind,
	size_t pos, struct tm_node *a)
{
	if (a == NULL)
		return NULL;
	struct tm_node *n = node(p, kind, pos, 1);
	if (n != NULL)
		n->args[0] = a;
	return n;
}

static struct tm_node *call1(struct parser *p, const char *name, size_t pos,
	struct tm_node *a)
{
	struct tm_node *n = unary_node(p, TM_CALL, pos, a);
	if (n != NULL)
		n->name = tam_arena_strdup(p->arena, name);
	return n;
}

static bool is_word(const struct tm_token *t, const char *w)
{
	return t->type == TK_IDENT && strcmp(t->text, w) == 0;
}

static bool keyword(const struct tm_token *t)
{
	return is_word(t, "mod") || is_word(t, "and") || is_word(t, "or") ||
		is_word(t, "xor") || is_word(t, "not");
}

static struct tm_node *parse_relation(struct parser *p);
static bool starts_factor(const struct parser *p);
static struct tm_node *parse_unary(struct parser *p);
static struct tm_node *parse_product(struct parser *p, bool implicit_only);

static bool enter(struct parser *p)
{
	if (++p->depth > TM_MAX_DEPTH) {
		if (!p->failed) {
			p->failed = true;
			tm_set_err(p->err, TM_ERR_DEPTH, p->tok.pos,
				"nested too deeply");
		}
		return false;
	}
	return true;
}

static bool expect_close(struct parser *p, size_t open)
{
	if (p->tok.type == TK_RPAREN) {
		next(p);
		return true;
	}
	if (p->tok.type == TK_END)
		return fail(p, open, "%s", "a bracket is not closed");
	return fail(p, p->tok.pos, "%s", "expected a closing bracket");
}

/* After a name: (args) for a call, or a bare function argument. */
static struct tm_node *parse_call(struct parser *p, const char *name, size_t pos)
{
	size_t open = p->tok.pos;
	next(p);
	struct tm_node *args[16];
	size_t n = 0;
	if (p->tok.type != TK_RPAREN) {
		for (;;) {
			if (n == sizeof args / sizeof args[0]) {
				fail(p, p->tok.pos, "%s", "too many arguments");
				return NULL;
			}
			int saved = p->abs_depth;
			p->abs_depth = 0;
			args[n] = parse_relation(p);
			p->abs_depth = saved;
			if (args[n++] == NULL)
				return NULL;
			if (p->tok.type != TK_COMMA)
				break;
			next(p);
		}
	}
	if (!expect_close(p, open))
		return NULL;
	struct tm_node *c = node(p, TM_CALL, pos, n);
	if (c == NULL)
		return NULL;
	c->name = tam_arena_strdup(p->arena, name);
	if (n > 0)
		memcpy(c->args, args, n * sizeof *args);
	return c;
}

static struct tm_node *parse_primary(struct parser *p)
{
	struct tm_token t = p->tok;
	switch (t.type) {
	case TK_NUM: {
		next(p);
		struct tm_node *n = node(p, TM_NUM, t.pos, 0);
		if (n != NULL) {
			n->num = t.num;
			n->base = t.base;
		}
		return n;
	}
	case TK_IDENT: {
		if (keyword(&t)) {
			fail(p, t.pos, "'%s' needs something before it", t.text);
			return NULL;
		}
		next(p);
		if (p->tok.type == TK_LPAREN && p->tok.pos == t.pos + t.len)
			return parse_call(p, t.text, t.pos);
		const struct tm_builtin *b = tm_builtin_find(t.text);
		if (b != NULL && b->min_args == 1 && p->tok.type == TK_LPAREN)
			return parse_call(p, t.text, t.pos);
		if (b != NULL && b->min_args >= 1) {
			/* sin x, ln 2, sin 2x */
			if (!starts_factor(p) && p->tok.type != TK_MINUS &&
			    p->tok.type != TK_PLUS && p->tok.type != TK_TILDE) {
				fail(p, t.pos, "%s needs an argument", t.text);
				return NULL;
			}
			if (b->min_args > 1) {
				fail(p, t.pos, "%s needs brackets around its arguments", t.text);
				return NULL;
			}
			struct tm_node *arg = parse_product(p, true);
			return arg != NULL ? call1(p, t.text, t.pos, arg) : NULL;
		}
		struct tm_node *n = node(p, TM_VAR, t.pos, 0);
		if (n != NULL)
			n->name = tam_arena_strdup(p->arena, t.text);
		return n;
	}
	case TK_LPAREN: {
		next(p);
		int saved = p->abs_depth;
		p->abs_depth = 0;
		struct tm_node *items[3];
		size_t n = 0;
		for (;;) {
			items[n] = parse_relation(p);
			if (items[n++] == NULL) {
				p->abs_depth = saved;
				return NULL;
			}
			if (p->tok.type != TK_COMMA)
				break;
			if (n == 3) {
				fail(p, p->tok.pos, "%s", "a point has two or three coordinates");
				return NULL;
			}
			next(p);
		}
		p->abs_depth = saved;
		if (!expect_close(p, t.pos))
			return NULL;
		if (n == 1)
			return items[0];
		struct tm_node *tuple = node(p, TM_TUPLE, t.pos, n);
		if (tuple != NULL)
			memcpy(tuple->args, items, n * sizeof *items);
		return tuple;
	}
	case TK_BAR: {
		next(p);
		p->abs_depth++;
		struct tm_node *inner = parse_relation(p);
		p->abs_depth--;
		if (inner == NULL)
			return NULL;
		if (p->tok.type != TK_BAR) {
			fail(p, t.pos, "%s", "an absolute value | is not closed");
			return NULL;
		}
		next(p);
		return call1(p, "abs", t.pos, inner);
	}
	case TK_END:
		fail(p, t.pos, "%s", "something is missing at the end");
		return NULL;
	case TK_BAD:
		fail(p, t.pos, "%s", "this character is not understood");
		return NULL;
	default:
		fail(p, t.pos, "%s", "a number or name was expected here");
		return NULL;
	}
}

static struct tm_node *parse_postfix(struct parser *p)
{
	struct tm_node *n = parse_primary(p);
	while (n != NULL) {
		size_t pos = p->tok.pos;
		switch (p->tok.type) {
		case TK_BANG:
			next(p);
			n = unary_node(p, TM_FACT, pos, n);
			break;
		case TK_PERCENT:
			next(p);
			n = unary_node(p, TM_PERCENT, pos, n);
			break;
		case TK_DEGREE:
			next(p);
			n = unary_node(p, TM_DEGREES, pos, n);
			break;
		case TK_SQUARE:
		case TK_CUBE: {
			bool square = p->tok.type == TK_SQUARE;
			next(p);
			struct tm_node *e = node(p, TM_NUM, pos, 0);
			if (e == NULL)
				return NULL;
			e->num = square ? 2 : 3;
			e->base = 10;
			n = binary(p, TM_POW, pos, n, e);
			break;
		}
		default:
			return n;
		}
	}
	return n;
}

static struct tm_node *parse_power(struct parser *p)
{
	struct tm_node *base = parse_postfix(p);
	if (base == NULL || p->tok.type != TK_CARET)
		return base;
	size_t pos = p->tok.pos;
	next(p);
	if (!enter(p))
		return NULL;
	struct tm_node *exp = parse_unary(p);
	p->depth--;
	return binary(p, TM_POW, pos, base, exp);
}

static struct tm_node *parse_unary(struct parser *p)
{
	if (!enter(p))
		return NULL;
	struct tm_token t = p->tok;
	struct tm_node *n;
	switch (t.type) {
	case TK_MINUS:
		next(p);
		n = unary_node(p, TM_NEG, t.pos, parse_unary(p));
		break;
	case TK_PLUS:
		next(p);
		n = parse_unary(p);
		break;
	case TK_TILDE:
		next(p);
		n = unary_node(p, TM_NOT, t.pos, parse_unary(p));
		break;
	case TK_SQRT:
	case TK_CBRT:
		next(p);
		n = call1(p, t.type == TK_SQRT ? "sqrt" : "cbrt", t.pos, parse_unary(p));
		break;
	default:
		if (is_word(&t, "not")) {
			next(p);
			n = unary_node(p, TM_NOT, t.pos, parse_unary(p));
		} else {
			n = parse_power(p);
		}
		break;
	}
	p->depth--;
	return n;
}

/* Can the token start a factor written right after another one? */
static bool starts_factor(const struct parser *p)
{
	switch (p->tok.type) {
	case TK_NUM: case TK_LPAREN: case TK_SQRT: case TK_CBRT:
		return true;
	case TK_IDENT:
		return !keyword(&p->tok);
	case TK_BAR:
		return p->abs_depth == 0;
	default:
		return false;
	}
}

/* sin x cos x is sin(x) cos(x): a bare argument stops at the next
 * function name. */
static bool bare_function(const struct parser *p)
{
	const struct tm_builtin *b = p->tok.type == TK_IDENT ?
		tm_builtin_find(p->tok.text) : NULL;
	return b != NULL && b->min_args >= 1;
}

static struct tm_node *parse_product(struct parser *p, bool implicit_only)
{
	struct tm_node *n = parse_unary(p);
	while (n != NULL) {
		size_t pos = p->tok.pos;
		enum tm_kind kind;
		if (!implicit_only && p->tok.type == TK_STAR) {
			kind = TM_MUL;
		} else if (!implicit_only && p->tok.type == TK_SLASH) {
			kind = TM_DIV;
		} else if (!implicit_only && is_word(&p->tok, "mod")) {
			kind = TM_MOD;
		} else if (starts_factor(p) && !(implicit_only && bare_function(p))) {
			/* Two plain numbers side by side are a typo, not 2 × 3. */
			if (p->tok.type == TK_NUM && n->kind == TM_NUM) {
				fail(p, p->tok.pos, "%s", "two numbers with nothing between them");
				return NULL;
			}
			n = binary(p, TM_MUL, pos, n, parse_unary(p));
			continue;
		} else {
			return n;
		}
		next(p);
		n = binary(p, kind, pos, n, parse_unary(p));
	}
	return n;
}

static struct tm_node *parse_sum(struct parser *p)
{
	struct tm_node *n = parse_product(p, false);
	while (n != NULL && (p->tok.type == TK_PLUS || p->tok.type == TK_MINUS)) {
		enum tm_kind kind = p->tok.type == TK_PLUS ? TM_ADD : TM_SUB;
		size_t pos = p->tok.pos;
		next(p);
		n = binary(p, kind, pos, n, parse_product(p, false));
	}
	return n;
}

static struct tm_node *parse_shift(struct parser *p)
{
	struct tm_node *n = parse_sum(p);
	while (n != NULL && (p->tok.type == TK_SHL || p->tok.type == TK_SHR)) {
		enum tm_kind kind = p->tok.type == TK_SHL ? TM_SHL : TM_SHR;
		size_t pos = p->tok.pos;
		next(p);
		n = binary(p, kind, pos, n, parse_sum(p));
	}
	return n;
}

static struct tm_node *parse_bits(struct parser *p)
{
	struct tm_node *n = parse_shift(p);
	while (n != NULL) {
		enum tm_kind kind;
		if (p->tok.type == TK_AMP || is_word(&p->tok, "and"))
			kind = TM_AND;
		else if (is_word(&p->tok, "or"))
			kind = TM_OR;
		else if (is_word(&p->tok, "xor"))
			kind = TM_XOR;
		else
			return n;
		size_t pos = p->tok.pos;
		next(p);
		n = binary(p, kind, pos, n, parse_shift(p));
	}
	return n;
}

static bool relation_kind(enum tm_tok t, enum tm_kind *kind)
{
	switch (t) {
	case TK_EQ: *kind = TM_EQ; return true;
	case TK_NE: *kind = TM_NE; return true;
	case TK_LT: *kind = TM_LT; return true;
	case TK_LE: *kind = TM_LE; return true;
	case TK_GT: *kind = TM_GT; return true;
	case TK_GE: *kind = TM_GE; return true;
	default: return false;
	}
}

static struct tm_node *parse_relation(struct parser *p)
{
	if (!enter(p))
		return NULL;
	struct tm_node *n = parse_bits(p);
	enum tm_kind kind;
	int count = 0;
	while (n != NULL && relation_kind(p->tok.type, &kind)) {
		size_t pos = p->tok.pos;
		next(p);
		/* "2+3=" on a desk calculator means "show me". */
		if (kind == TM_EQ && p->tok.type == TK_END && count == 0 &&
		    p->depth == 1)
			break;
		if (++count > 2) {
			fail(p, pos, "%s", "at most two comparisons in a row");
			return NULL;
		}
		n = binary(p, kind, pos, n, parse_bits(p));
	}
	p->depth--;
	return n;
}

struct tm_expr *tm_parse(const char *src, struct tm_error *err)
{
	struct tm_error local = { 0 };
	if (err == NULL)
		err = &local;
	memset(err, 0, sizeof *err);
	if (src == NULL)
		src = "";
	struct tm_expr *e = calloc(1, sizeof *e);
	tam_arena_t *arena = tam_arena_new(4096);
	if (e == NULL || arena == NULL) {
		free(e);
		tam_arena_free(arena);
		tm_set_err(err, TM_ERR_LIMIT, 0, "out of memory");
		return NULL;
	}
	e->arena = arena;
	e->source = tam_arena_strdup(arena, src);
	struct parser p = { .src = e->source, .arena = arena, .err = err };
	next(&p);
	if (p.tok.type == TK_END) {
		tm_set_err(err, TM_ERR_SYNTAX, 0, "nothing to calculate");
		tm_expr_free(e);
		return NULL;
	}
	e->root = parse_relation(&p);
	if (e->root != NULL && p.tok.type != TK_END) {
		if (p.tok.type == TK_RPAREN)
			fail(&p, p.tok.pos, "%s", "a closing bracket has no opening one");
		else if (p.tok.type == TK_BAR)
			fail(&p, p.tok.pos, "%s", "an absolute value | has no opening one");
		else
			fail(&p, p.tok.pos, "%s", "this does not fit here");
		e->root = NULL;
	}
	if (e->root == NULL) {
		if (err->code == TM_OK)
			tm_set_err(err, TM_ERR_LIMIT, 0, "out of memory");
		tm_expr_free(e);
		return NULL;
	}
	return e;
}

void tm_expr_free(struct tm_expr *e)
{
	if (e == NULL)
		return;
	tam_arena_free(e->arena);
	free(e);
}
