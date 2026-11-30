/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Show a formula as it is written: powers raised and smaller, division
 * as a stacked fraction, square roots under a bar, × and − for * and -,
 * |x| for abs(x). The typed text stays plain, so copying always works
 * (ideas/desmos.md). Layout is two passes over the tree: measure a box
 * (width, ascent, descent), then draw at a baseline. */
#include <stdio.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

struct box {
	int w, asc, desc;
};

struct md {
	struct atom_surface *s;
	atom_widget *w;
	atom_color fg;
	int base_px;           /* level 0 font size, logical */
	bool draw;
};

static struct atom_font *font_at(struct md *m, int level)
{
	int px = m->base_px;
	if (level == 1)
		px = m->base_px * 3 / 4;
	else if (level >= 2)
		px = m->base_px * 5 / 8;
	return atom_widget_font(m->w, ATOM_FONT_SANS, px);
}

static struct box text_box(struct md *m, int level, const char *t, int x, int y)
{
	struct atom_font *f = font_at(m, level);
	struct box b = { 0, 0, 0 };
	if (f == NULL)
		return b;
	b.w = atom_text_width(f, t, strlen(t));
	b.asc = f->ascent;
	b.desc = f->descent;
	if (m->draw)
		atom_text_draw(m->s, f, x, y, t, strlen(t), m->fg);
	return b;
}

static int prec(const struct tm_node *n)
{
	switch (n->kind) {
	case TM_EQ: case TM_NE: case TM_LT: case TM_LE: case TM_GT: case TM_GE:
		return 1;
	case TM_AND: case TM_OR: case TM_XOR:
		return 2;
	case TM_SHL: case TM_SHR:
		return 3;
	case TM_ADD: case TM_SUB:
		return 4;
	case TM_MUL: case TM_MOD:
		return 5;
	case TM_DIV:
		return 9; /* a fraction needs no brackets */
	case TM_NEG: case TM_NOT:
		return 6;
	case TM_POW:
		return 7;
	case TM_FACT: case TM_PERCENT: case TM_DEGREES:
		return 8;
	default:
		return 9;
	}
}

static struct box layout(struct md *m, const struct tm_node *n, int level,
	int x, int y);

static void grow(struct box *b, struct box part)
{
	b->w += part.w;
	if (part.asc > b->asc)
		b->asc = part.asc;
	if (part.desc > b->desc)
		b->desc = part.desc;
}

/* A child, in brackets when it binds more loosely than its parent. */
static struct box child(struct md *m, const struct tm_node *n, int min_prec,
	int level, int x, int y)
{
	if (prec(n) >= min_prec)
		return layout(m, n, level, x, y);
	struct box b = text_box(m, level, "(", x, y);
	grow(&b, layout(m, n, level, x + b.w, y));
	grow(&b, text_box(m, level, ")", x + b.w, y));
	return b;
}

static struct box seq(struct md *m, int level, int x, int y,
	const struct tm_node *a, int pa, const char *op, const struct tm_node *b,
	int pb)
{
	struct box out = child(m, a, pa, level, x, y);
	grow(&out, text_box(m, level, op, x + out.w, y));
	grow(&out, child(m, b, pb, level, x + out.w, y));
	return out;
}

/* Does a product read well without a × sign: 2x, 3sin x, 2(x+1)? */
static bool juxtapose(const struct tm_node *a, const struct tm_node *b)
{
	if (b->kind == TM_NUM)
		return false;
	if (a->kind == TM_NUM)
		return true;
	return (a->kind == TM_VAR || a->kind == TM_POW) &&
		(b->kind == TM_VAR || b->kind == TM_CALL);
}

