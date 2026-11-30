/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The plane: grid, axes, shaded regions, implicit curves (marching
 * squares), curves sampled once per pixel column, and points of
 * interest: roots, extrema and intersections (arch/rendering.md). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

#define CLAMP_PX 1.0e5f

static float clamp_px(tm_num v)
{
	if (v > CLAMP_PX)
		return CLAMP_PX;
	if (v < -CLAMP_PX)
		return -CLAMP_PX;
	return (float)v;
}

tm_num plot_turn(const struct tm_ctx *c)
{
	return c->angle == TM_DEG ? 360 : c->angle == TM_GRAD ? 400 :
		6.283185307179586476925286766559L;
}

tm_num plot_radians(const struct tm_ctx *c, tm_num v)
{
	return v * 6.283185307179586476925286766559L / plot_turn(c);
}

static void label_num(char *out, size_t size, tm_num v, tm_num step)
{
	if (fabsl(v) < step * 1e-6L)
		v = 0;
	tm_format_num(v, 6, 10, TM_FMT_AUTO, false, out, size);
}

static void grid(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct plot_style *st)
{
	tm_num step = nice_step(v->scale, 90.0L * st->unit / 120);
	tm_num minor = step / 5;
	bool show_minor = minor * v->scale >= 12.0L * st->unit / 120;
	tm_num x0 = view2d_x(v, 0), x1 = view2d_x(v, v->w);
	tm_num y0 = view2d_y(v, v->h), y1 = view2d_y(v, 0);
	atom_color minor_c = plot_alpha(st->grid, 0x70);
	if (show_minor) {
		for (tm_num k = ceill(x0 / minor); k * minor <= x1; k++) {
			int px = a.x + (int)lroundl(view2d_px_x(v, k * minor));
			atom_draw_fill(s, (struct atom_rect){ px, a.y, 1, a.h }, minor_c);
		}
		for (tm_num k = ceill(y0 / minor); k * minor <= y1; k++) {
			int py = a.y + (int)lroundl(view2d_px_y(v, k * minor));
			atom_draw_fill(s, (struct atom_rect){ a.x, py, a.w, 1 }, minor_c);
		}
	}
	for (tm_num k = ceill(x0 / step); k * step <= x1; k++) {
		int px = a.x + (int)lroundl(view2d_px_x(v, k * step));
		atom_draw_fill(s, (struct atom_rect){ px, a.y, 1, a.h }, st->grid);
	}
	for (tm_num k = ceill(y0 / step); k * step <= y1; k++) {
		int py = a.y + (int)lroundl(view2d_px_y(v, k * step));
		atom_draw_fill(s, (struct atom_rect){ a.x, py, a.w, 1 }, st->grid);
	}
	/* Axes, then labels beside them (or at the edge when off screen). */
	int ax = a.x + (int)lroundl(view2d_px_x(v, 0));
	int ay = a.y + (int)lroundl(view2d_px_y(v, 0));
	int lw = st->unit >= 180 ? 2 : 1;
	if (ax >= a.x && ax < a.x + a.w)
		atom_draw_fill(s, (struct atom_rect){ ax, a.y, lw, a.h }, st->axis);
	if (ay >= a.y && ay < a.y + a.h)
		atom_draw_fill(s, (struct atom_rect){ a.x, ay, a.w, lw }, st->axis);
	if (st->font == NULL)
		return;
	int fh = st->font->ascent;
	int pad = 4 * st->unit / 120;
	int label_y = ay + pad + fh;
	if (label_y > a.y + a.h - pad)
		label_y = a.y + a.h - pad;
	if (label_y < a.y + fh + pad)
		label_y = a.y + fh + pad;
	char buf[48];
	for (tm_num k = ceill(x0 / step); k * step <= x1; k++) {
		if (k == 0)
			continue;
		label_num(buf, sizeof buf, k * step, step);
		int px = a.x + (int)lroundl(view2d_px_x(v, k * step));
		int tw = atom_text_width(st->font, buf, strlen(buf));
		plot_text(s, st, px - tw / 2, label_y, buf, st->muted);
	}
	for (tm_num k = ceill(y0 / step); k * step <= y1; k++) {
		if (k == 0)
			continue;
		label_num(buf, sizeof buf, k * step, step);
		int py = a.y + (int)lroundl(view2d_px_y(v, k * step));
		int tw = atom_text_width(st->font, buf, strlen(buf));
		int lx = ax - pad - tw;
		if (lx < a.x + pad)
			lx = ax + pad;
		if (lx + tw > a.x + a.w - pad)
			lx = a.x + a.w - pad - tw;
		if (lx < a.x + pad)
			lx = a.x + pad;
		plot_text(s, st, lx, py + fh / 2, buf, st->muted);
	}
	if (ax >= a.x && ax < a.x + a.w && ay >= a.y && ay < a.y + a.h)
		plot_text(s, st, ax - pad - atom_text_width(st->font, "0", 1),
			ay + pad + fh, "0", st->muted);
}

