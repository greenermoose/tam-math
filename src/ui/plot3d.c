/* SPDX-License-Identifier: GPL-3.0-or-later */
/* 3D drawn in 2D: a turntable camera with z up (ideas/kalgebra.md),
 * surfaces z = f(x, y) as a shaded mesh sorted back to front (the
 * painter's algorithm), 3D curves and points, and a box with axes. z is
 * scaled to the box from the surface's own range, as gnuplot does, so a
 * steep surface still fills the view; the labels give the real range.
 * Meshes are cached until the formula or the domain changes, so turning
 * the view only re-projects (arch/rendering.md). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

#define MESH 48

void view3d_reset(struct view3d *v)
{
	memset(v, 0, sizeof *v);
	v->yaw = -0.6L;
	v->pitch = 0.45L;
	v->zoom = 1;
	v->range = 5;
	v->perspective = true;
}

void view3d_rotate(struct view3d *v, tm_num dx_px, tm_num dy_px)
{
	v->yaw += dx_px * 0.01L;
	v->pitch += dy_px * 0.01L;
	if (v->pitch > 1.55L)
		v->pitch = 1.55L;
	if (v->pitch < -1.55L)
		v->pitch = -1.55L;
	tm_num turn = 6.283185307179586476925286766559L;
	v->yaw = fmodl(v->yaw, turn);
}

void view3d_zoom(struct view3d *v, tm_num factor)
{
	tm_num z = v->zoom * factor;
	if (z < 0.05L)
		z = 0.05L;
	if (z > 50)
		z = 50;
	v->zoom = z;
}

void view3d_project(const struct view3d *v, int w, int h, tm_num x, tm_num y,
	tm_num z, float *sx, float *sy, tm_num *depth)
{
	x -= v->cx;
	y -= v->cy;
	z -= v->cz;
	tm_num cyaw = cosl(v->yaw), syaw = sinl(v->yaw);
	tm_num xr = x * cyaw - y * syaw;
	tm_num yr = x * syaw + y * cyaw;
	tm_num cp = cosl(v->pitch), sp = sinl(v->pitch);
	tm_num up = z * cp + yr * sp;
	tm_num toward = -yr * cp + z * sp;
	tm_num scale = v->zoom * (w < h ? w : h) / (3.6L * v->range);
	tm_num f = 1;
	if (v->perspective) {
		tm_num d = 7 * v->range;
		f = d / (d - toward);
		if (f < 0.1L)
			f = 0.1L;
	}
	*sx = (float)(w / 2.0L + v->pan_x + xr * scale * f);
	*sy = (float)(h / 2.0L + v->pan_y - up * scale * f);
	if (depth != NULL)
		*depth = toward;
}

/* The mesh cache. */
struct mesh {
	const struct tm_expr *expr;
	const struct tm_node *node;
	tm_num range, cx, cy;
	int angle;
	tm_num z[MESH + 1][MESH + 1];
	bool used;
};
static struct mesh cache[8];
static unsigned cache_next;

static const struct mesh *mesh_for(const struct formula *f, struct tm_ctx *c,
	const struct view3d *v)
{
	for (size_t i = 0; i < sizeof cache / sizeof cache[0]; i++) {
		struct mesh *m = &cache[i];
		if (m->used && m->expr == f->expr && m->node == f->f &&
		    m->range == v->range && m->cx == v->cx && m->cy == v->cy &&
		    m->angle == (int)c->angle)
			return m;
	}
	struct mesh *m = &cache[cache_next++ % (sizeof cache / sizeof cache[0])];
	m->used = true;
	m->expr = f->expr;
	m->node = f->f;
	m->range = v->range;
	m->cx = v->cx;
	m->cy = v->cy;
	m->angle = (int)c->angle;
	for (int i = 0; i <= MESH; i++) {
		tm_num x = v->cx - v->range + 2 * v->range * i / MESH;
		for (int j = 0; j <= MESH; j++) {
			tm_num y = v->cy - v->range + 2 * v->range * j / MESH;
			m->z[i][j] = plot_eval(f->f, c, x, y, 0);
		}
	}
	return m;
}

void plot3d_forget(void)
{
	memset(cache, 0, sizeof cache);
}

static int cmp_num(const void *a, const void *b)
{
	tm_num x = *(const tm_num *)a, y = *(const tm_num *)b;
	return (x > y) - (x < y);
}

struct quad {
	float xy[8];
	tm_num depth;
	atom_color fill;
};

static int cmp_quad(const void *a, const void *b)
{
	tm_num x = ((const struct quad *)a)->depth, y = ((const struct quad *)b)->depth;
	return (x > y) - (x < y);
}

