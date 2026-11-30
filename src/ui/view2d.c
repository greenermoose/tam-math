/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The plane's transform. Screen y grows down; world y grows up. One
 * scale serves both axes, so circles stay round (ideas/numworks.md). */
#include <math.h>

#include "ui/plot.h"

void view2d_reset(struct view2d *v, int w, int h, int unit_px)
{
	v->cx = 0;
	v->cy = 0;
	v->w = w;
	v->h = h;
	/* x from -10 to 10 across the narrower side, at least 20 px a unit. */
	int side = w < h ? w : h;
	v->scale = side > 0 ? side / 20.0L : 20;
	if (v->scale < unit_px)
		v->scale = unit_px;
}

tm_num view2d_px_x(const struct view2d *v, tm_num x)
{
	return v->w / 2.0L + (x - v->cx) * v->scale;
}

tm_num view2d_px_y(const struct view2d *v, tm_num y)
{
	return v->h / 2.0L - (y - v->cy) * v->scale;
}

tm_num view2d_x(const struct view2d *v, tm_num px)
{
	return v->cx + (px - v->w / 2.0L) / v->scale;
}

tm_num view2d_y(const struct view2d *v, tm_num py)
{
	return v->cy - (py - v->h / 2.0L) / v->scale;
}

void view2d_zoom_at(struct view2d *v, tm_num px, tm_num py, tm_num factor)
{
	tm_num x = view2d_x(v, px), y = view2d_y(v, py);
	tm_num s = v->scale * factor;
	if (s < 1e-12L || s > 1e15L)
		return;
	v->scale = s;
	/* Keep (x, y) under the pointer. */
	v->cx = x - (px - v->w / 2.0L) / v->scale;
	v->cy = y + (py - v->h / 2.0L) / v->scale;
}

void view2d_pan(struct view2d *v, tm_num dx_px, tm_num dy_px)
{
	v->cx -= dx_px / v->scale;
	v->cy += dy_px / v->scale;
}

tm_num nice_step(tm_num scale, tm_num target_px)
{
	tm_num raw = target_px / scale;
	tm_num p = powl(10, floorl(log10l(raw)));
	tm_num m = raw / p;
	tm_num step = m < 1.5L ? 1 : m < 3.5L ? 2 : m < 7.5L ? 5 : 10;
	return step * p;
}
