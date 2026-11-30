/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Classify a formula from what was typed, as Desmos and KmPlot do
 * (ideas/synthesis.md):
 *
 *   3, 2pi                 a mark on the number line
 *   x^2 < 4, x^3 = 2x      intervals or solutions on the number line
 *   y = x^2, sin x         a curve y = f(x)
 *   x = y^2                a curve x = g(y)
 *   r = 1 + cos θ          a polar curve
 *   (cos t, sin t)         a parametric curve; (1, 2) is a point
 *   x^2 + y^2 = 4          an implicit curve
 *   y > x^2                a shaded region
 *   z = x^2 - y^2, x y     a surface
 *   (cos t, sin t, t/5)    a 3D curve; (1, 2, 3) is a point
 *   a = 2, f(x) = x^2      definitions the other lines can use */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

static bool graph_name(const char *n)
{
	return strcmp(n, "x") == 0 || strcmp(n, "y") == 0 || strcmp(n, "z") == 0 ||
		strcmp(n, "t") == 0 || strcmp(n, "r") == 0 || strcmp(n, "θ") == 0 ||
		strcmp(n, "theta") == 0;
}

/* The free names of n as a set of flags. Unknown names go to *other. */
enum { V_X = 1, V_Y = 2, V_Z = 4, V_T = 8, V_R = 16, V_TH = 32 };

static unsigned names_of(const struct tm_node *n, struct tm_ctx *c,
	const char **other)
{
	const char *names[16];
	size_t count = tm_free_vars(n, c, names, 16);
	unsigned set = 0;
	*other = NULL;
	for (size_t i = 0; i < count; i++) {
		const char *s = names[i];
		if (strcmp(s, "x") == 0)
			set |= V_X;
		else if (strcmp(s, "y") == 0)
			set |= V_Y;
		else if (strcmp(s, "z") == 0)
			set |= V_Z;
		else if (strcmp(s, "t") == 0)
			set |= V_T;
		else if (strcmp(s, "r") == 0)
			set |= V_R;
		else if (strcmp(s, "θ") == 0 || strcmp(s, "theta") == 0)
			set |= V_TH;
		else if (*other == NULL)
			*other = s;
	}
	return set;
}

static bool is_relation(const struct tm_node *n)
{
	return n->kind >= TM_EQ && n->kind <= TM_GE;
}

static bool is_var(const struct tm_node *n, const char *name)
{
	return n->kind == TM_VAR && strcmp(n->name, name) == 0;
}

int formula_dim(const struct formula *f)
{
	switch (f->kind) {
	case F_1D_POINT: case F_1D_SET:
		return 1;
	case F_2D_YX: case F_2D_XY: case F_2D_POLAR: case F_2D_PARAM:
	case F_2D_POINT: case F_2D_IMPLICIT: case F_2D_REGION:
		return 2;
	case F_3D_SURFACE: case F_3D_PARAM: case F_3D_POINT:
		return 3;
	default:
		return 0;
	}
}

void formula_clear(struct formula *f)
{
	tm_expr_free(f->expr);
	f->expr = NULL;
	f->kind = F_EMPTY;
	f->f = f->g = f->rel = NULL;
	memset(f->comps, 0, sizeof f->comps);
	f->message[0] = '\0';
	f->text[0] = '\0';
}

tm_num plot_eval(const struct tm_node *n, struct tm_ctx *c, tm_num x,
	tm_num y, tm_num t)
{
	struct tm_bind b[] = {
		{ "x", x }, { "y", y }, { "t", t }, { "θ", t }, { "theta", t },
	};
	struct tm_error err = { 0 };
	c->depth = 0;
	return tm_eval_node(n, c, b, sizeof b / sizeof b[0], &err);
}

static void fail(struct formula *f, const char *msg)
{
	f->kind = F_ERROR;
	snprintf(f->message, sizeof f->message, "%s", msg);
}

