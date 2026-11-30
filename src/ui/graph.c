/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Graph mode: a list of formulas on the left, each with its colour,
 * a show/hide dot and the formula shown as written; the graph on the
 * right in 1D, 2D or 3D, chosen from the formulas unless a view button
 * says otherwise.
 *
 * Mouse: 2D and 1D drag to pan and zoom with the wheel around the
 * pointer; 3D drags to turn, right-drags, middle-drags or Shift-drags to
 * pan, and zooms with the wheel. Arrows do the same from the keyboard
 * when the graph has focus. Nothing redraws unless something changed. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ui/plot.h"
#include "ui/ui.h"

#define MAX_FORMULAS 12

static const atom_color colors[] = {
	0xffe2b44au, 0xff7fb3c2u, 0xffe07a5fu, 0xff86b86au,
	0xffc38fd6u, 0xfff2cc8fu, 0xff81b29au, 0xffe5989bu,
};

struct row {
	atom_widget *box, *swatch, *entry, *pretty, *msg;
	struct graph *g;
	size_t index;
};

enum view_choice { VIEW_AUTO, VIEW_1D, VIEW_2D, VIEW_3D };

struct graph {
	struct app *a;
	struct tm_ctx ctx;
	struct formula f[MAX_FORMULAS];
	struct row rows[MAX_FORMULAS];
	size_t shown;
	size_t current;
	atom_widget *canvas, *readout;
	atom_widget *view_buttons[4];
	enum view_choice choice;
	int kind;                 /* 1, 2 or 3 */
	struct view2d v2;
	bool v2_ready;
	struct view3d v3;
	struct mark marks[MAX_MARKS];
	size_t nmarks;
	bool dragging;
	uint32_t drag_button;
	unsigned drag_mods;
	int last_x, last_y;
	bool hover;
	int hover_x, hover_y;
	bool tracing;
	char copy[160];
};

static struct plot_style style_of(atom_widget *w)
{
	struct plot_style st = {
		.bg = atom_widget_color(w, "bg"),
		.grid = atom_widget_color(w, "grid"),
		.axis = atom_widget_color(w, "muted"),
		.fg = atom_widget_color(w, "fg"),
		.muted = atom_widget_color(w, "muted"),
		.font = atom_widget_font(w, ATOM_FONT_SANS, 12),
		.line = atom_widget_px(w, 2),
		.unit = atom_widget_px(w, 120),
	};
	if (st.line < 1)
		st.line = 1;
	return st;
}

static int effective_kind(struct graph *g)
{
	switch (g->choice) {
	case VIEW_1D: return 1;
	case VIEW_2D: return 2;
	case VIEW_3D: return 3;
	default: break;
	}
	int dim = 0;
	for (size_t i = 0; i < g->shown; i++) {
		int d = g->f[i].visible ? formula_dim(&g->f[i]) : 0;
		if (d > dim)
			dim = d;
	}
	return dim == 0 ? 2 : dim;
}

static void update_buttons(struct graph *g)
{
	for (int i = 0; i < 4; i++)
		atom_style(g->view_buttons[i], (int)g->choice == i ? "tabon" : "tool");
}

static void redraw(struct graph *g)
{
	g->kind = effective_kind(g);
	atom_canvas_redraw(g->canvas);
}

static void rebuild(struct graph *g)
{
	/* The graph has its own context: the scientific variables, then
	 * the definitions made here, in two passes so order does not
	 * matter. */
	tm_ctx_clear(&g->ctx);
	g->ctx.angle = g->a->ctx.angle;
	g->ctx.ans = g->a->ctx.ans;
	g->ctx.nvars = g->a->ctx.nvars;
	memcpy(g->ctx.vars, g->a->ctx.vars, sizeof g->ctx.vars);
	plot3d_forget();
	for (int pass = 0; pass < 2; pass++)
		for (size_t i = 0; i < g->shown; i++)
			formula_set(&g->f[i], atom_entry_text_get(g->rows[i].entry), &g->ctx);
	for (size_t i = 0; i < g->shown; i++) {
		struct formula *f = &g->f[i];
		atom_label_text_set(g->rows[i].msg, f->message);
		atom_style(g->rows[i].msg, f->kind == F_ERROR ? "error" : "muted");
		atom_canvas_redraw(g->rows[i].pretty);
		atom_canvas_redraw(g->rows[i].swatch);
	}
	/* Keep one empty row at the end. */
	if (g->shown < MAX_FORMULAS && g->shown > 0 &&
	    atom_entry_text_get(g->rows[g->shown - 1].entry)[0] != '\0') {
		atom_visible_set(g->rows[g->shown].box, true);
		g->shown++;
	}
	redraw(g);
}

