/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Scientific mode: a paper tape of results above a line you type in,
 * with a live preview of the answer, and labelled keys for every group
 * of functions. Each key does one thing; an inverse sits beside its
 * function (ideas/synthesis.md). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/ui.h"

struct scientific {
	struct app *a;
	atom_widget *entry, *preview, *list;
	bool selecting;
	size_t recall;          /* history position for Up and Down */
	char copy[160];
};

struct key {
	const char *label, *insert, *tip;
	enum action act;
};

#define ROW_KEYS 8
static const struct {
	const char *group;
	struct key keys[ROW_KEYS];
} rows[] = {
	{ "Trig", { { "sin", "sin(", "sine", 0 }, { "sin⁻¹", "asin(", "inverse sine", 0 },
		{ "cos", "cos(", "cosine", 0 }, { "cos⁻¹", "acos(", "inverse cosine", 0 },
		{ "tan", "tan(", "tangent", 0 }, { "tan⁻¹", "atan(", "inverse tangent", 0 },
		{ "°", "°", "degrees, whatever the angle unit: sin(30°)", 0 },
		{ "atan2", "atan2(", "angle of the point (x, y): atan2(y, x)", 0 } } },
	{ "Hyperbolic", { { "sinh", "sinh(", "hyperbolic sine", 0 },
		{ "sinh⁻¹", "asinh(", "inverse hyperbolic sine", 0 },
		{ "cosh", "cosh(", "hyperbolic cosine", 0 },
		{ "cosh⁻¹", "acosh(", "inverse hyperbolic cosine", 0 },
		{ "tanh", "tanh(", "hyperbolic tangent", 0 },
		{ "tanh⁻¹", "atanh(", "inverse hyperbolic tangent", 0 },
		{ "deg", "deg(", "radians to degrees", 0 },
		{ "rad", "rad(", "degrees to radians", 0 } } },
	{ "Powers", { { "x²", "²", "square", 0 }, { "xʸ", "^", "power: 2^10", 0 },
		{ "√", "√(", "square root", 0 }, { "³√", "cbrt(", "cube root", 0 },
		{ "ⁿ√", "root(", "n-th root: root(n, x)", 0 },
		{ "1/x", "^-1", "reciprocal", 0 },
		{ "eˣ", "e^", "e to the power", 0 }, { "10ˣ", "10^", "ten to the power", 0 } } },
	{ "Logs", { { "ln", "ln(", "natural logarithm", 0 },
		{ "log", "log(", "logarithm base 10; log(b, x) for base b", 0 },
		{ "log₂", "log2(", "logarithm base 2", 0 },
		{ "exp", "exp(", "e to the power", 0 },
		{ "|x|", "abs(", "absolute value, also |x|", 0 },
		{ "n!", "!", "factorial", 0 },
		{ "nCr", "ncr(", "combinations: ncr(n, k)", 0 },
		{ "nPr", "npr(", "permutations: npr(n, k)", 0 } } },
	{ "Number", { { "mod", " mod ", "remainder: 7 mod 3", 0 },
		{ "gcd", "gcd(", "greatest common divisor", 0 },
		{ "lcm", "lcm(", "least common multiple", 0 },
		{ "⌊x⌋", "floor(", "round down", 0 }, { "⌈x⌉", "ceil(", "round up", 0 },
		{ "round", "round(", "round, or round(x, n) to n decimals", 0 },
		{ "rand", "rand()", "random number from 0 to 1", 0 },
		{ "mean", "mean(", "average: mean(1, 2, 3)", 0 } } },
	{ "Values", { { "π", "π", "pi", 0 }, { "e", "e", "Euler's number", 0 },
		{ "φ", "φ", "golden ratio", 0 }, { "ans", "ans", "the last answer", 0 },
		{ "M+", NULL, "add the last answer to memory", ACT_MEMORY_ADD },
		{ "M−", NULL, "subtract the last answer from memory", ACT_MEMORY_SUBTRACT },
		{ "MR", NULL, "insert the memory", ACT_MEMORY_RECALL },
		{ "MC", NULL, "clear the memory", ACT_MEMORY_CLEAR } } },
	{ "Bits", { { "hex", "hex(", "show the result in hexadecimal", 0 },
		{ "bin", "bin(", "show the result in binary", 0 },
		{ "0x", "0x", "type a hexadecimal number", 0 },
		{ "0b", "0b", "type a binary number", 0 },
		{ "and", " and ", "bitwise and (also &)", 0 },
		{ "or", " or ", "bitwise or", 0 }, { "xor", " xor ", "bitwise exclusive or", 0 },
		{ "<<", " << ", "shift left (>> shifts right)", 0 } } },
};

