/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The number line. Each 1D formula has its own lane under the axis:
 * inequalities shade where they hold, with the end points labelled;
 * equations mark their solutions; numbers mark themselves. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

static tm_num diff(const struct tm_node *l, const struct tm_node *r,
	struct tm_ctx *c, tm_num x)
{
	return plot_eval(l, c, x, 0, 0) - plot_eval(r, c, x, 0, 0);
}

static void push_unique(tm_num *out, size_t *n, size_t max, tm_num x,
	tm_num tol)
{
	if (isnan(x) || *n >= max)
		return;
	for (size_t i = 0; i < *n; i++)
		if (fabsl(out[i] - x) <= tol)
			return;
	out[(*n)++] = x;
}

static int cmp(const void *a, const void *b)
{
	tm_num x = *(const tm_num *)a, y = *(const tm_num *)b;
	return (x > y) - (x < y);
}

size_t plot1d_solutions(const struct tm_node *l, const struct tm_node *r,
	struct tm_ctx *c, tm_num x0, tm_num x1, int samples, tm_num *out,
	size_t max)
{
	size_t n = 0;
	if (samples < 2)
		samples = 2;
	tm_num step = (x1 - x0) / samples, tol = step * 1e-3L;
	tm_num prev = diff(l, r, c, x0), prev2 = NAN;
	for (int i = 1; i <= samples; i++) {
		tm_num xa = x0 + step * (i - 1), xb = x0 + step * i;
		tm_num cur = diff(l, r, c, xb);
		if (!isnan(prev) && !isnan(cur)) {
			if (cur == 0) {
				push_unique(out, &n, max, xb, tol);
			} else if ((prev < 0) != (cur < 0) && prev != 0) {
				/* Bisect, then reject poles such as 1/x = 0. */
				tm_num a = xa, b = xb, fa = prev;
				for (int k = 0; k < 64; k++) {
					tm_num m = (a + b) / 2, fm = diff(l, r, c, m);
					if (isnan(fm))
						break;
					if ((fm < 0) == (fa < 0)) {
						a = m;
						fa = fm;
					} else {
						b = m;
					}
				}
				tm_num x = (a + b) / 2, fx = diff(l, r, c, x);
				if (!isnan(fx) && fabsl(fx) <= fabsl(prev) + fabsl(cur))
					push_unique(out, &n, max, x, tol);
			} else if (!isnan(prev2) && fabsl(prev) < fabsl(prev2) &&
				   fabsl(prev) < fabsl(cur) && (prev < 0) == (cur < 0)) {
				/* A touching solution, as in x^2 = 0: minimise |L - R|. */
				tm_num a = xa - step, b = xb;
				for (int k = 0; k < 80; k++) {
					tm_num m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
					if (fabsl(diff(l, r, c, m1)) < fabsl(diff(l, r, c, m2)))
						b = m2;
					else
						a = m1;
				}
				tm_num x = (a + b) / 2, fx = diff(l, r, c, x);
				tm_num scale = 1 + fabsl(plot_eval(l, c, x, 0, 0));
				if (fabsl(fx) < 1e-9L * scale)
					push_unique(out, &n, max, x, tol);
			}
		}
		prev2 = prev;
		prev = cur;
	}
	qsort(out, n, sizeof *out, cmp);
	return n;
}

/* Where an inequality changes truth between a and b. */
static tm_num edge(const struct tm_node *rel, struct tm_ctx *c, tm_num a,
	tm_num b)
{
	bool ta = plot_eval(rel, c, a, 0, 0) == 1;
	for (int k = 0; k < 64; k++) {
		tm_num m = (a + b) / 2;
		if ((plot_eval(rel, c, m, 0, 0) == 1) == ta)
			a = m;
		else
			b = m;
	}
	return (a + b) / 2;
}

static void value_label(struct atom_surface *s, const struct plot_style *st,
	float px, int y, tm_num v, atom_color col)
{
	char buf[48];
	tm_format_num(v, 6, 10, TM_FMT_AUTO, false, buf, sizeof buf);
	int tw = atom_text_width(st->font, buf, strlen(buf));
	plot_text(s, st, (int)px - tw / 2, y, buf, col);
}

