/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Evaluate a tree in long double. Errors are values, never crashes:
 * a failed evaluation returns NaN with the first error recorded. Graph
 * code samples millions of points and simply skips the NaN ones. */
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "engine.h"

#define PI_L 3.141592653589793238462643383279502884L

static tm_num fail(struct tm_error *err, enum tm_err code, size_t pos,
	const char *msg)
{
	tm_set_err(err, code, pos, "%s", msg);
	return NAN;
}

static bool lookup_var(const struct tm_ctx *c, const char *name, tm_num *v)
{
	for (size_t i = 0; i < c->nvars; i++) {
		if (strcmp(c->vars[i].name, name) == 0) {
			*v = c->vars[i].value;
			return true;
		}
	}
	if (strcmp(name, "ans") == 0) {
		*v = c->ans;
		return true;
	}
	return false;
}

static const struct tm_func *lookup_func(const struct tm_ctx *c,
	const char *name)
{
	for (size_t i = 0; i < c->nfuncs; i++)
		if (strcmp(c->funcs[i].name, name) == 0)
			return &c->funcs[i];
	return NULL;
}

static bool lookup_bind(const struct tm_bind *b, size_t n, const char *name,
	tm_num *v)
{
	for (size_t i = n; i-- > 0;) {
		if (strcmp(b[i].name, name) == 0) {
			*v = b[i].value;
			return true;
		}
	}
	return false;
}

/* A value for a bare name, or false. */
static bool name_value(const char *name, struct tm_ctx *c,
	const struct tm_bind *binds, size_t nbinds, tm_num *v)
{
	return lookup_bind(binds, nbinds, name, v) || lookup_var(c, name, v) ||
		tm_constant_find(name, v);
}

static bool is_integer(tm_num v)
{
	return isfinite(v) && v == truncl(v);
}

static bool to_int64(tm_num v, int64_t *out)
{
	if (!is_integer(v) || v >= 9223372036854775808.0L ||
	    v < -9223372036854775808.0L)
		return false;
	*out = (int64_t)v;
	return true;
}

/* x^e for a negative x is real when e is a fraction with an odd
 * denominator: (-8)^(1/3) is -2. */
static tm_num real_pow(tm_num a, tm_num b)
{
	if (a >= 0 || is_integer(b) || !isfinite(b))
		return powl(a, b);
	static const int odd[] = { 3, 5, 7, 9, 11, 13, 15 };
	for (size_t i = 0; i < sizeof odd / sizeof odd[0]; i++) {
		tm_num p = b * odd[i];
		tm_num r = roundl(p);
		if (fabsl(p - r) < 1e-12L) {
			tm_num m = powl(-a, b);
			return fmodl(fabsl(r), 2) == 1 ? -m : m;
		}
	}
	return NAN;
}

static tm_num degrees_to_mode(tm_num deg, enum tm_angle a)
{
	switch (a) {
	case TM_DEG: return deg;
	case TM_GRAD: return deg * 200 / 180;
	default: return deg * PI_L / 180;
	}
}

static int compare(enum tm_kind k, tm_num a, tm_num b)
{
	tm_num scale = fmaxl(fabsl(a), fabsl(b));
	bool equal = a == b || fabsl(a - b) <= scale * 1e-15L;
	switch (k) {
	case TM_EQ: return equal;
	case TM_NE: return !equal;
	case TM_LT: return a < b && !equal;
	case TM_LE: return a < b || equal;
	case TM_GT: return a > b && !equal;
	case TM_GE: return a > b || equal;
	default: return 0;
	}
}

static bool is_relation(enum tm_kind k)
{
	return k >= TM_EQ && k <= TM_GE;
}

static tm_num eval(const struct tm_node *n, struct tm_ctx *c,
	const struct tm_bind *binds, size_t nbinds, struct tm_error *err);

static tm_num call_user(const struct tm_func *f, const struct tm_node *n,
	struct tm_ctx *c, const struct tm_bind *binds, size_t nbinds,
	struct tm_error *err)
{
	if (n->nargs != f->nparams) {
		tm_set_err(err, TM_ERR_ARGS, n->pos, "%s takes %zu argument%s",
			f->name, f->nparams, f->nparams == 1 ? "" : "s");
		return NAN;
	}
	struct tm_bind local[TM_MAX_PARAMS];
	for (size_t i = 0; i < f->nparams; i++) {
		local[i].name = f->params[i];
		local[i].value = eval(n->args[i], c, binds, nbinds, err);
	}
	if (++c->depth > 100) {
		c->depth--;
		return fail(err, TM_ERR_DEPTH, n->pos, "a function calls itself too deeply");
	}
	tm_num v = eval(f->expr, c, local, f->nparams, err);
	c->depth--;
	return v;
}

