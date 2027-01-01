/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Simple mode: one line, one answer, twenty keys. No menus, no
 * history panel, no settings (ideas/synthesis.md). The line keeps the
 * whole expression, so 2 + 3 × 4 is 14. After =, an operator carries
 * on from the answer and a digit starts afresh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/ui.h"

struct simple {
	struct app *a;
	atom_widget *entry, *result;
	bool just_evaluated;
	bool setting;
	char copy[96];
};

struct key {
	const char *label, *insert;
	enum action act;
	const char *style;
	int special; /* 1 backspace, 2 sign */
};

static const struct key keys[5][4] = {
	{ { "C", NULL, ACT_CANCEL, "op", 0 }, { "⌫", NULL, ACT_NONE, "op", 1 },
	  { "%", "%", ACT_NONE, "op", 0 }, { "÷", "÷", ACT_NONE, "op", 0 } },
	{ { "7", "7", ACT_NONE, "key", 0 }, { "8", "8", ACT_NONE, "key", 0 },
	  { "9", "9", ACT_NONE, "key", 0 }, { "×", "×", ACT_NONE, "op", 0 } },
	{ { "4", "4", ACT_NONE, "key", 0 }, { "5", "5", ACT_NONE, "key", 0 },
	  { "6", "6", ACT_NONE, "key", 0 }, { "−", "-", ACT_NONE, "op", 0 } },
	{ { "1", "1", ACT_NONE, "key", 0 }, { "2", "2", ACT_NONE, "key", 0 },
	  { "3", "3", ACT_NONE, "key", 0 }, { "+", "+", ACT_NONE, "op", 0 } },
	{ { "±", NULL, ACT_NONE, "key", 2 }, { "0", "0", ACT_NONE, "key", 0 },
	  { ".", ".", ACT_NONE, "key", 0 }, { "=", NULL, ACT_EVALUATE, "eq", 0 } },
};

static void set_entry(struct simple *s, const char *text)
{
	s->setting = true;
	atom_entry_text_set(s->entry, text);
	s->setting = false;
}

static void show(struct simple *s, const char *text, const char *style)
{
	atom_label_text_set(s->result, text);
	atom_style(s->result, style);
}

static void preview(struct simple *s)
{
	const char *text = atom_entry_text_get(s->entry);
	if (text[0] == '\0') {
		show(s, "0", "result");
		return;
	}
	char num[96];
	calc_simple_preview(&s->a->ctx, text, true, false, num, sizeof num);
	show(s, num, "preview");
}

static void on_changed(atom_widget *w, void *data)
{
	(void)w;
	struct simple *s = data;
	if (s->setting)
		return;
	s->just_evaluated = false;
	s->copy[0] = '\0';
	preview(s);
}

static void evaluate(struct simple *s)
{
	const char *text = atom_entry_text_get(s->entry);
	if (text[0] == '\0')
		return;
	char shown[96], plain[96], err_msg[128];
	if (!calc_simple_eval(&s->a->ctx, &s->a->history, text, true, false,
	    shown, sizeof shown, plain, sizeof plain, err_msg, sizeof err_msg)) {
		show(s, err_msg, "error");
		return;
	}
	show(s, shown, "result");
	set_entry(s, plain);
	snprintf(s->copy, sizeof s->copy, "%s", plain);
	s->just_evaluated = true;
}

static void clear(struct simple *s)
{
	set_entry(s, "");
	s->copy[0] = '\0';
	s->just_evaluated = false;
	show(s, "0", "result");
}

static void backspace(struct simple *s)
{
	char buf[512];
	snprintf(buf, sizeof buf, "%s", atom_entry_text_get(s->entry));
	if (buf[0] == '\0')
		return;
	calc_backspace(buf);
	atom_entry_text_set(s->entry, buf);
}

static void toggle_sign(struct simple *s)
{
	char buf[512];
	snprintf(buf, sizeof buf, "%s", atom_entry_text_get(s->entry));
	if (calc_toggle_sign(buf, sizeof buf))
		atom_entry_text_set(s->entry, buf);
}

void simple_insert(struct simple *s, const char *text)
{
	if (s->just_evaluated) {
		char c = text[0];
		bool fresh = (c >= '0' && c <= '9') || c == '.' || c == '(';
		if (fresh)
			set_entry(s, "");
		s->just_evaluated = false;
	}
	atom_entry_insert(s->entry, text);
	atom_focus(s->entry);
}

static void on_key(atom_widget *w, void *data)
{
	struct simple *s = data;
	const struct key *k = atom_data_get(w);
	if (k->special == 1)
		backspace(s);
	else if (k->special == 2)
		toggle_sign(s);
	else if (k->act != ACT_NONE)
		simple_action(s, k->act);
	else
		simple_insert(s, k->insert);
	atom_focus(s->entry);
}

static void on_activated(atom_widget *w, void *data)
{
	(void)w;
	evaluate(data);
}

bool simple_action(struct simple *s, enum action act)
{
	switch (act) {
	case ACT_EVALUATE:
		evaluate(s);
		return true;
	case ACT_CANCEL:
	case ACT_CLEAR_ENTRY:
	case ACT_CLEAR_HISTORY:
		clear(s);
		return true;
	default:
		return false;
	}
}

void simple_focus(struct simple *s)
{
	atom_focus(s->entry);
}

const char *simple_copy_text(struct simple *s)
{
	return s->copy[0] != '\0' ? s->copy : atom_label_text_get(s->result);
}

struct simple *simple_build(struct app *a, atom_widget *parent)
{
	struct simple *s = calloc(1, sizeof *s);
	if (s == NULL)
		return NULL;
	s->a = a;
	s->entry = atom_entry_add(parent);
	atom_style(s->entry, "display");
	atom_entry_placeholder_set(s->entry, "Type a calculation");
	s->result = atom_label_add(parent, "0");
	atom_style(s->result, "result");
	atom_align(s->result, ATOM_END, ATOM_CENTER);
	atom_on(s->entry, ATOM_CHANGED, on_changed, s);
	atom_on(s->entry, ATOM_ACTIVATED, on_activated, s);
	atom_widget *grid = atom_box_add(parent, ATOM_VERTICAL);
	atom_expand(grid, 1, 1);
	for (int r = 0; r < 5; r++) {
		atom_widget *row = atom_box_add(grid, ATOM_HORIZONTAL);
		atom_expand(row, 1, 1);
		for (int c = 0; c < 4; c++) {
			const struct key *k = &keys[r][c];
			atom_widget *b = atom_button_add(row, k->label);
			atom_style(b, k->style);
			atom_expand(b, 1, 1);
			atom_data_set(b, (void *)k);
			atom_on(b, ATOM_CLICKED, on_key, s);
		}
	}
	return s;
}

void simple_free(struct simple *s)
{
	free(s);
}