void plot1d_draw(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, struct formula *fs, size_t n, struct tm_ctx *c,
	const struct plot_style *st)
{
	atom_draw_fill(s, a, st->bg);
	int u = st->unit;
	int axis_y = a.y + 56 * u / 120;
	int fh = st->font != NULL ? st->font->ascent : 10;
	/* The axis with ticks and labels. */
	atom_draw_fill(s, (struct atom_rect){ a.x, axis_y, a.w, u >= 180 ? 2 : 1 },
		st->axis);
	tm_num step = nice_step(v->scale, 90.0L * u / 120);
	tm_num x0 = view2d_x(v, 0), x1 = view2d_x(v, v->w);
	for (tm_num k = ceill(x0 / (step / 5)); k * step / 5 <= x1; k++) {
		int px = a.x + (int)lroundl(view2d_px_x(v, k * step / 5));
		bool major = fmodl(k, 5) == 0;
		int tick = (major ? 8 : 4) * u / 120;
		atom_draw_fill(s, (struct atom_rect){ px, axis_y - tick, 1, 2 * tick },
			major ? st->axis : st->grid);
		if (major && st->font != NULL) {
			tm_num x = k * step / 5;
			if (fabsl(x) < step * 1e-6L)
				x = 0;
			value_label(s, st, (float)px, axis_y + tick + fh + 2, x, st->muted);
		}
	}
	int lane = 34 * u / 120;
	int y = axis_y + 36 * u / 120;
	int bar = 8 * u / 120;
	for (size_t i = 0; i < n; i++) {
		struct formula *f = &fs[i];
		if (!f->visible || (f->kind != F_1D_SET && f->kind != F_1D_POINT))
			continue;
		y += lane;
		if (y > a.y + a.h - fh)
			break;
		atom_draw_fill(s, (struct atom_rect){ a.x, y, a.w, 1 }, st->grid);
		if (f->kind == F_1D_POINT) {
			float px = (float)(a.x + view2d_px_x(v, f->value));
			atom_draw_disc(s, px, (float)y, 5.0f * u / 120, f->color);
			atom_draw_disc(s, px, (float)axis_y, 4.0f * u / 120, f->color);
			value_label(s, st, px, y - bar, f->value, f->color);
			continue;
		}
		if (f->g != NULL) {
			tm_num sol[32];
			size_t ns = plot1d_solutions(f->f, f->g, c, x0, x1, v->w, sol, 32);
			for (size_t k = 0; k < ns; k++) {
				float px = (float)(a.x + view2d_px_x(v, sol[k]));
				atom_draw_disc(s, px, (float)y, 5.0f * u / 120, f->color);
				atom_draw_disc(s, px, (float)axis_y, 4.0f * u / 120, f->color);
				value_label(s, st, px, y - bar, sol[k], f->color);
			}
			if (ns == 0)
				plot_text(s, st, a.x + 8 * u / 120, y - bar,
					"no solutions in view", st->muted);
			continue;
		}
		/* Inequality: shade runs where it holds, label their ends. */
		int run_start = -1;
		for (int px = 0; px <= v->w; px++) {
			bool holds = px < v->w &&
				plot_eval(f->rel, c, view2d_x(v, px + 0.5L), 0, 0) == 1;
			if (holds && run_start < 0)
				run_start = px;
			if (!holds && run_start >= 0) {
				atom_draw_rrect(s, (struct atom_rect){ a.x + run_start,
					y - bar / 2, px - run_start, bar }, bar / 2, f->color);
				atom_draw_fill(s, (struct atom_rect){ a.x + run_start,
					axis_y - bar / 4, px - run_start, bar / 2 },
					plot_alpha(f->color, 0x90));
				if (run_start > 0) {
					tm_num e = edge(f->rel, c, view2d_x(v, run_start - 1),
						view2d_x(v, run_start + 0.5L));
					value_label(s, st, (float)(a.x + run_start), y - bar, e, f->color);
				}
				if (px < v->w) {
					tm_num e = edge(f->rel, c, view2d_x(v, px - 0.5L),
						view2d_x(v, px + 1));
					value_label(s, st, (float)(a.x + px), y - bar, e, f->color);
				}
				run_start = -1;
			}
		}
	}
	if (st->font != NULL && y == axis_y + 36 * u / 120)
		plot_text(s, st, a.x + 8 * u / 120, axis_y + 70 * u / 120,
			"Type a number, an equation in x (x^3 = 2x) or an inequality (x^2 < 4).",
			st->muted);
}
