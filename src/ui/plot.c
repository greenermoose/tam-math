/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Drawing helpers shared by the 1D, 2D and 3D renderers. */
#include <string.h>

#include "ui/plot.h"

void plot_text(struct atom_surface *s, const struct plot_style *st, int x,
	int y, const char *text, atom_color c)
{
	if (st->font == NULL || text == NULL)
		return;
	atom_text_draw(s, st->font, x, y, text, strlen(text), c);
}

atom_color plot_alpha(atom_color c, unsigned alpha)
{
	return (c & 0x00ffffffu) | ((atom_color)(alpha & 0xffu) << 24);
}

void plot_line(struct atom_surface *s, const float *xy, size_t n, float width,
	atom_color c)
{
	/* Overlap chunks by one point so the line stays joined. */
	while (n >= 2) {
		size_t chunk = n > ATOM_DRAW_POINTS_MAX / 2 ? ATOM_DRAW_POINTS_MAX / 2 : n;
		atom_draw_polyline(s, xy, chunk, width, c);
		if (chunk == n)
			break;
		xy += 2 * (chunk - 1);
		n -= chunk - 1;
	}
}