static tm_num eval_call(const struct tm_node *n, struct tm_ctx *c,
	const struct tm_bind *binds, size_t nbinds, struct tm_error *err)
{
	const struct tm_builtin *b = tm_builtin_find(n->name);
	if (b != NULL) {
		if ((int)n->nargs < b->min_args ||
		    (b->max_args >= 0 && (int)n->nargs > b->max_args)) {
			if (b->min_args == b->max_args)
				tm_set_err(err, TM_ERR_ARGS, n->pos, "%s takes %d argument%s",
					n->name, b->min_args, b->min_args == 1 ? "" : "s");
			else
				tm_set_err(err, TM_ERR_ARGS, n->pos,
					"%s takes %d to %d arguments", n->name,
					b->min_args, b->max_args);
			return NAN;
		}
		tm_num a[16];
		for (size_t i = 0; i < n->nargs; i++) {
			a[i] = eval(n->args[i], c, binds, nbinds, err);
			if (isnan(a[i]) && err != NULL && err->code != TM_OK)
				return NAN;
		}
		struct tm_error local = { 0 };
		tm_num v = tm_call_builtin(b->id, a, n->nargs, c, &local);
		if (local.code != TM_OK)
			tm_set_err(err, local.code, n->pos, "%s", local.msg);
		return v;
	}
	const struct tm_func *f = lookup_func(c, n->name);
	if (f != NULL)
		return call_user(f, n, c, binds, nbinds, err);
	/* a(2) with a value for a is a product. */
	tm_num v;
	if (n->nargs == 1 && name_value(n->name, c, binds, nbinds, &v))
		return v * eval(n->args[0], c, binds, nbinds, err);
	tm_set_err(err, TM_ERR_UNKNOWN, n->pos, "%s is not a function", n->name);
	return NAN;
}