static void on_changed(atom_widget *w, void *data)
{
	(void)w;
	rebuild(data);
}

static void focus_row(struct graph *g, size_t i)
{
	if (i >= MAX_FORMULAS)
		i = MAX_FORMULAS - 1;
	while (g->shown <= i) {
		atom_visible_set(g->rows[g->shown].box, true);
		g->shown++;
	}
	g->current = i;
	atom_focus(g->rows[i].entry);
}

static void on_activated(atom_widget *w, void *data)
{
	(void)w;
	struct row *r = data;
	focus_row(r->g, r->index + 1);
}

static void draw_swatch(atom_widget *w, struct atom_surface *s,
	struct atom_rect area, void *data)
{
	struct row *r = data;
	const struct formula *f = &r->g->f[r->index];
	float cx = area.x + area.w / 2.0f, cy = area.y + area.h / 2.0f;
	float rad = (area.w < area.h ? area.w : area.h) / 2.0f - 1;
	atom_color c = colors[r->index % (sizeof colors / sizeof colors[0])];
	atom_draw_disc(s, cx, cy, rad, c);
	if (!f->visible)
		atom_draw_disc(s, cx, cy, rad - atom_widget_px(w, 3),
			atom_widget_color(w, "bg"));
}

static bool swatch_input(atom_widget *w, const struct atom_canvas_input *in,
	void *data)
{
	struct row *r = data;
	if (in->type == ATOM_CANVAS_PRESS ||
	    (in->type == ATOM_CANVAS_KEY && (in->key == ATOM_KEY_SPACE ||
	     in->key == ATOM_KEY_ENTER))) {
		r->g->f[r->index].visible = !r->g->f[r->index].visible;
		atom_canvas_redraw(w);
		redraw(r->g);
		return true;
	}
	return in->type != ATOM_CANVAS_KEY;
}

static void draw_pretty(atom_widget *w, struct atom_surface *s,
	struct atom_rect area, void *data)
{
	struct row *r = data;
	const char *text = atom_entry_text_get(r->entry);
	if (text[0] == '\0')
		return;
	char closed[600];
	autoclose(text, closed, sizeof closed);
	struct tm_error err;
	struct tm_expr *e = tm_parse(closed, &err);
	if (e == NULL)
		return;
	atom_color fg = r->g->f[r->index].kind == F_ERROR ?
		atom_widget_color(w, "muted") : atom_widget_color(w, "fg");
	mathdisplay_draw(s, w, area.x + atom_widget_px(w, 4), area.y, area.h,
		e->root, fg);
	tm_expr_free(e);
}

/* The hover readout: a point of interest under the pointer, else a
 * trace on the nearest curve y = f(x). */
static void hover_info(struct graph *g, struct atom_surface *s,
	struct atom_rect a, const struct plot_style *st)
{
	g->tracing = false;
	if (!g->hover || g->dragging || g->kind != 2)
		return;
	float hx = (float)(a.x + g->hover_x), hy = (float)(a.y + g->hover_y);
	tm_num near = 10.0L * st->unit / 120;
	char x[40], y[40], buf[160];
	for (size_t i = 0; i < g->nmarks; i++) {
		const struct mark *m = &g->marks[i];
		if (fabsf(m->px - hx) <= near && fabsf(m->py - hy) <= near) {
			tm_format_num(m->x, 8, 10, TM_FMT_AUTO, false, x, sizeof x);
			tm_format_num(m->y, 8, 10, TM_FMT_AUTO, false, y, sizeof y);
			snprintf(buf, sizeof buf, "%s (%s, %s)", m->what, x, y);
			snprintf(g->copy, sizeof g->copy, "(%s, %s)", x, y);
			atom_draw_disc(s, m->px, m->py, 2.5f * st->line, st->fg);
			plot_text(s, st, (int)m->px + 8, (int)m->py - 8, buf, st->fg);
			g->tracing = true;
			return;
		}
	}
	tm_num wx = view2d_x(&g->v2, g->hover_x);
	for (size_t i = 0; i < g->shown; i++) {
		const struct formula *f = &g->f[i];
		if (!f->visible || f->kind != F_2D_YX)
			continue;
		tm_num wy = plot_eval(f->f, &g->ctx, wx, 0, 0);
		if (isnan(wy))
			continue;
		tm_num py = a.y + view2d_px_y(&g->v2, wy);
		if (fabsl(py - hy) > near * 1.5L)
			continue;
		tm_format_num(wx, 6, 10, TM_FMT_AUTO, false, x, sizeof x);
		tm_format_num(wy, 8, 10, TM_FMT_AUTO, false, y, sizeof y);
		snprintf(buf, sizeof buf, "(%s, %s)", x, y);
		snprintf(g->copy, sizeof g->copy, "%s", buf);
		atom_draw_disc(s, hx, (float)py, 2.5f * st->line, f->color);
		plot_text(s, st, (int)hx + 8, (int)py - 8, buf, st->fg);
		g->tracing = true;
		return;
	}
}