static const struct key pad[5][4] = {
	{ { "(", "(", NULL, 0 }, { ")", ")", NULL, 0 }, { ",", ", ", "between arguments", 0 },
	  { "÷", "÷", NULL, 0 } },
	{ { "7", "7", NULL, 0 }, { "8", "8", NULL, 0 }, { "9", "9", NULL, 0 },
	  { "×", "×", NULL, 0 } },
	{ { "4", "4", NULL, 0 }, { "5", "5", NULL, 0 }, { "6", "6", NULL, 0 },
	  { "−", "-", NULL, 0 } },
	{ { "1", "1", NULL, 0 }, { "2", "2", NULL, 0 }, { "3", "3", NULL, 0 },
	  { "+", "+", NULL, 0 } },
	{ { "0", "0", NULL, 0 }, { ".", ".", NULL, 0 }, { "C", NULL, "clear the line (Escape)", ACT_CANCEL },
	  { "=", NULL, "calculate (Enter)", ACT_EVALUATE } },
};

static void set_preview(struct scientific *s, const char *text, const char *style)
{
	atom_label_text_set(s->preview, text);
	atom_style(s->preview, style);
}

/* An expression that starts with an operator continues from ans. */
static void with_ans(const char *text, char *out, size_t size)
{
	const char *p = text;
	while (*p == ' ')
		p++;
	static const char *const ops[] = { "+", "*", "/", "^", "×", "÷", "²", "³",
		"!", "%", "mod " };
	for (size_t i = 0; i < sizeof ops / sizeof ops[0]; i++) {
		if (strncmp(p, ops[i], strlen(ops[i])) == 0) {
			snprintf(out, size, "ans%s", p);
			return;
		}
	}
	snprintf(out, size, "%s", text);
}

static void update_preview(struct scientific *s)
{
	const char *text = atom_entry_text_get(s->entry);
	if (text[0] == '\0') {
		set_preview(s, "", "preview");
		return;
	}
	char closed[1024], full[1100];
	autoclose(text, closed, sizeof closed);
	with_ans(closed, full, sizeof full);
	struct tm_error err = { 0 };
	struct tm_expr *e = tm_parse(full, &err);
	if (e == NULL) {
		set_preview(s, "", "preview");
		return;
	}
	const struct tm_node *n = e->root;
	char buf[128] = "";
	struct tm_ctx *c = &s->a->ctx;
	if (n->kind == TM_EQ && n->args[0]->kind == TM_CALL) {
		snprintf(buf, sizeof buf, "defines %s", n->args[0]->name);
	} else {
		const struct tm_node *value = n;
		if (n->kind == TM_EQ && n->args[0]->kind == TM_VAR)
			value = n->args[1];
		unsigned saved_base = c->show_base;
		c->show_base = 0;
		c->show_format = TM_FMT_AUTO;
		tm_num v = tm_eval_node(value, c, NULL, 0, &err);
		if (err.code == TM_OK) {
			char num[96];
			bool rel = value->kind >= TM_EQ && value->kind <= TM_GE;
			if (rel)
				snprintf(num, sizeof num, "%s", v != 0 ? "true" : "false");
			else
				format_display(v, c->show_base ? c->show_base : 10,
					c->show_format, num, sizeof num);
			snprintf(buf, sizeof buf, "= %s", num);
		}
		c->show_base = saved_base;
	}
	tm_expr_free(e);
	set_preview(s, buf, "preview");
}

static void on_changed(atom_widget *w, void *data)
{
	(void)w;
	struct scientific *s = data;
	update_preview(s);
}

static void refresh_list(struct scientific *s)
{
	struct history *h = &s->a->history;
	s->selecting = true;
	atom_list_count_set(s->list, h->count);
	if (h->count > 0)
		atom_list_selected_set(s->list, h->count - 1);
	s->selecting = false;
	s->recall = h->count;
}