/* A run of points, drawn when it breaks. */
struct run {
	float *xy;
	size_t n, cap;
};

static void run_push(struct run *r, float x, float y)
{
	if (r->n == r->cap) {
		size_t cap = r->cap ? r->cap * 2 : 512;
		float *p = realloc(r->xy, cap * 2 * sizeof *p);
		if (p == NULL)
			return;
		r->xy = p;
		r->cap = cap;
	}
	r->xy[2 * r->n] = x;
	r->xy[2 * r->n + 1] = y;
	r->n++;
}

static void run_flush(struct run *r, struct atom_surface *s, float width,
	atom_color c)
{
	if (r->n == 1)
		atom_draw_disc(s, r->xy[0], r->xy[1], width / 2, c);
	else if (r->n > 1)
		plot_line(s, r->xy, r->n, width, c);
	r->n = 0;
}

static bool between(tm_num m, tm_num a, tm_num b)
{
	tm_num lo = a < b ? a : b, hi = a < b ? b : a;
	tm_num slack = (hi - lo) * 0.25L;
	return m >= lo - slack && m <= hi + slack;
}

static tm_num bisect(const struct tm_node *f, const struct tm_node *g,
	struct tm_ctx *c, tm_num a, tm_num b)
{
	tm_num fa = plot_eval(f, c, a, 0, 0) - (g ? plot_eval(g, c, a, 0, 0) : 0);
	for (int i = 0; i < 64; i++) {
		tm_num m = (a + b) / 2;
		tm_num fm = plot_eval(f, c, m, 0, 0) - (g ? plot_eval(g, c, m, 0, 0) : 0);
		if (isnan(fm))
			return NAN;
		if ((fm < 0) == (fa < 0)) {
			a = m;
			fa = fm;
		} else {
			b = m;
		}
	}
	return (a + b) / 2;
}

static tm_num golden(const struct tm_node *f, struct tm_ctx *c, tm_num a,
	tm_num b, bool maximum)
{
	const tm_num r = 0.6180339887498948482L;
	tm_num x1 = b - r * (b - a), x2 = a + r * (b - a);
	tm_num f1 = plot_eval(f, c, x1, 0, 0), f2 = plot_eval(f, c, x2, 0, 0);
	for (int i = 0; i < 60; i++) {
		bool left = maximum ? f1 > f2 : f1 < f2;
		if (left) {
			b = x2;
			x2 = x1;
			f2 = f1;
			x1 = b - r * (b - a);
			f1 = plot_eval(f, c, x1, 0, 0);
		} else {
			a = x1;
			x1 = x2;
			f1 = f2;
			x2 = a + r * (b - a);
			f2 = plot_eval(f, c, x2, 0, 0);
		}
	}
	return (a + b) / 2;
}

static void add_mark(struct mark *marks, size_t *n, const struct view2d *v,
	struct atom_rect a, tm_num x, tm_num y, const char *what)
{
	if (*n >= MAX_MARKS || isnan(x) || isnan(y))
		return;
	float px = (float)(a.x + view2d_px_x(v, x));
	float py = (float)(a.y + view2d_px_y(v, y));
	if (py < a.y || py > a.y + a.h)
		return;
	/* Rounding noise near zero. */
	tm_num tiny = 1e-12L / v->scale;
	if (fabsl(x) < tiny)
		x = 0;
	if (fabsl(y) < tiny)
		y = 0;
	for (size_t i = 0; i < *n; i++)
		if (fabsf(marks[i].px - px) < 3 && fabsf(marks[i].py - py) < 3)
			return;
	marks[*n] = (struct mark){ x, y, px, py, what };
	(*n)++;
}

/* y = f(x), one sample per pixel column. ys keeps the samples for the
 * intersection search. */