static struct box layout(struct md *m, const struct tm_node *n, int level,
	int x, int y)
{
	char buf[64];
	struct box b = { 0, 0, 0 };
	switch (n->kind) {
	case TM_NUM:
		format_plain(n->num, n->base ? n->base : 10, TM_FMT_AUTO, buf, sizeof buf);
		return text_box(m, level, buf, x, y);
	case TM_VAR:
		return text_box(m, level, strcmp(n->name, "pi") == 0 ? "π" :
			strcmp(n->name, "theta") == 0 ? "θ" : n->name, x, y);
	case TM_CALL: {
		bool root = strcmp(n->name, "sqrt") == 0 && n->nargs == 1;
		bool cube = strcmp(n->name, "cbrt") == 0 && n->nargs == 1;
		if (strcmp(n->name, "abs") == 0 && n->nargs == 1) {
			b = text_box(m, level, "|", x, y);
			grow(&b, layout(m, n->args[0], level, x + b.w, y));
			grow(&b, text_box(m, level, "|", x + b.w, y));
			return b;
		}
		if (root || cube) {
			b = text_box(m, level, cube ? "³√" : "√", x, y);
			int start = x + b.w;
			struct box arg = layout(m, n->args[0], level, start, y);
			grow(&b, arg);
			b.asc += 2;
			if (m->draw)
				atom_draw_fill(m->s, (struct atom_rect){ start, y - arg.asc - 1,
					arg.w + 1, 1 }, m->fg);
			b.w += 2;
			return b;
		}
		b = text_box(m, level, n->name, x, y);
		grow(&b, text_box(m, level, "(", x + b.w, y));
		for (size_t i = 0; i < n->nargs; i++) {
			if (i > 0)
				grow(&b, text_box(m, level, ", ", x + b.w, y));
			grow(&b, layout(m, n->args[i], level, x + b.w, y));
		}
		grow(&b, text_box(m, level, ")", x + b.w, y));
		return b;
	}
	case TM_NEG:
		b = text_box(m, level, "−", x, y);
		grow(&b, child(m, n->args[0], 7, level, x + b.w, y));
		return b;
	case TM_NOT:
		b = text_box(m, level, "not ", x, y);
		grow(&b, child(m, n->args[0], 6, level, x + b.w, y));
		return b;
	case TM_ADD:
		return seq(m, level, x, y, n->args[0], 4, " + ", n->args[1], 5);
	case TM_SUB:
		return seq(m, level, x, y, n->args[0], 4, " − ", n->args[1], 5);
	case TM_MUL:
		if (juxtapose(n->args[0], n->args[1]))
			return seq(m, level, x, y, n->args[0], 5, "", n->args[1], 6);
		return seq(m, level, x, y, n->args[0], 5, " × ", n->args[1], 6);
	case TM_MOD:
		return seq(m, level, x, y, n->args[0], 5, " mod ", n->args[1], 6);
	case TM_DIV: {
		/* Measure both parts, then centre them over and under a bar. */
		bool was = m->draw;
		m->draw = false;
		int sub = level == 0 ? 1 : level;
		struct box num = layout(m, n->args[0], sub, 0, 0);
		struct box den = layout(m, n->args[1], sub, 0, 0);
		m->draw = was;
		int w = (num.w > den.w ? num.w : den.w) + 4;
		struct atom_font *f = font_at(m, level);
		int axis = f != NULL ? f->ascent / 3 : 4;
		int bar_y = y - axis;
		layout(m, n->args[0], sub, x + (w - num.w) / 2, bar_y - 2 - num.desc);
		layout(m, n->args[1], sub, x + (w - den.w) / 2, bar_y + 2 + den.asc);
		if (m->draw)
			atom_draw_fill(m->s, (struct atom_rect){ x + 1, bar_y, w - 2, 1 }, m->fg);
		b.w = w + 2;
		b.asc = axis + 2 + num.desc + num.asc;
		b.desc = den.asc + den.desc + 2 - axis;
		if (b.desc < 0)
			b.desc = 0;
		return b;
	}
	case TM_POW: {
		b = child(m, n->args[0], 8, level, x, y);
		struct atom_font *f = font_at(m, level);
		int raise = f != NULL ? f->ascent * 2 / 5 : 6;
		struct box e = layout(m, n->args[1], level + 1, x + b.w + 1, y - raise);
		b.w += e.w + 1;
		if (e.asc + raise > b.asc)
			b.asc = e.asc + raise;
		return b;
	}
	case TM_FACT:
		b = child(m, n->args[0], 8, level, x, y);
		grow(&b, text_box(m, level, "!", x + b.w, y));
		return b;
	case TM_PERCENT:
		b = child(m, n->args[0], 8, level, x, y);
		grow(&b, text_box(m, level, "%", x + b.w, y));
		return b;
	case TM_DEGREES:
		b = child(m, n->args[0], 8, level, x, y);
		grow(&b, text_box(m, level, "°", x + b.w, y));
		return b;
	case TM_AND:
		return seq(m, level, x, y, n->args[0], 2, " and ", n->args[1], 3);
	case TM_OR:
		return seq(m, level, x, y, n->args[0], 2, " or ", n->args[1], 3);
	case TM_XOR:
		return seq(m, level, x, y, n->args[0], 2, " xor ", n->args[1], 3);
	case TM_SHL:
		return seq(m, level, x, y, n->args[0], 3, " << ", n->args[1], 4);
	case TM_SHR:
		return seq(m, level, x, y, n->args[0], 3, " >> ", n->args[1], 4);
	case TM_EQ: case TM_NE: case TM_LT: case TM_LE: case TM_GT: case TM_GE: {
		static const char *const ops[] = { " = ", " ≠ ", " < ", " ≤ ", " > ", " ≥ " };
		return seq(m, level, x, y, n->args[0], 1, ops[n->kind - TM_EQ],
			n->args[1], 2);
	}
	case TM_TUPLE:
		b = text_box(m, level, "(", x, y);
		for (size_t i = 0; i < n->nargs; i++) {
			if (i > 0)
				grow(&b, text_box(m, level, ", ", x + b.w, y));
			grow(&b, layout(m, n->args[i], level, x + b.w, y));
		}
		grow(&b, text_box(m, level, ")", x + b.w, y));
		return b;
	}
	return b;
}

int mathdisplay_draw(struct atom_surface *s, atom_widget *w, int x, int y_top,
	int height, const struct tm_node *n, atom_color fg)
{
	if (n == NULL)
		return 0;
	struct md m = { .s = s, .w = w, .fg = fg, .base_px = 15, .draw = false };
	struct box b = layout(&m, n, 0, 0, 0);
	/* Shrink a tall formula to fit the row. */
	int total = b.asc + b.desc;
	if (total > height && total > 0) {
		m.base_px = m.base_px * height / total;
		if (m.base_px < 12)
			m.base_px = 12;
		b = layout(&m, n, 0, 0, 0);
		total = b.asc + b.desc;
	}
	int baseline = y_top + (height - total) / 2 + b.asc;
	m.draw = true;
	layout(&m, n, 0, x, baseline);
	return b.w;
}