static void evaluate(struct scientific *s)
{
	const char *text = atom_entry_text_get(s->entry);
	if (text[0] == '\0')
		return;
	char closed[1024], full[1100];
	autoclose(text, closed, sizeof closed);
	with_ans(closed, full, sizeof full);
	struct tm_result r;
	if (!tm_run(&s->a->ctx, full, &r)) {
		char msg[160];
		snprintf(msg, sizeof msg, "%s", r.err.msg);
		set_preview(s, msg, "error");
		return;
	}
	char shown[128], plain[128];
	switch (r.action) {
	case TM_ACT_DEFINE:
		snprintf(shown, sizeof shown, "%s is defined", r.name);
		snprintf(plain, sizeof plain, "%s", "");
		break;
	case TM_ACT_BOOL:
		snprintf(shown, sizeof shown, "%s", r.value != 0 ? "true" : "false");
		snprintf(plain, sizeof plain, "%s", shown);
		break;
	case TM_ACT_ASSIGN: {
		char num[80];
		format_display(r.value, 10, TM_FMT_AUTO, num, sizeof num);
		snprintf(shown, sizeof shown, "%s = %s", r.name, num);
		format_plain(r.value, 10, TM_FMT_AUTO, plain, sizeof plain);
		break;
	}
	default:
		format_display(r.value, r.base, r.format, shown, sizeof shown);
		format_plain(r.value, r.base, r.format, plain, sizeof plain);
		break;
	}
	history_add(&s->a->history, full, shown, r.value, false);
	snprintf(s->copy, sizeof s->copy, "%s", plain);
	atom_entry_text_set(s->entry, "");
	char answer[192];
	snprintf(answer, sizeof answer, "= %s", shown);
	set_preview(s, r.action == TM_ACT_VALUE ? answer : shown, "answer");
	refresh_list(s);
}

static void build_row(atom_widget *row, void *data)
{
	(void)data;
	atom_widget *expr = atom_label_add(row, "");
	atom_style(expr, "muted");
	atom_expand(expr, 1, 0);
	atom_widget *result = atom_label_add(row, "");
	atom_align(result, ATOM_END, ATOM_CENTER);
	atom_data_set(expr, result);
	atom_data_set(row, expr);
}

static void fill_row(atom_widget *row, size_t index, void *data)
{
	struct scientific *s = data;
	struct history *h = &s->a->history;
	atom_widget *expr = atom_data_get(row);
	if (expr == NULL || index >= h->count)
		return;
	atom_label_text_set(expr, h->items[index].expr);
	char buf[160];
	snprintf(buf, sizeof buf, "= %s", h->items[index].result);
	atom_label_text_set(atom_data_get(expr), buf);
}

void scientific_set_text(struct scientific *s, const char *text)
{
	atom_entry_text_set(s->entry, text);
	atom_focus(s->entry);
}

static void on_select(atom_widget *w, void *data)
{
	struct scientific *s = data;
	if (s->selecting)
		return;
	size_t i = atom_list_selected_get(w);
	if (i < s->a->history.count)
		scientific_set_text(s, s->a->history.items[i].expr);
}

void scientific_insert(struct scientific *s, const char *text)
{
	atom_entry_insert(s->entry, text);
	atom_focus(s->entry);
}

static void on_key(atom_widget *w, void *data)
{
	struct scientific *s = data;
	const struct key *k = atom_data_get(w);
	if (k->act != ACT_NONE)
		app_run(s->a, k->act);
	else
		scientific_insert(s, k->insert);
	atom_focus(s->entry);
}

static void on_activated(atom_widget *w, void *data)
{
	(void)w;
	evaluate(data);
}

static void recall(struct scientific *s, bool older)
{
	struct history *h = &s->a->history;
	if (h->count == 0)
		return;
	if (older) {
		if (s->recall > 0)
			s->recall--;
	} else if (s->recall < h->count) {
		s->recall++;
	}
	if (s->recall < h->count) {
		atom_entry_text_set(s->entry, h->items[s->recall].expr);
	} else {
		atom_entry_text_set(s->entry, "");
	}
}