static void draw_yx(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct formula *f, struct tm_ctx *c,
	const struct plot_style *st, tm_num *ys, bool *breaks, struct mark *marks,
	size_t *nmarks)
{
	struct run run = { 0 };
	tm_num prev = NAN;
	int w = v->w;
	for (int i = 0; i <= w; i++) {
		tm_num x = view2d_x(v, i);
		tm_num y = plot_eval(f->f, c, x, 0, 0);
		ys[i] = y;
		breaks[i] = false;
		if (isnan(y)) {
			run_flush(&run, s, (float)st->line, f->color);
			breaks[i] = true;
			prev = y;
			continue;
		}
		tm_num py = view2d_px_y(v, y);
		if (!isnan(prev)) {
			tm_num ppy = view2d_px_y(v, prev);
			if (fabsl(py - ppy) > v->h / 2.0L) {
				tm_num xm = view2d_x(v, i - 0.5L);
				tm_num ym = plot_eval(f->f, c, xm, 0, 0);
				if (isnan(ym) || !between(ym, prev, y)) {
					run_flush(&run, s, (float)st->line, f->color);
					breaks[i] = true;
				}
			}
		}
		run_push(&run, (float)(a.x + i), (float)a.y + clamp_px(py));
		prev = y;
	}
	run_flush(&run, s, (float)st->line, f->color);
	free(run.xy);

	/* Roots and extrema between samples. */
	for (int i = 1; i <= w; i++) {
		if (breaks[i] || isnan(ys[i]) || isnan(ys[i - 1]))
			continue;
		tm_num x0 = view2d_x(v, i - 1), x1 = view2d_x(v, i);
		if (ys[i] == 0)
			add_mark(marks, nmarks, v, a, x1, 0, "root");
		else if ((ys[i] < 0) != (ys[i - 1] < 0) && ys[i - 1] != 0)
			add_mark(marks, nmarks, v, a, bisect(f->f, NULL, c, x0, x1), 0, "root");
		if (i >= 2 && !breaks[i - 1] && !isnan(ys[i - 2])) {
			tm_num d0 = ys[i - 1] - ys[i - 2], d1 = ys[i] - ys[i - 1];
			if ((d0 > 0 && d1 < 0) || (d0 < 0 && d1 > 0)) {
				bool max = d0 > 0;
				tm_num xe = golden(f->f, c, view2d_x(v, i - 2), x1, max);
				add_mark(marks, nmarks, v, a, xe, plot_eval(f->f, c, xe, 0, 0),
					max ? "maximum" : "minimum");
			}
		}
	}
}

static void draw_xy(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct formula *f, struct tm_ctx *c,
	const struct plot_style *st)
{
	struct run run = { 0 };
	tm_num prev = NAN;
	for (int i = 0; i <= v->h; i++) {
		tm_num y = view2d_y(v, i);
		struct tm_bind b[] = { { "y", y } };
		struct tm_error err = { 0 };
		c->depth = 0;
		tm_num x = tm_eval_node(f->f, c, b, 1, &err);
		if (isnan(x)) {
			run_flush(&run, s, (float)st->line, f->color);
			prev = x;
			continue;
		}
		tm_num px = view2d_px_x(v, x);
		if (!isnan(prev) && fabsl(px - view2d_px_x(v, prev)) > v->w / 2.0L)
			run_flush(&run, s, (float)st->line, f->color);
		run_push(&run, (float)a.x + clamp_px(px), (float)(a.y + i));
		prev = x;
	}
	run_flush(&run, s, (float)st->line, f->color);
	free(run.xy);
}

/* Polar and parametric curves: t (or θ) over one turn. */
static void draw_param(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct formula *f, struct tm_ctx *c,
	const struct plot_style *st)
{
	const int steps = 2000;
	struct run run = { 0 };
	bool have = false;
	tm_num ppx = 0, ppy = 0, turn = plot_turn(c);
	for (int i = 0; i <= steps; i++) {
		tm_num t = turn * i / steps, x, y;
		if (f->kind == F_2D_POLAR) {
			tm_num r = plot_eval(f->f, c, 0, 0, t);
			tm_num th = plot_radians(c, t);
			x = r * cosl(th);
			y = r * sinl(th);
		} else {
			x = plot_eval(f->comps[0], c, 0, 0, t);
			y = plot_eval(f->comps[1], c, 0, 0, t);
		}
		if (isnan(x) || isnan(y)) {
			run_flush(&run, s, (float)st->line, f->color);
			have = false;
			continue;
		}
		tm_num px = view2d_px_x(v, x), py = view2d_px_y(v, y);
		if (have && (fabsl(px - ppx) > v->w / 2.0L || fabsl(py - ppy) > v->h / 2.0L))
			run_flush(&run, s, (float)st->line, f->color);
		run_push(&run, (float)a.x + clamp_px(px), (float)a.y + clamp_px(py));
		ppx = px;
		ppy = py;
		have = true;
	}
	run_flush(&run, s, (float)st->line, f->color);
	free(run.xy);
}

