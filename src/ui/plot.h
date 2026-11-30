/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Graph mode internals: formulas, views and renderers
 * (arch/rendering.md). The view and projection maths have no toolkit
 * calls, so tests check them directly. */
#ifndef TM_PLOT_H
#define TM_PLOT_H
#include <stdbool.h>
#include <stddef.h>

#include <atom/atom.h>

#include "tmath.h"

/* What a formula draws. The type comes from what was typed. */
enum fkind {
	F_EMPTY, F_ERROR, F_INFO,
	F_DEFINE,          /* a = 3 or f(x) = ...: used by other lines */
	F_1D_POINT,        /* a number: a mark on the number line */
	F_1D_SET,          /* x^2 < 4, x^3 = 2x: intervals or solutions */
	F_2D_YX,           /* y = f(x), or just f(x) */
	F_2D_XY,           /* x = g(y) */
	F_2D_POLAR,        /* r = f(θ) */
	F_2D_PARAM,        /* (x(t), y(t)) */
	F_2D_POINT,        /* (a, b) */
	F_2D_IMPLICIT,     /* F(x, y) = G(x, y) */
	F_2D_REGION,       /* an inequality in x and y */
	F_3D_SURFACE,      /* z = f(x, y), or just f(x, y) */
	F_3D_PARAM,        /* (x(t), y(t), z(t)) */
	F_3D_POINT         /* (a, b, c) */
};

struct formula {
	char text[512];
	struct tm_expr *expr;     /* owns the tree, unless a definition */
	enum fkind kind;
	const struct tm_node *f;  /* the function drawn: rhs, or L for implicit */
	const struct tm_node *g;  /* R for implicit */
	const struct tm_node *rel;/* the relation, for 1D sets and regions */
	const struct tm_node *comps[3];
	tm_num value;
	atom_color color;
	bool visible;
	char message[160];        /* the value, a note, or the error */
};

int formula_dim(const struct formula *f);
/* Parse and classify text. Definitions are run in ctx. */
void formula_set(struct formula *f, const char *text, struct tm_ctx *ctx);
void formula_clear(struct formula *f);
/* Evaluate n with x, y, t and θ bound. NaN when undefined. */
tm_num plot_eval(const struct tm_node *n, struct tm_ctx *c, tm_num x,
	tm_num y, tm_num t);

/* The plane: a centre and a scale in device pixels per unit, the same
 * on both axes. */
struct view2d {
	tm_num cx, cy;
	tm_num scale;
	int w, h;          /* canvas size in device pixels */
};
void view2d_reset(struct view2d *v, int w, int h, int unit_px);
tm_num view2d_px_x(const struct view2d *v, tm_num x);
tm_num view2d_px_y(const struct view2d *v, tm_num y);
tm_num view2d_x(const struct view2d *v, tm_num px);
tm_num view2d_y(const struct view2d *v, tm_num py);
/* Zoom by factor (>1 in), keeping the point under (px, py) fixed. */
void view2d_zoom_at(struct view2d *v, tm_num px, tm_num py, tm_num factor);
void view2d_pan(struct view2d *v, tm_num dx_px, tm_num dy_px);
/* A tick step near target_px pixels apart: 1, 2 or 5 times 10^n. */
tm_num nice_step(tm_num scale, tm_num target_px);

/* 3D: a turntable camera around a centre, z up. */
struct view3d {
	tm_num yaw, pitch;   /* radians */
	tm_num zoom;         /* 1 shows the whole box */
	tm_num pan_x, pan_y; /* device pixels */
	tm_num range;        /* the box is centre ± range on every axis */
	tm_num cx, cy, cz;
	bool perspective;
};
void view3d_reset(struct view3d *v);
void view3d_rotate(struct view3d *v, tm_num dx_px, tm_num dy_px);
void view3d_zoom(struct view3d *v, tm_num factor);
/* Project a world point to screen pixels for a w × h canvas. depth is
 * larger nearer the viewer. */
void view3d_project(const struct view3d *v, int w, int h, tm_num x, tm_num y,
	tm_num z, float *sx, float *sy, tm_num *depth);

/* Points of interest found while drawing 2D curves. */
struct mark {
	tm_num x, y;
	float px, py;
	const char *what;   /* "root", "minimum", "maximum", "intersection" */
};
#define MAX_MARKS 64

struct plot_style {
	atom_color bg, grid, axis, fg, muted;
	struct atom_font *font;
	int line;           /* curve width, device pixels */
	int unit;           /* device pixels per logical pixel × 120 / 120 */
};

void plot_text(struct atom_surface *s, const struct plot_style *st, int x,
	int y, const char *text, atom_color c);
atom_color plot_alpha(atom_color c, unsigned alpha);
/* Draw a polyline of many points, in chunks the toolkit accepts. */
void plot_line(struct atom_surface *s, const float *xy, size_t n, float width,
	atom_color c);

/* Solutions of L = R for x in [x0, x1], found from samples sign
 * changes and touching minima, refined by bisection. */
size_t plot1d_solutions(const struct tm_node *l, const struct tm_node *r,
	struct tm_ctx *c, tm_num x0, tm_num x1, int samples, tm_num *out,
	size_t max);
/* A full turn in the angle unit: θ and t run from 0 to this. */
tm_num plot_turn(const struct tm_ctx *c);
/* Radians from a value in the angle unit. */
tm_num plot_radians(const struct tm_ctx *c, tm_num v);

void plot1d_draw(struct atom_surface *s, struct atom_rect area,
	const struct view2d *v, struct formula *fs, size_t n, struct tm_ctx *c,
	const struct plot_style *st);
size_t plot2d_draw(struct atom_surface *s, struct atom_rect area,
	const struct view2d *v, struct formula *fs, size_t n, struct tm_ctx *c,
	const struct plot_style *st, struct mark *marks);
void plot3d_draw(struct atom_surface *s, struct atom_rect area,
	const struct view3d *v, struct formula *fs, size_t n, struct tm_ctx *c,
	const struct plot_style *st);

/* Pretty display of a formula: superscripts, stacked fractions, root
 * signs. Returns the width used, in device pixels. */
int mathdisplay_draw(struct atom_surface *s, atom_widget *w, int x, int y_top,
	int height, const struct tm_node *n, atom_color fg);

/* Write a surface as an uncompressed PNG. 0 on success. */
int png_write_surface(const char *path, const struct atom_surface *s);
/* Drop cached 3D meshes after formulas change. */
void plot3d_forget(void);

#endif