static void classify_tuple(struct formula *f, const struct tm_node *n,
	struct tm_ctx *c)
{
	const char *other;
	unsigned set = 0;
	for (size_t i = 0; i < n->nargs; i++) {
		f->comps[i] = n->args[i];
		set |= names_of(n->args[i], c, &other);
		if (other != NULL) {
			snprintf(f->message, sizeof f->message,
				"%s is not defined: add a line such as %s = 1", other, other);
			f->kind = F_ERROR;
			return;
		}
	}
	if (set & ~(unsigned)V_T) {
		fail(f, "a curve's coordinates use t: (cos t, sin t)");
		return;
	}
	bool curve = set != 0;
	if (n->nargs == 2)
		f->kind = curve ? F_2D_PARAM : F_2D_POINT;
	else
		f->kind = curve ? F_3D_PARAM : F_3D_POINT;
	if (curve) {
		snprintf(f->message, sizeof f->message, "%s",
			"a curve for t from 0 to 2π");
	} else {
		char a[48], b[48], d[48] = "";
		format_plain(plot_eval(n->args[0], c, 0, 0, 0), 10, TM_FMT_AUTO, a, sizeof a);
		format_plain(plot_eval(n->args[1], c, 0, 0, 0), 10, TM_FMT_AUTO, b, sizeof b);
		if (n->nargs == 3)
			format_plain(plot_eval(n->args[2], c, 0, 0, 0), 10, TM_FMT_AUTO, d,
				sizeof d);
		snprintf(f->message, sizeof f->message, "point (%s, %s%s%s)", a, b,
			n->nargs == 3 ? ", " : "", d);
	}
}

static void classify_relation(struct formula *f, const struct tm_node *n,
	struct tm_ctx *c)
{
	const char *other;
	const struct tm_node *l = n->args[0], *r = n->args[1];
	unsigned rs = names_of(r, c, &other);
	if (other == NULL && n->kind == TM_EQ && !is_relation(l)) {
		if (is_var(l, "y") && (rs & ~(unsigned)V_X) == 0) {
			f->kind = F_2D_YX;
			f->f = r;
			return;
		}
		if (is_var(l, "x") && (rs & ~(unsigned)V_Y) == 0 && rs != 0) {
			f->kind = F_2D_XY;
			f->f = r;
			return;
		}
		if (is_var(l, "r") && (rs & ~(unsigned)V_TH) == 0) {
			f->kind = F_2D_POLAR;
			f->f = r;
			return;
		}
		if (is_var(l, "z") && (rs & ~(unsigned)(V_X | V_Y)) == 0) {
			f->kind = F_3D_SURFACE;
			f->f = r;
			return;
		}
	}
	unsigned set = names_of(n, c, &other);
	if (other != NULL) {
		snprintf(f->message, sizeof f->message,
			"%s is not defined: add a line such as %s = 1", other, other);
		f->kind = F_ERROR;
		return;
	}
	f->rel = n;
	if (set == 0) {
		tm_num v = plot_eval(n, c, 0, 0, 0);
		f->kind = F_INFO;
		snprintf(f->message, sizeof f->message, "%s",
			isnan(v) ? "undefined" : v != 0 ? "true" : "false");
		return;
	}
	if (set & (V_Z | V_T | V_R | V_TH)) {
		fail(f, "3D equations are not drawn yet: write z = f(x, y)");
		return;
	}
	bool equation = n->kind == TM_EQ && !is_relation(l);
	if (set == V_X) {
		f->kind = F_1D_SET;
		if (equation) {
			f->f = l;
			f->g = r;
		}
		snprintf(f->message, sizeof f->message, "%s", equation ?
			"solutions on the number line" : "where it holds, on the number line");
		return;
	}
	if (equation) {
		f->kind = F_2D_IMPLICIT;
		f->f = l;
		f->g = r;
	} else {
		f->kind = F_2D_REGION;
	}
}