bool scientific_action(struct scientific *s, enum action act)
{
	switch (act) {
	case ACT_EVALUATE:
		evaluate(s);
		return true;
	case ACT_CANCEL:
	case ACT_CLEAR_ENTRY:
		atom_entry_text_set(s->entry, "");
		set_preview(s, "", "preview");
		atom_focus(s->entry);
		return true;
	case ACT_CLEAR_HISTORY:
		history_clear(&s->a->history);
		refresh_list(s);
		app_status(s->a, "%s", "History cleared");
		return true;
	case ACT_HISTORY_PREV:
	case ACT_HISTORY_NEXT:
		recall(s, act == ACT_HISTORY_PREV);
		return true;
	case ACT_SAVE: {
		const char *home = getenv("HOME");
		if (home == NULL)
			return false;
		char path[512];
		snprintf(path, sizeof path, "%s/tam-math-history.txt", home);
		FILE *f = fopen(path, "w");
		if (f == NULL) {
			app_status(s->a, "Cannot write %s", path);
			return true;
		}
		struct history *h = &s->a->history;
		for (size_t i = 0; i < h->count; i++)
			fprintf(f, "%s = %s\n", h->items[i].expr, h->items[i].result);
		if (fclose(f) == 0)
			app_status(s->a, "Saved the history to %s", path);
		else
			app_status(s->a, "Cannot write %s", path);
		return true;
	}
	default:
		return false;
	}
}

void scientific_focus(struct scientific *s)
{
	atom_focus(s->entry);
}

const char *scientific_copy_text(struct scientific *s)
{
	return s->copy[0] != '\0' ? s->copy : atom_entry_text_get(s->entry);
}

void scientific_angle_changed(struct scientific *s)
{
	if (s != NULL)
		update_preview(s);
}

atom_widget *scientific_entry(struct scientific *s)
{
	return s->entry;
}

static atom_widget *key_button(struct scientific *s, atom_widget *row,
	const struct key *k, const char *style)
{
	atom_widget *b = atom_button_add(row, k->label);
	atom_style(b, style);
	atom_expand(b, 1, 1);
	atom_data_set(b, (void *)k);
	atom_on(b, ATOM_CLICKED, on_key, s);
	if (k->tip != NULL)
		atom_tooltip_set(b, k->tip);
	return b;
}

struct scientific *scientific_build(struct app *a, atom_widget *parent)
{
	struct scientific *s = calloc(1, sizeof *s);
	if (s == NULL)
		return NULL;
	s->a = a;
	s->list = atom_list_add(parent, 28, build_row, fill_row, s);
	atom_expand(s->list, 1, 1);
	atom_min_size(s->list, 0, 120);
	atom_on(s->list, ATOM_SELECTED, on_select, s);
	s->entry = atom_entry_add(parent);
	atom_entry_placeholder_set(s->entry,
		"Type a calculation: 2sin(30°) + √2, a = 3, f(x) = x^2");
	atom_on(s->entry, ATOM_CHANGED, on_changed, s);
	atom_on(s->entry, ATOM_ACTIVATED, on_activated, s);
	s->preview = atom_label_add(parent, "");
	atom_style(s->preview, "preview");
	atom_align(s->preview, ATOM_END, ATOM_CENTER);

	atom_widget *keys = atom_box_add(parent, ATOM_HORIZONTAL);
	atom_widget *fns = atom_box_add(keys, ATOM_VERTICAL);
	atom_expand(fns, 3, 0);
	for (size_t r = 0; r < sizeof rows / sizeof rows[0]; r++) {
		atom_widget *row = atom_box_add(fns, ATOM_HORIZONTAL);
		atom_widget *g = atom_label_add(row, rows[r].group);
		atom_style(g, "group");
		atom_min_size(g, 72, 0);
		for (int i = 0; i < ROW_KEYS; i++)
			key_button(s, row, &rows[r].keys[i], "fn");
	}
	atom_widget *num = atom_box_add(keys, ATOM_VERTICAL);
	atom_expand(num, 2, 0);
	for (int r = 0; r < 5; r++) {
		atom_widget *row = atom_box_add(num, ATOM_HORIZONTAL);
		atom_expand(row, 1, 1);
		for (int c = 0; c < 4; c++) {
			const struct key *k = &pad[r][c];
			const char *style = k->act == ACT_EVALUATE ? "eq" : "pad";
			key_button(s, row, k, style);
		}
	}
	refresh_list(s);
	return s;
}

void scientific_free(struct scientific *s)
{
	free(s);
}