static tm_num implicit_value(const struct formula *f, struct tm_ctx *c,
	tm_num x, tm_num y)
{
	return plot_eval(f->f, c, x, y, 0) - plot_eval(f->g, c, x, y, 0);
}

/* Marching squares over cells about six logical pixels wide. */
static void draw_implicit(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct formula *f, struct tm_ctx *c,
	const struct plot_style *st)
{
	int cell = 6 * st->unit / 120;
	if (cell < 3)
		cell = 3;
	int cols = v->w / cell + 2, rows = v->h / cell + 2;
	tm_num *val = malloc((size_t)cols * (size_t)rows * sizeof *val);
	if (val == NULL)
		return;
	for (int j = 0; j < rows; j++)
		for (int i = 0; i < cols; i++)
			val[j * cols + i] = implicit_value(f, c, view2d_x(v, i * cell),
				view2d_y(v, j * cell));
	for (int j = 0; j + 1 < rows; j++) {
		for (int i = 0; i + 1 < cols; i++) {
			/* Corners: 0 top left, 1 top right, 2 bottom right, 3 bottom left. */
			tm_num q[4] = { val[j * cols + i], val[j * cols + i + 1],
				val[(j + 1) * cols + i + 1], val[(j + 1) * cols + i] };
			int cx[4] = { i, i + 1, i + 1, i }, cy[4] = { j, j, j + 1, j + 1 };
			if (isnan(q[0]) || isnan(q[1]) || isnan(q[2]) || isnan(q[3]))
				continue;
			float pts[8];
			int np = 0;
			for (int e = 0; e < 4 && np < 4; e++) {
				int p0 = e, p1 = (e + 1) % 4;
				if ((q[p0] < 0) == (q[p1] < 0))
					continue;
				tm_num t = q[p0] / (q[p0] - q[p1]);
				tm_num ex = (cx[p0] + t * (cx[p1] - cx[p0])) * cell;
				tm_num ey = (cy[p0] + t * (cy[p1] - cy[p0])) * cell;
				/* A sign change across a pole, as in 1/x = y, is not a curve. */
				tm_num mid = implicit_value(f, c, view2d_x(v, ex), view2d_y(v, ey));
				if (isnan(mid) || fabsl(mid) > (fabsl(q[p0]) + fabsl(q[p1])))
					continue;
				pts[2 * np] = (float)(a.x + ex);
				pts[2 * np + 1] = (float)(a.y + ey);
				np++;
			}
			if (np >= 2)
				atom_draw_polyline(s, pts, 2, (float)st->line, f->color);
			if (np == 4)
				atom_draw_polyline(s, pts + 4, 2, (float)st->line, f->color);
		}
	}
	free(val);
}

/* Shade where a relation holds: in x and y as cells, in x alone as
 * columns. */
static void draw_region(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct formula *f, struct tm_ctx *c,
	const struct plot_style *st, bool x_only)
{
	int cell = (x_only ? 2 : 4) * st->unit / 120;
	if (cell < 2)
		cell = 2;
	atom_color fill = plot_alpha(f->color, 0x48);
	for (int i = 0; i < v->w; i += cell) {
		tm_num x = view2d_x(v, i + cell / 2.0L);
		if (x_only) {
			if (plot_eval(f->rel, c, x, 0, 0) == 1)
				atom_draw_fill(s, (struct atom_rect){ a.x + i, a.y, cell, a.h }, fill);
			continue;
		}
		for (int j = 0; j < v->h; j += cell) {
			tm_num y = view2d_y(v, j + cell / 2.0L);
			if (plot_eval(f->rel, c, x, y, 0) == 1)
				atom_draw_fill(s, (struct atom_rect){ a.x + i, a.y + j, cell,
					cell }, fill);
		}
	}
}

static void draw_point(struct atom_surface *s, struct atom_rect a,
	const struct view2d *v, const struct formula *f, struct tm_ctx *c,
	const struct plot_style *st)
{
	tm_num x = plot_eval(f->comps[0], c, 0, 0, 0);
	tm_num y = plot_eval(f->comps[1], c, 0, 0, 0);
	if (isnan(x) || isnan(y))
		return;
	float px = (float)(a.x + view2d_px_x(v, x)), py = (float)(a.y + view2d_px_y(v, y));
	if (px < a.x - 50 || px > a.x + a.w + 50 || py < a.y - 50 || py > a.y + a.h + 50)
		return;
	atom_draw_disc(s, px, py, 2.5f * st->line, f->color);
}