void formula_set(struct formula *f, const char *text, struct tm_ctx *c)
{
	formula_clear(f);
	snprintf(f->text, sizeof f->text, "%s", text);
	const char *p = text;
	while (*p == ' ')
		p++;
	if (*p == '\0')
		return;
	char closed[600];
	autoclose(text, closed, sizeof closed);
	struct tm_error err = { 0 };
	struct tm_expr *e = tm_parse(closed, &err);
	if (e == NULL) {
		fail(f, err.msg);
		return;
	}
	const struct tm_node *n = e->root;
	/* Definitions: a = 2 (not x, y, z, r, t, θ) and f(x) = ... */
	bool define_var = n->kind == TM_EQ && n->args[0]->kind == TM_VAR &&
		!graph_name(n->args[0]->name) && !is_relation(n->args[1]);
	bool define_fn = n->kind == TM_EQ && n->args[0]->kind == TM_CALL &&
		!tm_is_builtin(n->args[0]->name);
	if (define_fn) {
		for (size_t i = 0; i < n->args[0]->nargs; i++)
			if (n->args[0]->args[i]->kind != TM_VAR)
				define_fn = false;
	}
	if (define_var || define_fn) {
		tm_expr_free(e);
		struct tm_result r;
		if (!tm_run(c, closed, &r)) {
			fail(f, r.err.msg);
			return;
		}
		f->kind = F_DEFINE;
		if (define_var) {
			char num[64];
			format_display(r.value, 10, TM_FMT_AUTO, num, sizeof num);
			snprintf(f->message, sizeof f->message, "%s = %s", r.name, num);
			return;
		}
		/* f(x) = ... is also drawn: one argument as a curve, two as a
		 * surface, like Desmos. */
		snprintf(f->message, sizeof f->message, "defines %s", r.name);
		struct tm_expr *again = tm_parse(closed, &err);
		size_t nargs = again != NULL ? again->root->args[0]->nargs : 0;
		tm_expr_free(again);
		if (nargs == 1 || nargs == 2) {
			char call[96];
			snprintf(call, sizeof call, nargs == 1 ? "%s(x)" : "%s(x, y)", r.name);
			f->expr = tm_parse(call, &err);
			if (f->expr != NULL) {
				f->f = f->expr->root;
				f->kind = nargs == 1 ? F_2D_YX : F_3D_SURFACE;
			}
		}
		return;
	}
	f->expr = e;
	if (n->kind == TM_TUPLE) {
		classify_tuple(f, n, c);
		return;
	}
	if (is_relation(n)) {
		classify_relation(f, n, c);
		return;
	}
	const char *other;
	unsigned set = names_of(n, c, &other);
	if (other != NULL) {
		snprintf(f->message, sizeof f->message,
			"%s is not defined: add a line such as %s = 1", other, other);
		f->kind = F_ERROR;
		return;
	}
	f->f = n;
	switch (set) {
	case 0: {
		f->value = plot_eval(n, c, 0, 0, 0);
		if (isnan(f->value)) {
			struct tm_error e2 = { 0 };
			tm_eval_node(n, c, NULL, 0, &e2);
			fail(f, e2.code != TM_OK ? e2.msg : "undefined");
			return;
		}
		f->kind = F_1D_POINT;
		char num[64];
		format_display(f->value, 10, TM_FMT_AUTO, num, sizeof num);
		snprintf(f->message, sizeof f->message, "= %s", num);
		return;
	}
	case V_X:
		f->kind = F_2D_YX;
		return;
	case V_X | V_Y:
	case V_Y:
		f->kind = set == V_Y ? F_ERROR : F_3D_SURFACE;
		if (set == V_Y)
			snprintf(f->message, sizeof f->message, "%s",
				"for a curve in y, write x = ...");
		return;
	case V_TH:
		f->kind = F_2D_POLAR;
		return;
	case V_T:
		fail(f, "for a curve in t, write (x(t), y(t))");
		return;
	default:
		fail(f, "use x and y for surfaces, θ for polar curves");
		return;
	}
}