/* Is the pointer near a point of interest or a curve y = f(x)? */
static bool near_target(struct graph *g, atom_widget *w)
{
	tm_num near = atom_widget_px(w, 15);
	for (size_t i = 0; i < g->nmarks; i++) {
		struct atom_rect a = atom_geometry(w);
		if (fabsf(g->marks[i].px - (float)(a.x + g->hover_x)) <= near &&
		    fabsf(g->marks[i].py - (float)(a.y + g->hover_y)) <= near)
			return true;
	}
	tm_num wx = view2d_x(&g->v2, g->hover_x);
	for (size_t i = 0; i < g->shown; i++) {
		const struct formula *f = &g->f[i];
		if (!f->visible || f->kind != F_2D_YX)
			continue;
		tm_num wy = plot_eval(f->f, &g->ctx, wx, 0, 0);
		if (!isnan(wy) && fabsl(view2d_px_y(&g->v2, wy) - g->hover_y) <= near)
			return true;
	}
	return false;
}

static bool anything_drawn(const struct graph *g)
{
	for (size_t i = 0; i < g->shown; i++)
		if (g->f[i].visible && formula_dim(&g->f[i]) == g->kind)
			return true;
	return false;
}

static void render(struct graph *g, atom_widget *w, struct atom_surface *s,
	struct atom_rect area)
{
	struct plot_style st = style_of(w);
	if (!g->v2_ready || g->v2.scale <= 0) {
		view2d_reset(&g->v2, area.w, area.h, atom_widget_px(w, 20));
		g->v2_ready = true;
	}
	g->v2.w = area.w;
	g->v2.h = area.h;
	for (size_t i = 0; i < g->shown; i++)
		g->f[i].color = colors[i % (sizeof colors / sizeof colors[0])];
	g->nmarks = 0;
	switch (g->kind) {
	case 1:
		plot1d_draw(s, area, &g->v2, g->f, g->shown, &g->ctx, &st);
		break;
	case 3:
		plot3d_draw(s, area, &g->v3, g->f, g->shown, &g->ctx, &st);
		plot_text(s, &st, area.x + 8 * st.unit / 120, area.y + 18 * st.unit / 120,
			"Drag to turn · right-drag or Shift+drag to pan · wheel to zoom",
			st.muted);
		break;
	default:
		g->nmarks = plot2d_draw(s, area, &g->v2, g->f, g->shown, &g->ctx, &st,
			g->marks);
		hover_info(g, s, area, &st);
		break;
	}
	if (!anything_drawn(g) && g->kind != 1) {
		const char *hint = g->kind == 3 ?
			"Type a surface such as z = sin(x) cos(y), or (cos t, sin t, t/4)" :
			"Type a formula such as y = x^2, r = 1 + cos θ or x^2 + y^2 = 9";
		plot_text(s, &st, area.x + 8 * st.unit / 120, area.y + 40 * st.unit / 120,
			hint, st.muted);
	}
}

static void draw(atom_widget *w, struct atom_surface *s, struct atom_rect area,
	void *data)
{
	render(data, w, s, area);
}