static tm_num eval(const struct tm_node *n, struct tm_ctx *c,
	const struct tm_bind *binds, size_t nbinds, struct tm_error *err)
{
	tm_num a, b;
	int64_t ia, ib;
	switch (n->kind) {
	case TM_NUM:
		return n->num;
	case TM_VAR: {
		tm_num v;
		if (name_value(n->name, c, binds, nbinds, &v))
			return v;
		const struct tm_builtin *bi = tm_builtin_find(n->name);
		if (bi != NULL && bi->min_args == 0) {
			struct tm_error local = { 0 };
			v = tm_call_builtin(bi->id, NULL, 0, c, &local);
			return v;
		}
		if (bi != NULL || lookup_func(c, n->name) != NULL) {
			tm_set_err(err, TM_ERR_ARGS, n->pos, "%s needs an argument",
				n->name);
			return NAN;
		}
		if (strlen(n->name) > 1 && n->name[1] != '_')
			tm_set_err(err, TM_ERR_UNKNOWN, n->pos,
				"%s is not defined (for a product, write %c %s)",
				n->name, n->name[0], n->name + 1);
		else
			tm_set_err(err, TM_ERR_UNKNOWN, n->pos, "%s is not defined",
				n->name);
		return NAN;
	}
	case TM_CALL:
		return eval_call(n, c, binds, nbinds, err);
	case TM_NEG:
		return -eval(n->args[0], c, binds, nbinds, err);
	case TM_NOT:
		a = eval(n->args[0], c, binds, nbinds, err);
		if (!to_int64(a, &ia))
			return fail(err, TM_ERR_INTEGER, n->pos, "not needs an integer");
		return (tm_num)~ia;
	case TM_ADD:
	case TM_SUB: {
		a = eval(n->args[0], c, binds, nbinds, err);
		const struct tm_node *r = n->args[1];
		/* 200 + 10% is 220, as on every desk calculator. */
		if (r->kind == TM_PERCENT) {
			b = eval(r->args[0], c, binds, nbinds, err);
			return a * (1 + (n->kind == TM_ADD ? b : -b) / 100);
		}
		b = eval(r, c, binds, nbinds, err);
		return n->kind == TM_ADD ? a + b : a - b;
	}
	case TM_MUL:
		a = eval(n->args[0], c, binds, nbinds, err);
		b = eval(n->args[1], c, binds, nbinds, err);
		return a * b;
	case TM_DIV:
		a = eval(n->args[0], c, binds, nbinds, err);
		b = eval(n->args[1], c, binds, nbinds, err);
		if (b == 0)
			return fail(err, TM_ERR_DIV0, n->pos, "division by zero");
		return a / b;
	case TM_MOD:
		a = eval(n->args[0], c, binds, nbinds, err);
		b = eval(n->args[1], c, binds, nbinds, err);
		if (b == 0)
			return fail(err, TM_ERR_DIV0, n->pos, "mod by zero");
		a = fmodl(a, b);
		return a != 0 && (a < 0) != (b < 0) ? a + b : a;
	case TM_POW:
		a = eval(n->args[0], c, binds, nbinds, err);
		b = eval(n->args[1], c, binds, nbinds, err);
		if (a == 0 && b < 0)
			return fail(err, TM_ERR_DIV0, n->pos, "zero to a negative power");
		a = real_pow(a, b);
		if (isnan(a) && err != NULL && err->code == TM_OK)
			return fail(err, TM_ERR_DOMAIN, n->pos,
				"a negative number to this power is not real");
		return a;
	case TM_FACT:
		a = eval(n->args[0], c, binds, nbinds, err);
		if (a < 0 && is_integer(a))
			return fail(err, TM_ERR_DOMAIN, n->pos,
				"no factorial for negative whole numbers");
		if (a > 1754)
			return fail(err, TM_ERR_RANGE, n->pos, "too large");
		return is_integer(a) && a <= 25 ? roundl(tgammal(a + 1)) : tgammal(a + 1);
	case TM_PERCENT:
		return eval(n->args[0], c, binds, nbinds, err) / 100;
	case TM_DEGREES:
		return degrees_to_mode(eval(n->args[0], c, binds, nbinds, err), c->angle);
	case TM_AND: case TM_OR: case TM_XOR: case TM_SHL: case TM_SHR:
		a = eval(n->args[0], c, binds, nbinds, err);
		b = eval(n->args[1], c, binds, nbinds, err);
		if (!to_int64(a, &ia) || !to_int64(b, &ib))
			return fail(err, TM_ERR_INTEGER, n->pos,
				"bit operations need whole numbers");
		switch (n->kind) {
		case TM_AND: return (tm_num)(ia & ib);
		case TM_OR: return (tm_num)(ia | ib);
		case TM_XOR: return (tm_num)(ia ^ ib);
		case TM_SHL:
			if (ib < 0 || ib > 62)
				return fail(err, TM_ERR_RANGE, n->pos, "shift out of range");
			return (tm_num)ia * (tm_num)((int64_t)1 << ib);
		default:
			if (ib < 0 || ib > 63)
				return fail(err, TM_ERR_RANGE, n->pos, "shift out of range");
			return (tm_num)(ia >> ib);
		}
	case TM_EQ: case TM_NE: case TM_LT: case TM_LE: case TM_GT: case TM_GE: {
		const struct tm_node *l = n->args[0];
		if (is_relation(l->kind)) {
			/* 0 < x < 1 */
			tm_num first = eval(l, c, binds, nbinds, err);
			a = eval(l->args[1], c, binds, nbinds, err);
			b = eval(n->args[1], c, binds, nbinds, err);
			return first != 0 && compare(n->kind, a, b) ? 1 : 0;
		}
		a = eval(l, c, binds, nbinds, err);
		b = eval(n->args[1], c, binds, nbinds, err);
		if (isnan(a) || isnan(b))
			return NAN;
		return compare(n->kind, a, b) ? 1 : 0;
	}
	case TM_TUPLE:
		return fail(err, TM_ERR_TYPE, n->pos, "a point is not a number");
	}
	return NAN;
}

tm_num tm_eval_node(const struct tm_node *n, struct tm_ctx *c,
	const struct tm_bind *binds, size_t nbinds, struct tm_error *err)
{
	struct tm_error local = { 0 };
	if (err == NULL)
		err = &local;
	tm_num v = eval(n, c, binds, nbinds, err);
	if (err->code != TM_OK)
		return NAN;
	if (isnan(v)) {
		tm_set_err(err, TM_ERR_DOMAIN, n->pos, "not a real number");
		return NAN;
	}
	if (isinf(v)) {
		tm_set_err(err, TM_ERR_RANGE, n->pos, "too large");
		return NAN;
	}
	return v;
}