size_t plot2d_draw(struct atom_surface *s, struct atom_rect area,
	const struct view2d *v, struct formula *fs, size_t n, struct tm_ctx *c,
	const struct plot_style *st, struct mark *marks)
{
	atom_draw_fill(s, area, st->bg);
	grid(s, area, v, st);
	size_t nmarks = 0;
	/* Regions under everything. */
	for (size_t i = 0; i < n; i++) {
		struct formula *f = &fs[i];
		if (!f->visible)
			continue;
		if (f->kind == F_2D_REGION)
			draw_region(s, area, v, f, c, st, false);
		else if (f->kind == F_1D_SET && f->g == NULL)
			draw_region(s, area, v, f, c, st, true);
	}
	for (size_t i = 0; i < n; i++) {
		struct formula *f = &fs[i];
		if (!f->visible)
			continue;
		if (f->kind == F_2D_IMPLICIT)
			draw_implicit(s, area, v, f, c, st);
		else if (f->kind == F_1D_SET && f->g != NULL) {
			tm_num sol[32];
			size_t ns = plot1d_solutions(f->f, f->g, c, view2d_x(v, 0),
				view2d_x(v, v->w), v->w, sol, 32);
			for (size_t k = 0; k < ns; k++) {
				int px = area.x + (int)lroundl(view2d_px_x(v, sol[k]));
				atom_draw_fill(s, (struct atom_rect){ px - st->line / 2, area.y,
					st->line, area.h }, plot_alpha(f->color, 0xa0));
				add_mark(marks, &nmarks, v, area, sol[k], 0, "solution");
			}
		}
	}
	/* Curves y = f(x), keeping their samples for intersections. */
	size_t ncurves = 0;
	for (size_t i = 0; i < n; i++)
		if (fs[i].visible && fs[i].kind == F_2D_YX)
			ncurves++;
	size_t cols = (size_t)v->w + 1;
	tm_num *ys = ncurves ? malloc(ncurves * cols * sizeof *ys) : NULL;
	bool *breaks = ncurves ? malloc(ncurves * cols * sizeof *breaks) : NULL;
	const struct formula *curves[16];
	size_t k = 0;
	for (size_t i = 0; i < n; i++) {
		struct formula *f = &fs[i];
		if (!f->visible)
			continue;
		switch (f->kind) {
		case F_2D_YX:
			if (ys != NULL && breaks != NULL && k < 16) {
				draw_yx(s, area, v, f, c, st, ys + k * cols, breaks + k * cols,
					marks, &nmarks);
				curves[k++] = f;
			}
			break;
		case F_2D_XY:
			draw_xy(s, area, v, f, c, st);
			break;
		case F_2D_POLAR:
		case F_2D_PARAM:
			draw_param(s, area, v, f, c, st);
			break;
		default:
			break;
		}
	}
	/* Intersections of pairs of curves y = f(x). */
	for (size_t p = 0; p < k; p++) {
		for (size_t q = p + 1; q < k; q++) {
			const tm_num *a = ys + p * cols, *b = ys + q * cols;
			for (size_t i = 1; i < cols; i++) {
				if (breaks[p * cols + i] || breaks[q * cols + i])
					continue;
				tm_num d0 = a[i - 1] - b[i - 1], d1 = a[i] - b[i];
				if (isnan(d0) || isnan(d1) || (d0 < 0) == (d1 < 0))
					continue;
				tm_num x = bisect(curves[p]->f, curves[q]->f, c,
					view2d_x(v, (tm_num)i - 1), view2d_x(v, (tm_num)i));
				add_mark(marks, &nmarks, v, area, x,
					plot_eval(curves[p]->f, c, x, 0, 0), "intersection");
			}
		}
	}
	free(ys);
	free(breaks);
	for (size_t i = 0; i < n; i++)
		if (fs[i].visible && fs[i].kind == F_2D_POINT)
			draw_point(s, area, v, &fs[i], c, st);
	for (size_t i = 0; i < nmarks; i++)
		atom_draw_disc(s, marks[i].px, marks[i].py, 1.8f * st->line,
			plot_alpha(st->muted, 0xd0));
	return nmarks;
}