static void readout(struct graph *g)
{
	if (!g->hover || g->kind == 3) {
		atom_label_text_set(g->readout, "");
		return;
	}
	char x[40], y[40], buf[120];
	tm_format_num(view2d_x(&g->v2, g->hover_x), 6, 10, TM_FMT_AUTO, false, x, sizeof x);
	if (g->kind == 1) {
		snprintf(buf, sizeof buf, "x = %s", x);
	} else {
		tm_format_num(view2d_y(&g->v2, g->hover_y), 6, 10, TM_FMT_AUTO, false, y,
			sizeof y);
		snprintf(buf, sizeof buf, "x = %s   y = %s", x, y);
	}
	atom_label_text_set(g->readout, buf);
}

static void pan_or_turn(struct graph *g, int dx, int dy, bool pan3d)
{
	if (g->kind == 3) {
		if (pan3d) {
			g->v3.pan_x += dx;
			g->v3.pan_y += dy;
		} else {
			view3d_rotate(&g->v3, dx, dy);
		}
	} else {
		view2d_pan(&g->v2, dx, g->kind == 1 ? 0 : dy);
	}
}

static void zoom(struct graph *g, tm_num factor, bool at_pointer)
{
	if (g->kind == 3) {
		view3d_zoom(&g->v3, factor);
		return;
	}
	tm_num px = at_pointer ? g->hover_x : g->v2.w / 2.0L;
	tm_num py = at_pointer ? g->hover_y : g->v2.h / 2.0L;
	view2d_zoom_at(&g->v2, px, py, factor);
}

static bool canvas_input(atom_widget *w, const struct atom_canvas_input *in,
	void *data)
{
	struct graph *g = data;
	switch (in->type) {
	case ATOM_CANVAS_PRESS:
		atom_focus(w);
		if (!g->dragging) {
			g->dragging = true;
			g->drag_button = in->button;
			g->drag_mods = in->mods;
			g->last_x = in->x;
			g->last_y = in->y;
			atom_canvas_cursor_set(w, ATOM_CANVAS_CURSOR_GRABBING);
		}
		return true;
	case ATOM_CANVAS_RELEASE:
		if (g->dragging && in->button == g->drag_button) {
			g->dragging = false;
			atom_canvas_cursor_set(w, g->kind == 3 ? ATOM_CANVAS_CURSOR_GRAB :
				ATOM_CANVAS_CURSOR_CROSSHAIR);
			redraw(g);
		}
		return true;
	case ATOM_CANVAS_MOTION: {
		g->hover = true;
		g->hover_x = in->x;
		g->hover_y = in->y;
		if (g->dragging) {
			int dx = in->x - g->last_x, dy = in->y - g->last_y;
			g->last_x = in->x;
			g->last_y = in->y;
			bool pan3d = g->drag_button != ATOM_POINTER_LEFT ||
				(g->drag_mods & ATOM_MOD_SHIFT) != 0;
			pan_or_turn(g, dx, dy, pan3d);
			redraw(g);
		} else if (g->kind == 2 && (g->tracing || near_target(g, w))) {
			/* Redraw for the trace only while there is one to show. */
			redraw(g);
		}
		readout(g);
		return true;
	}
	case ATOM_CANVAS_LEAVE:
		g->hover = false;
		readout(g);
		if (g->tracing)
			redraw(g);
		return true;
	case ATOM_CANVAS_SCROLL: {
		if (in->axis != ATOM_VERTICAL)
			return false;
		g->hover_x = in->x;
		g->hover_y = in->y;
		tm_num notch = atom_widget_px(w, 48);
		tm_num notches = notch > 0 ? in->delta / notch : 0;
		zoom(g, powl(1.15L, -notches), true);
		redraw(g);
		return true;
	}
	case ATOM_CANVAS_KEY: {
		bool shift = (in->mods & ATOM_MOD_SHIFT) != 0;
		int step = g->kind == 3 && !shift ? 15 : (g->v2.w > 0 ? g->v2.w / 10 : 40);
		int dx = 0, dy = 0;
		switch (in->key) {
		case ATOM_KEY_LEFT: dx = step; break;
		case ATOM_KEY_RIGHT: dx = -step; break;
		case ATOM_KEY_UP: dy = step; break;
		case ATOM_KEY_DOWN: dy = -step; break;
		default: return false;
		}
		if (in->mods & ~(unsigned)ATOM_MOD_SHIFT)
			return false;
		if (g->kind == 3 && !shift)
			pan_or_turn(g, -dx, -dy, false);
		else
			pan_or_turn(g, dx, dy, true);
		redraw(g);
		return true;
	}
	}
	return false;
}

