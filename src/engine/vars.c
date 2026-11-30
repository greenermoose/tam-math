/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The calculation context and one line's run: a value, an assignment
 * (a = 3) or a function definition (f(x) = x^2). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "engine.h"

void tm_ctx_init(struct tm_ctx *c)
{
	memset(c, 0, sizeof *c);
	c->angle = TM_RAD;
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	c->rng = (uint64_t)ts.tv_nsec * 0x9E3779B97F4A7C15ULL ^ (uint64_t)ts.tv_sec;
	if (c->rng == 0)
		c->rng = 0x853c49e6748fea9bULL;
}

void tm_ctx_clear(struct tm_ctx *c)
{
	for (size_t i = 0; i < c->nfuncs; i++)
		tm_expr_free(c->funcs[i].body);
	c->nfuncs = 0;
	c->nvars = 0;
}

static const char *const reserved[] = {
	"ans", "x", "y", "z", "t", "r", "θ", "theta", "mod", "and", "or",
	"xor", "not",
};

static bool is_reserved(const char *name)
{
	for (size_t i = 0; i < sizeof reserved / sizeof reserved[0]; i++)
		if (strcmp(reserved[i], name) == 0)
			return true;
	return false;
}

static bool set_var(struct tm_ctx *c, const char *name, tm_num v,
	struct tm_error *err, size_t pos)
{
	for (size_t i = 0; i < c->nvars; i++) {
		if (strcmp(c->vars[i].name, name) == 0) {
			c->vars[i].value = v;
			return true;
		}
	}
	if (c->nvars == TM_MAX_VARS) {
		tm_set_err(err, TM_ERR_LIMIT, pos, "too many variables");
		return false;
	}
	snprintf(c->vars[c->nvars].name, sizeof c->vars[0].name, "%s", name);
	c->vars[c->nvars++].value = v;
	/* A variable hides a function of the same name. */
	for (size_t i = 0; i < c->nfuncs; i++) {
		if (strcmp(c->funcs[i].name, name) == 0) {
			tm_expr_free(c->funcs[i].body);
			c->funcs[i] = c->funcs[--c->nfuncs];
			break;
		}
	}
	return true;
}

static bool valid_name(const char *name, struct tm_error *err, size_t pos,
	bool graph_names_ok)
{
	if (strlen(name) >= 31) {
		tm_set_err(err, TM_ERR_LIMIT, pos, "the name is too long");
		return false;
	}
	if (tm_is_builtin(name)) {
		tm_set_err(err, TM_ERR_TYPE, pos, "%s is built in and cannot be changed",
			name);
		return false;
	}
	if (!graph_names_ok && is_reserved(name)) {
		tm_set_err(err, TM_ERR_TYPE, pos, "%s is reserved", name);
		return false;
	}
	return true;
}

static bool define(struct tm_ctx *c, struct tm_expr *e, struct tm_result *r)
{
	const struct tm_node *head = e->root->args[0];
	struct tm_func f = { 0 };
	if (!valid_name(head->name, &r->err, head->pos, false))
		return false;
	if (head->nargs == 0 || head->nargs > TM_MAX_PARAMS) {
		tm_set_err(&r->err, TM_ERR_ARGS, head->pos,
			"a function takes 1 to %d arguments", TM_MAX_PARAMS);
		return false;
	}
	snprintf(f.name, sizeof f.name, "%s", head->name);
	for (size_t i = 0; i < head->nargs; i++) {
		const struct tm_node *a = head->args[i];
		if (a->kind != TM_VAR || strlen(a->name) >= sizeof f.params[0]) {
			tm_set_err(&r->err, TM_ERR_SYNTAX, a->pos,
				"the arguments must be names: f(x) = ...");
			return false;
		}
		snprintf(f.params[i], sizeof f.params[i], "%s", a->name);
	}
	f.nparams = head->nargs;
	f.body = e;
	f.expr = e->root->args[1];
	for (size_t i = 0; i < c->nvars; i++) {
		if (strcmp(c->vars[i].name, f.name) == 0) {
			c->vars[i] = c->vars[--c->nvars];
			break;
		}
	}
	for (size_t i = 0; i < c->nfuncs; i++) {
		if (strcmp(c->funcs[i].name, f.name) == 0) {
			tm_expr_free(c->funcs[i].body);
			c->funcs[i] = f;
			goto done;
		}
	}
	if (c->nfuncs == TM_MAX_FUNCS) {
		tm_set_err(&r->err, TM_ERR_LIMIT, head->pos, "too many functions");
		return false;
	}
	c->funcs[c->nfuncs++] = f;
done:;
	/* Check that the body evaluates for some argument values, so a typo
	 * is found now rather than at the first use. The function is already
	 * in place, so it may call itself. */
	struct tm_bind trial[TM_MAX_PARAMS];
	for (size_t i = 0; i < f.nparams; i++) {
		trial[i].name = f.params[i];
		trial[i].value = 0.5L + i;
	}
	struct tm_error err = { 0 };
	c->depth = 0;
	tm_eval_node(f.expr, c, trial, f.nparams, &err);
	c->depth = 0;
	if (err.code == TM_ERR_UNKNOWN || err.code == TM_ERR_SYNTAX ||
	    err.code == TM_ERR_ARGS) {
		for (size_t i = 0; i < c->nfuncs; i++) {
			if (strcmp(c->funcs[i].name, f.name) == 0) {
				c->funcs[i] = c->funcs[--c->nfuncs];
				break;
			}
		}
		r->err = err;
		/* The caller frees e, which this definition owned. */
		return false;
	}
	r->action = TM_ACT_DEFINE;
	snprintf(r->name, sizeof r->name, "%s", f.name);
	return true;
}