/* A height ramp from deep blue through teal and green to amber. */
static atom_color ramp(tm_num t)
{
	static const unsigned char stops[5][3] = {
		{ 0x3b, 0x4c, 0xc0 }, { 0x2f, 0x9e, 0xb0 }, { 0x5f, 0xb8, 0x6a },
		{ 0xd8, 0xc0, 0x4a }, { 0xe0, 0x7a, 0x3f },
	};
	if (!(t >= 0))
		t = 0;
	if (t > 1)
		t = 1;
	tm_num p = t * 4;
	int i = (int)p;
	if (i > 3)
		i = 3;
	tm_num f = p - i;
	unsigned rgb[3];
	for (int k = 0; k < 3; k++)
		rgb[k] = (unsigned)(stops[i][k] + (stops[i + 1][k] - stops[i][k]) * f);
	return ATOM_RGB(rgb[0], rgb[1], rgb[2]);
}

static atom_color shade(atom_color c, tm_num light)
{
	unsigned r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
	r = (unsigned)(r * light);
	g = (unsigned)(g * light);
	b = (unsigned)(b * light);
	return ATOM_RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}

struct zrange {
	tm_num lo, hi;
	bool set;
};

static void zrange_add(struct zrange *z, tm_num lo, tm_num hi)
{
	if (isnan(lo) || isnan(hi))
		return;
	if (!z->set || lo < z->lo)
		z->lo = lo;
	if (!z->set || hi > z->hi)
		z->hi = hi;
	z->set = true;
}

/* The 2nd and 98th percentiles, so a pole does not flatten the rest. */
static void mesh_range(const struct mesh *m, struct zrange *z)
{
	static tm_num vals[(MESH + 1) * (MESH + 1)];
	size_t n = 0;
	for (int i = 0; i <= MESH; i++)
		for (int j = 0; j <= MESH; j++)
			if (isfinite(m->z[i][j]))
				vals[n++] = m->z[i][j];
	if (n == 0)
		return;
	qsort(vals, n, sizeof vals[0], cmp_num);
	zrange_add(z, vals[n * 2 / 100], vals[(n - 1) * 98 / 100]);
}

/* Box coordinates: z mapped from [lo, hi] to centre ± range. */
static tm_num box_z(const struct view3d *v, const struct zrange *z, tm_num value)
{
	tm_num half = (z->hi - z->lo) / 2;
	tm_num mid = (z->hi + z->lo) / 2;
	return v->cz + (value - mid) / half * v->range;
}