/* Fit the 2D view to the curves y = f(x) across the current x range,
 * ignoring the top and bottom 5 % of values so poles do not dominate. */
static void fit(struct graph *g)
{
	if (g->kind == 3) {
		g->v3.zoom = 1;
		g->v3.pan_x = g->v3.pan_y = 0;
		return;
	}
	tm_num vals[4096];
	size_t n = 0;
	int w = g->v2.w > 0 ? g->v2.w : 400;
	for (size_t i = 0; i < g->shown; i++) {
		const struct formula *f = &g->f[i];
		if (!f->visible)
			continue;
		if (f->kind == F_2D_YX) {
			for (int k = 0; k <= 200 && n < 4096; k++) {
				tm_num y = plot_eval(f->f, &g->ctx,
					view2d_x(&g->v2, (tm_num)w * k / 200), 0, 0);
				if (isfinite(y))
					vals[n++] = y;
			}
		} else if (f->kind == F_1D_POINT && n < 4096) {
			vals[n++] = f->value;
		}
	}
	if (n == 0)
		return;
	for (size_t i = 1; i < n; i++)
		for (size_t j = i; j > 0 && vals[j - 1] > vals[j]; j--) {
			tm_num t = vals[j];
			vals[j] = vals[j - 1];
			vals[j - 1] = t;
		}
	tm_num lo = vals[n * 5 / 100], hi = vals[(n - 1) * 95 / 100];
	if (g->kind == 1) {
		g->v2.cx = (lo + hi) / 2;
		if (hi - lo > 0)
			g->v2.scale = g->v2.w * 0.8L / (hi - lo);
		return;
	}
	if (hi - lo < 1e-9L) {
		lo -= 1;
		hi += 1;
	}
	g->v2.cy = (lo + hi) / 2;
	tm_num yscale = g->v2.h * 0.85L / (hi - lo);
	if (yscale < g->v2.scale)
		g->v2.scale = yscale;
}

/* Ctrl+S in graph mode: the graph as a PNG in the home folder, stored
 * without compression so no zlib is needed. */
static uint32_t crc_table[256];

static uint32_t crc(uint32_t c, const unsigned char *p, size_t n)
{
	if (crc_table[1] == 0)
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t v = i;
			for (int k = 0; k < 8; k++)
				v = v & 1 ? 0xedb88320u ^ (v >> 1) : v >> 1;
			crc_table[i] = v;
		}
	c ^= 0xffffffffu;
	for (size_t i = 0; i < n; i++)
		c = crc_table[(c ^ p[i]) & 0xff] ^ (c >> 8);
	return c ^ 0xffffffffu;
}

static void put32(unsigned char *p, uint32_t v)
{
	p[0] = (unsigned char)(v >> 24);
	p[1] = (unsigned char)(v >> 16);
	p[2] = (unsigned char)(v >> 8);
	p[3] = (unsigned char)v;
}

static int chunk(FILE *f, const char *type, const unsigned char *data, size_t n)
{
	unsigned char head[8];
	put32(head, (uint32_t)n);
	memcpy(head + 4, type, 4);
	uint32_t c = crc(crc(0, (const unsigned char *)type, 4), data, n);
	unsigned char tail[4];
	put32(tail, c);
	return fwrite(head, 1, 8, f) == 8 && (n == 0 || fwrite(data, 1, n, f) == n) &&
		fwrite(tail, 1, 4, f) == 4 ? 0 : -1;
}