static bool is_definition(const struct tm_node *root)
{
	if (root->kind != TM_EQ)
		return false;
	const struct tm_node *l = root->args[0];
	if (l->kind != TM_CALL || l->nargs == 0)
		return false;
	for (size_t i = 0; i < l->nargs; i++)
		if (l->args[i]->kind != TM_VAR)
			return false;
	return true;
}

bool tm_run(struct tm_ctx *c, const char *line, struct tm_result *r)
{
	memset(r, 0, sizeof *r);
	r->base = 10;
	struct tm_expr *e = tm_parse(line, &r->err);
	if (e == NULL)
		return false;
	const struct tm_node *root = e->root;
	c->show_base = 0;
	c->show_format = TM_FMT_AUTO;
	c->depth = 0;
	if (is_definition(root)) {
		if (!define(c, e, r)) {
			tm_expr_free(e);
			return false;
		}
		return true; /* the context keeps e */
	}
	bool ok = true;
	if (root->kind == TM_EQ && root->args[0]->kind == TM_VAR &&
	    !(root->args[1]->kind >= TM_EQ && root->args[1]->kind <= TM_GE)) {
		const struct tm_node *l = root->args[0];
		tm_num v = tm_eval_node(root->args[1], c, NULL, 0, &r->err);
		if (r->err.code != TM_OK || !valid_name(l->name, &r->err, l->pos, false) ||
		    !set_var(c, l->name, v, &r->err, l->pos)) {
			ok = false;
		} else {
			r->action = TM_ACT_ASSIGN;
			r->value = v;
			snprintf(r->name, sizeof r->name, "%s", l->name);
		}
	} else {
		tm_num v = tm_eval_node(root, c, NULL, 0, &r->err);
		if (r->err.code != TM_OK) {
			ok = false;
		} else if (root->kind >= TM_EQ && root->kind <= TM_GE) {
			r->action = TM_ACT_BOOL;
			r->value = v;
		} else {
			r->action = TM_ACT_VALUE;
			r->value = v;
			c->ans = v;
		}
	}
	if (ok) {
		r->base = c->show_base != 0 ? c->show_base : 10;
		r->format = c->show_format;
	}
	tm_expr_free(e);
	return ok;
}

const char *tm_err_text(enum tm_err e)
{
	switch (e) {
	case TM_OK: return "no error";
	case TM_ERR_SYNTAX: return "not an expression";
	case TM_ERR_UNKNOWN: return "unknown name";
	case TM_ERR_ARGS: return "wrong number of arguments";
	case TM_ERR_DOMAIN: return "not a real number";
	case TM_ERR_DIV0: return "division by zero";
	case TM_ERR_RANGE: return "too large";
	case TM_ERR_DEPTH: return "nested too deeply";
	case TM_ERR_INTEGER: return "a whole number is needed";
	case TM_ERR_TYPE: return "not a number";
	case TM_ERR_LIMIT: return "limit reached";
	}
	return "error";
}

static bool known(const char *name, const struct tm_ctx *c)
{
	tm_num v;
	if (tm_constant_find(name, &v) || strcmp(name, "ans") == 0)
		return true;
	for (size_t i = 0; i < c->nvars; i++)
		if (strcmp(c->vars[i].name, name) == 0)
			return true;
	const struct tm_builtin *b = tm_builtin_find(name);
	return b != NULL && b->min_args == 0;
}

static bool is_func(const char *name, const struct tm_ctx *c)
{
	if (tm_builtin_find(name) != NULL)
		return true;
	for (size_t i = 0; i < c->nfuncs; i++)
		if (strcmp(c->funcs[i].name, name) == 0)
			return true;
	return false;
}

static void add_name(const char *name, const char **names, size_t max,
	size_t *count)
{
	for (size_t i = 0; i < *count && i < max; i++)
		if (strcmp(names[i], name) == 0)
			return;
	if (*count < max)
		names[*count] = name;
	(*count)++;
}

static void walk(const struct tm_node *n, const struct tm_ctx *c,
	const char **names, size_t max, size_t *count)
{
	if (n->kind == TM_VAR && !known(n->name, c) && !is_func(n->name, c))
		add_name(n->name, names, max, count);
	if (n->kind == TM_CALL && !is_func(n->name, c) && !known(n->name, c))
		add_name(n->name, names, max, count);
	for (size_t i = 0; i < n->nargs; i++)
		walk(n->args[i], c, names, max, count);
}

size_t tm_free_vars(const struct tm_node *n, const struct tm_ctx *c,
	const char **names, size_t max)
{
	size_t count = 0;
	walk(n, c, names, max, &count);
	return count < max ? count : max;
}