static void draw_box(struct atom_surface *s, struct atom_rect a,
	const struct view3d *v, const struct plot_style *st)
{
	tm_num r = v->range;
	float px[8], py[8];
	for (int i = 0; i < 8; i++) {
		tm_num x = v->cx + ((i & 1) ? r : -r);
		tm_num y = v->cy + ((i & 2) ? r : -r);
		tm_num zz = v->cz + ((i & 4) ? r : -r);
		view3d_project(v, a.w, a.h, x, y, zz, &px[i], &py[i], NULL);
		px[i] += (float)a.x;
		py[i] += (float)a.y;
	}
	static const int edges[12][2] = {
		{ 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 },
		{ 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
	};
	for (int e = 0; e < 12; e++) {
		float seg[4] = { px[edges[e][0]], py[edges[e][0]], px[edges[e][1]],
			py[edges[e][1]] };
		atom_draw_polyline(s, seg, 2, 1.0f * st->unit / 120, st->grid);
	}
	/* Axes through the centre of the floor, labelled at their ends. */
	tm_num zf = v->cz - r;
	struct { tm_num x0, y0, z0, x1, y1, z1; const char *name; } axes[3] = {
		{ v->cx - r, v->cy, zf, v->cx + r, v->cy, zf, "x" },
		{ v->cx, v->cy - r, zf, v->cx, v->cy + r, zf, "y" },
		{ v->cx - r, v->cy - r, zf, v->cx - r, v->cy - r, v->cz + r, "z" },
	};
	for (int i = 0; i < 3; i++) {
		float x0, y0, x1, y1;
		view3d_project(v, a.w, a.h, axes[i].x0, axes[i].y0, axes[i].z0, &x0, &y0, NULL);
		view3d_project(v, a.w, a.h, axes[i].x1, axes[i].y1, axes[i].z1, &x1, &y1, NULL);
		float seg[4] = { a.x + x0, a.y + y0, a.x + x1, a.y + y1 };
		atom_draw_polyline(s, seg, 2, 1.5f * st->unit / 120, st->axis);
	}
}

/* Axis names and the range note, drawn after the surfaces, curves and
 * points so a label is never hidden behind the mesh. */
static void draw_box_labels(struct atom_surface *s, struct atom_rect a,
	const struct view3d *v, const struct plot_style *st,
	const struct zrange *z)
{
	tm_num r = v->range;
	tm_num zf = v->cz - r;
	struct { tm_num x, y, z; const char *name; } ends[3] = {
		{ v->cx + r, v->cy, zf, "x" },
		{ v->cx, v->cy + r, zf, "y" },
		{ v->cx - r, v->cy - r, v->cz + r, "z" },
	};
	for (int i = 0; i < 3; i++) {
		float x1, y1;
		view3d_project(v, a.w, a.h, ends[i].x, ends[i].y, ends[i].z, &x1, &y1, NULL);
		plot_text(s, st, (int)(a.x + x1) + 4, (int)(a.y + y1), ends[i].name, st->fg);
	}
	if (st->font != NULL) {
		char lo[40], hi[40], xy0[40], xy1[40], buf[200];
		tm_format_num(z->lo, 4, 10, TM_FMT_AUTO, false, lo, sizeof lo);
		tm_format_num(z->hi, 4, 10, TM_FMT_AUTO, false, hi, sizeof hi);
		tm_format_num(v->cx - r, 4, 10, TM_FMT_AUTO, false, xy0, sizeof xy0);
		tm_format_num(v->cx + r, 4, 10, TM_FMT_AUTO, false, xy1, sizeof xy1);
		snprintf(buf, sizeof buf, "x and y from %s to %s, z from %s to %s",
			xy0, xy1, lo, hi);
		plot_text(s, st, a.x + 8 * st->unit / 120,
			a.y + a.h - 8 * st->unit / 120, buf, st->muted);
	}
}

static void draw_surface(struct atom_surface *s, struct atom_rect a,
	const struct view3d *v, const struct mesh *m, const struct zrange *z,
	atom_color color, bool use_ramp, const struct plot_style *st)
{
	struct quad *q = malloc(MESH * MESH * sizeof *q);
	if (q == NULL)
		return;
	float sx[MESH + 1][MESH + 1], sy[MESH + 1][MESH + 1];
	tm_num depth[MESH + 1][MESH + 1], bz[MESH + 1][MESH + 1];
	tm_num r = v->range;
	for (int i = 0; i <= MESH; i++) {
		for (int j = 0; j <= MESH; j++) {
			tm_num zv = m->z[i][j];
			if (!isfinite(zv)) {
				bz[i][j] = NAN;
				continue;
			}
			tm_num b = box_z(v, z, zv);
			if (b > v->cz + r)
				b = v->cz + r;
			if (b < v->cz - r)
				b = v->cz - r;
			bz[i][j] = b;
			view3d_project(v, a.w, a.h, v->cx - r + 2 * r * i / MESH,
				v->cy - r + 2 * r * j / MESH, b, &sx[i][j], &sy[i][j], &depth[i][j]);
		}
	}
	/* A light from above, front left. */
	const tm_num lx = -0.35L, ly = -0.45L, lz = 0.82L;
	size_t n = 0;
	tm_num cell = 2 * r / MESH;
	for (int i = 0; i < MESH; i++) {
		for (int j = 0; j < MESH; j++) {
			tm_num z00 = bz[i][j], z10 = bz[i + 1][j], z11 = bz[i + 1][j + 1],
				z01 = bz[i][j + 1];
			if (isnan(z00) || isnan(z10) || isnan(z11) || isnan(z01))
				continue;
			tm_num top = v->cz + r, bottom = v->cz - r;
			if ((z00 >= top && z10 >= top && z11 >= top && z01 >= top) ||
			    (z00 <= bottom && z10 <= bottom && z11 <= bottom && z01 <= bottom))
				continue;
			struct quad *qq = &q[n++];
			float xy[8] = { sx[i][j], sy[i][j], sx[i + 1][j], sy[i + 1][j],
				sx[i + 1][j + 1], sy[i + 1][j + 1], sx[i][j + 1], sy[i][j + 1] };
			for (int k = 0; k < 4; k++) {
				qq->xy[2 * k] = xy[2 * k] + (float)a.x;
				qq->xy[2 * k + 1] = xy[2 * k + 1] + (float)a.y;
			}
			qq->depth = (depth[i][j] + depth[i + 1][j] + depth[i + 1][j + 1] +
				depth[i][j + 1]) / 4;
			/* Normal from the two diagonals. */
			tm_num ax = cell, ay = cell, az = z11 - z00;
			tm_num bx = -cell, by = cell, bzv = z01 - z10;
			tm_num nx = ay * bzv - az * by, ny = az * bx - ax * bzv,
				nz = ax * by - ay * bx;
			tm_num len = sqrtl(nx * nx + ny * ny + nz * nz);
			tm_num light = len > 0 ? fabsl(nx * lx + ny * ly + nz * lz) / len : 1;
			tm_num t = ((z00 + z11) / 2 - (v->cz - r)) / (2 * r);
			atom_color base = use_ramp ? ramp(t) : color;
			qq->fill = shade(base, 0.35L + 0.75L * light);
		}
	}
	qsort(q, n, sizeof *q, cmp_quad);
	float edge = 1.0f * st->unit / 120;
	for (size_t k = 0; k < n; k++) {
		atom_draw_polygon(s, q[k].xy, 4, q[k].fill);
		float loop[10];
		memcpy(loop, q[k].xy, sizeof q[k].xy);
		loop[8] = q[k].xy[0];
		loop[9] = q[k].xy[1];
		atom_draw_polyline(s, loop, 5, edge, plot_alpha(shade(q[k].fill, 0.6L), 0x90));
	}
	free(q);
}

static void draw_curve(struct atom_surface *s, struct atom_rect a,
	const struct view3d *v, const struct formula *f, struct tm_ctx *c,
	const struct zrange *z, const struct plot_style *st)
{
	const int steps = 800;
	float *xy = malloc((steps + 1) * 2 * sizeof *xy);
	if (xy == NULL)
		return;
	size_t n = 0;
	tm_num turn = plot_turn(c);
	for (int i = 0; i <= steps; i++) {
		tm_num t = turn * i / steps;
		tm_num x = plot_eval(f->comps[0], c, 0, 0, t);
		tm_num y = plot_eval(f->comps[1], c, 0, 0, t);
		tm_num zz = plot_eval(f->comps[2], c, 0, 0, t);
		if (isnan(x) || isnan(y) || isnan(zz)) {
			if (n > 1)
				plot_line(s, xy, n, (float)st->line, f->color);
			n = 0;
			continue;
		}
		float px, py;
		view3d_project(v, a.w, a.h, x, y, box_z(v, z, zz), &px, &py, NULL);
		xy[2 * n] = px + (float)a.x;
		xy[2 * n + 1] = py + (float)a.y;
		n++;
	}
	if (n > 1)
		plot_line(s, xy, n, (float)st->line, f->color);
	free(xy);
}

void plot3d_draw(struct atom_surface *s, struct atom_rect a,
	const struct view3d *v, struct formula *fs, size_t n, struct tm_ctx *c,
	const struct plot_style *st)
{
	atom_draw_fill(s, a, st->bg);
	const struct mesh *meshes[16];
	size_t nsurf = 0;
	struct zrange z = { 0 };
	for (size_t i = 0; i < n && nsurf < 16; i++) {
		if (!fs[i].visible || fs[i].kind != F_3D_SURFACE)
			continue;
		meshes[nsurf] = mesh_for(&fs[i], c, v);
		mesh_range(meshes[nsurf], &z);
		nsurf++;
	}
	if (!z.set) {
		/* No surface: take the range from curves and points. */
		for (size_t i = 0; i < n; i++) {
			struct formula *f = &fs[i];
			if (!f->visible || (f->kind != F_3D_PARAM && f->kind != F_3D_POINT))
				continue;
			int steps = f->kind == F_3D_POINT ? 0 : 200;
			for (int k = 0; k <= steps; k++) {
				tm_num zz = plot_eval(f->comps[2], c, 0, 0,
					steps ? plot_turn(c) * k / steps : 0);
				zrange_add(&z, zz, zz);
			}
		}
	}
	if (!z.set) {
		z.lo = -v->range;
		z.hi = v->range;
	}
	if (z.hi - z.lo < 1e-9L) {
		z.lo -= 1;
		z.hi += 1;
	}
	draw_box(s, a, v, st);
	size_t k = 0;
	for (size_t i = 0; i < n; i++) {
		if (!fs[i].visible || fs[i].kind != F_3D_SURFACE)
			continue;
		if (k < nsurf)
			draw_surface(s, a, v, meshes[k++], &z, fs[i].color, nsurf == 1, st);
	}
	for (size_t i = 0; i < n; i++) {
		struct formula *f = &fs[i];
		if (!f->visible)
			continue;
		if (f->kind == F_3D_PARAM) {
			draw_curve(s, a, v, f, c, &z, st);
		} else if (f->kind == F_3D_POINT) {
			tm_num x = plot_eval(f->comps[0], c, 0, 0, 0);
			tm_num y = plot_eval(f->comps[1], c, 0, 0, 0);
			tm_num zz = plot_eval(f->comps[2], c, 0, 0, 0);
			if (isnan(x) || isnan(y) || isnan(zz))
				continue;
			float px, py;
			view3d_project(v, a.w, a.h, x, y, box_z(v, &z, zz), &px, &py, NULL);
			atom_draw_disc(s, px + (float)a.x, py + (float)a.y, 2.5f * st->line,
				f->color);
		}
	}
	draw_box_labels(s, a, v, st, &z);
}