static int png_write(const char *path, const uint32_t *px, int w, int h, int stride)
{
	size_t row = (size_t)w * 3 + 1, raw_n = row * (size_t)h;
	size_t blocks = raw_n / 65535 + 1;
	size_t z_n = 2 + raw_n + blocks * 5 + 4;
	unsigned char *raw = malloc(raw_n), *z = malloc(z_n);
	FILE *f = NULL;
	int rc = -1;
	if (raw == NULL || z == NULL)
		goto out;
	for (int y = 0; y < h; y++) {
		unsigned char *r = raw + row * (size_t)y;
		r[0] = 0;
		for (int x = 0; x < w; x++) {
			uint32_t p = px[(size_t)y * (size_t)stride + (size_t)x];
			r[1 + 3 * x] = (unsigned char)(p >> 16);
			r[2 + 3 * x] = (unsigned char)(p >> 8);
			r[3 + 3 * x] = (unsigned char)p;
		}
	}
	size_t o = 0;
	z[o++] = 0x78;
	z[o++] = 0x01;
	uint32_t a = 1, b = 0;
	for (size_t i = 0; i < raw_n; i++) {
		a = (a + raw[i]) % 65521;
		b = (b + a) % 65521;
	}
	for (size_t done = 0; done < raw_n || done == 0;) {
		size_t len = raw_n - done > 65535 ? 65535 : raw_n - done;
		z[o++] = done + len == raw_n ? 1 : 0;
		z[o++] = (unsigned char)len;
		z[o++] = (unsigned char)(len >> 8);
		z[o++] = (unsigned char)~len;
		z[o++] = (unsigned char)(~len >> 8);
		memcpy(z + o, raw + done, len);
		o += len;
		done += len;
		if (raw_n == 0)
			break;
	}
	put32(z + o, (b << 16) | a);
	o += 4;
	f = fopen(path, "wb");
	if (f == NULL)
		goto out;
	static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	unsigned char ihdr[13];
	put32(ihdr, (uint32_t)w);
	put32(ihdr + 4, (uint32_t)h);
	ihdr[8] = 8;
	ihdr[9] = 2;
	ihdr[10] = ihdr[11] = ihdr[12] = 0;
	if (fwrite(sig, 1, 8, f) == 8 && chunk(f, "IHDR", ihdr, 13) == 0 &&
	    chunk(f, "IDAT", z, o) == 0 && chunk(f, "IEND", NULL, 0) == 0)
		rc = 0;
out:
	if (f != NULL && fclose(f) != 0)
		rc = -1;
	free(raw);
	free(z);
	return rc;
}

int png_write_surface(const char *path, const struct atom_surface *s)
{
	return png_write(path, s->px, s->w, s->h, s->stride);
}

static void save_png(struct graph *g)
{
	struct atom_rect area = atom_geometry(g->canvas);
	if (area.w <= 0 || area.h <= 0)
		return;
	uint32_t *px = calloc((size_t)area.w * (size_t)area.h, sizeof *px);
	if (px == NULL)
		return;
	struct atom_surface s;
	atom_surface_init(&s, px, area.w, area.h, area.w);
	struct atom_rect local = { 0, 0, area.w, area.h };
	bool hover = g->hover;
	g->hover = false;
	render(g, g->canvas, &s, local);
	g->hover = hover;
	const char *home = getenv("HOME");
	char path[512];
	time_t now = time(NULL);
	struct tm tm;
	localtime_r(&now, &tm);
	char stamp[32];
	strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &tm);
	snprintf(path, sizeof path, "%s/tam-math-graph-%s.png", home ? home : ".", stamp);
	if (png_write(path, px, area.w, area.h, area.w) == 0)
		app_status(g->a, "Saved the graph to %s", path);
	else
		app_status(g->a, "Cannot write %s", path);
	free(px);
}

bool graph_action(struct graph *g, enum action act)
{
	switch (act) {
	case ACT_EVALUATE:
		focus_row(g, g->current + 1);
		return true;
	case ACT_CANCEL:
	case ACT_CLEAR_ENTRY: {
		atom_widget *e = graph_focused_entry(g);
		if (e != NULL)
			atom_entry_text_set(e, "");
		return e != NULL || act == ACT_CANCEL;
	}
	case ACT_NEW_FORMULA: {
		size_t i = 0;
		while (i < g->shown && atom_entry_text_get(g->rows[i].entry)[0] != '\0')
			i++;
		focus_row(g, i);
		return true;
	}
	case ACT_ZOOM_IN:
	case ACT_ZOOM_OUT:
		zoom(g, act == ACT_ZOOM_IN ? 1.25L : 0.8L, false);
		redraw(g);
		return true;
	case ACT_VIEW_RESET:
		if (g->kind == 3)
			view3d_reset(&g->v3);
		else
			g->v2_ready = false;
		redraw(g);
		return true;
	case ACT_VIEW_FIT:
		fit(g);
		redraw(g);
		return true;
	case ACT_VIEW_AUTO: case ACT_VIEW_1D: case ACT_VIEW_2D: case ACT_VIEW_3D:
		g->choice = (enum view_choice)(act - ACT_VIEW_AUTO);
		update_buttons(g);
		redraw(g);
		atom_canvas_cursor_set(g->canvas, effective_kind(g) == 3 ?
			ATOM_CANVAS_CURSOR_GRAB : ATOM_CANVAS_CURSOR_CROSSHAIR);
		return true;
	case ACT_SAVE:
		save_png(g);
		return true;
	default:
		return false;
	}
}

static void on_view(atom_widget *w, void *data)
{
	struct graph *g = data;
	for (int i = 0; i < 4; i++)
		if (g->view_buttons[i] == w)
			graph_action(g, (enum action)(ACT_VIEW_AUTO + i));
}

static void on_tool(atom_widget *w, void *data)
{
	struct graph *g = data;
	graph_action(g, (enum action)(intptr_t)atom_data_get(w));
	atom_focus(g->canvas);
}

void graph_insert(struct graph *g, const char *text)
{
	atom_widget *e = graph_focused_entry(g);
	if (e == NULL) {
		focus_row(g, g->current);
		e = g->rows[g->current].entry;
	}
	atom_entry_insert(e, text);
}

void graph_focus(struct graph *g)
{
	focus_row(g, g->current);
}

atom_widget *graph_focused_entry(struct graph *g)
{
	for (size_t i = 0; i < g->shown; i++) {
		if (atom_focused(g->rows[i].entry)) {
			g->current = i;
			return g->rows[i].entry;
		}
	}
	return NULL;
}

const char *graph_copy_text(struct graph *g)
{
	if (g->tracing && g->copy[0] != '\0')
		return g->copy;
	const struct formula *f = &g->f[g->current];
	if (f->kind == F_1D_POINT) {
		format_plain(f->value, 10, TM_FMT_AUTO, g->copy, sizeof g->copy);
		return g->copy;
	}
	return atom_entry_text_get(g->rows[g->current].entry);
}

void graph_angle_changed(struct graph *g)
{
	if (g != NULL)
		rebuild(g);
}

void graph_formula_set(struct graph *g, size_t i, const char *text)
{
	if (i >= MAX_FORMULAS)
		return;
	while (g->shown <= i) {
		atom_visible_set(g->rows[g->shown].box, true);
		g->shown++;
	}
	atom_entry_text_set(g->rows[i].entry, text);
	rebuild(g);
}

atom_widget *graph_canvas(struct graph *g)
{
	return g->canvas;
}

const struct view3d *graph_view3d(struct graph *g)
{
	return &g->v3;
}

int graph_view_kind(struct graph *g)
{
	return g->kind;
}

static void build_row(struct graph *g, atom_widget *list, size_t i)
{
	struct row *r = &g->rows[i];
	r->g = g;
	r->index = i;
	r->box = atom_box_add(list, ATOM_VERTICAL);
	atom_style(r->box, "card");
	atom_widget *line = atom_box_add(r->box, ATOM_HORIZONTAL);
	r->swatch = atom_canvas_add(line, draw_swatch, r);
	atom_min_size(r->swatch, 18, 18);
	atom_align(r->swatch, ATOM_CENTER, ATOM_CENTER);
	atom_canvas_input_set(r->swatch, swatch_input, r);
	atom_canvas_cursor_set(r->swatch, ATOM_CANVAS_CURSOR_POINTER);
	atom_tooltip_set(r->swatch, "Show or hide this formula");
	r->entry = atom_entry_add(line);
	atom_expand(r->entry, 1, 0);
	atom_entry_placeholder_set(r->entry, i == 0 ? "y = x^2" : "");
	atom_on(r->entry, ATOM_CHANGED, on_changed, g);
	atom_on(r->entry, ATOM_ACTIVATED, on_activated, r);
	r->pretty = atom_canvas_add(r->box, draw_pretty, r);
	atom_min_size(r->pretty, 0, 38);
	atom_expand(r->pretty, 1, 0);
	r->msg = atom_label_add(r->box, "");
	atom_style(r->msg, "muted");
	atom_label_wrap_set(r->msg, true);
	g->f[i].visible = true;
	atom_visible_set(r->box, i == 0);
}

struct graph *graph_build(struct app *a, atom_widget *parent)
{
	struct graph *g = calloc(1, sizeof *g);
	if (g == NULL)
		return NULL;
	g->a = a;
	tm_ctx_init(&g->ctx);
	view3d_reset(&g->v3);
	g->kind = 2;
	atom_widget *panes = atom_panes_add(parent, ATOM_HORIZONTAL);
	atom_expand(panes, 1, 1);
	atom_panes_ratio_set(panes, 0.34);
	atom_widget *left = atom_panes_first(panes);
	atom_widget *head = atom_box_add(left, ATOM_HORIZONTAL);
	atom_widget *title = atom_label_add(head, "Formulas");
	atom_style(title, "heading");
	atom_expand(title, 1, 0);
	atom_widget *add = atom_button_add(head, "New");
	atom_style(add, "tool");
	atom_tooltip_set(add, "Start a new formula (Ctrl+N)");
	atom_data_set(add, (void *)(intptr_t)ACT_NEW_FORMULA);
	atom_on(add, ATOM_CLICKED, on_tool, g);
	atom_widget *scroll = atom_scroller_add(left);
	atom_expand(scroll, 1, 1);
	atom_scroller_policy_set(scroll, ATOM_SCROLL_OFF, ATOM_SCROLL_AUTO);
	atom_widget *list = atom_box_add(scroll, ATOM_VERTICAL);
	for (size_t i = 0; i < MAX_FORMULAS; i++)
		build_row(g, list, i);
	g->shown = 1;
	atom_widget *hint = atom_label_add(left,
		"y = sin x · x^2 + y^2 = 9 · r = 1 + cos θ · (cos t, sin 2t) · "
		"x^2 < 4 · z = x y · a = 2 then y = a x");
	atom_label_wrap_set(hint, true);
	atom_style(hint, "small");

	atom_widget *right = atom_panes_second(panes);
	atom_widget *bar = atom_box_add(right, ATOM_HORIZONTAL);
	static const char *const views[] = { "Auto", "1D", "2D", "3D" };
	static const char *const view_tips[] = {
		"Choose the view from the formulas", "Number line",
		"The plane", "Three dimensions",
	};
	for (int i = 0; i < 4; i++) {
		g->view_buttons[i] = atom_button_add(bar, views[i]);
		atom_tooltip_set(g->view_buttons[i], view_tips[i]);
		atom_on(g->view_buttons[i], ATOM_CLICKED, on_view, g);
	}
	atom_widget *gap = atom_box_add(bar, ATOM_HORIZONTAL);
	atom_expand(gap, 1, 0);
	static const struct { const char *label, *tip; enum action act; } tools[] = {
		{ "Fit", "Fit the view to what is drawn", ACT_VIEW_FIT },
		{ "Reset", "Reset the view (Ctrl+0)", ACT_VIEW_RESET },
		{ "−", "Zoom out (Ctrl+-)", ACT_ZOOM_OUT },
		{ "+", "Zoom in (Ctrl+=)", ACT_ZOOM_IN },
	};
	for (size_t i = 0; i < sizeof tools / sizeof tools[0]; i++) {
		atom_widget *b = atom_button_add(bar, tools[i].label);
		atom_style(b, "tool");
		atom_tooltip_set(b, tools[i].tip);
		atom_data_set(b, (void *)(intptr_t)tools[i].act);
		atom_on(b, ATOM_CLICKED, on_tool, g);
	}
	update_buttons(g);
	g->canvas = atom_canvas_add(right, draw, g);
	atom_expand(g->canvas, 1, 1);
	atom_min_size(g->canvas, 200, 200);
	atom_canvas_input_set(g->canvas, canvas_input, g);
	atom_canvas_cursor_set(g->canvas, ATOM_CANVAS_CURSOR_CROSSHAIR);
	g->readout = atom_label_add(right, "");
	atom_style(g->readout, "status");
	return g;
}

void graph_free(struct graph *g)
{
	if (g == NULL)
		return;
	for (size_t i = 0; i < MAX_FORMULAS; i++)
		formula_clear(&g->f[i]);
	tm_ctx_clear(&g->ctx);
	free(g);
}
