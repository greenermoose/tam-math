/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The command palette (Ctrl+E): every action, function and constant by
 * name, filtered as you type. Ctrl+F opens it on the history instead.
 * Up and Down choose, Enter or a click runs, Escape closes. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/ui.h"

enum item_kind { ITEM_ACTION, ITEM_FUNCTION, ITEM_CONSTANT, ITEM_HISTORY };

struct item {
	enum item_kind kind;
	enum action act;
	char insert[48];
	char label[200];
	size_t history;
};

#define MAX_ITEMS (HISTORY_MAX + 160)

struct palette {
	struct app *a;
	atom_widget *title, *search, *list;
	struct item items[MAX_ITEMS];
	size_t nitems;
	size_t shown[MAX_ITEMS];
	size_t nshown;
	bool history_only;
	bool selecting;
};

static const struct { const char *name, *what; } constants[] = {
	{ "π", "pi, 3.14159…" }, { "e", "Euler's number, 2.71828…" },
	{ "φ", "golden ratio, 1.61803…" }, { "τ", "tau, 2π" },
	{ "ans", "the last answer" },
	{ "299792458", "speed of light in m/s" },
	{ "9.80665", "standard gravity in m/s²" },
	{ "6.02214076e23", "Avogadro constant in 1/mol" },
	{ "1.380649e-23", "Boltzmann constant in J/K" },
	{ "6.62607015e-34", "Planck constant in J s" },
	{ "1.602176634e-19", "elementary charge in C" },
	{ "6.6743e-11", "gravitational constant in m³/(kg s²)" },
	{ "8.314462618", "molar gas constant in J/(mol K)" },
};

static bool contains(const char *hay, const char *needle)
{
	if (needle[0] == '\0')
		return true;
	size_t n = strlen(needle);
	for (const char *p = hay; *p != '\0'; p++) {
		size_t i = 0;
		while (i < n && p[i] != '\0' &&
		       tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
			i++;
		if (i == n)
			return true;
	}
	return false;
}

static void filter(struct palette *p)
{
	const char *q = atom_entry_text_get(p->search);
	p->nshown = 0;
	for (size_t i = 0; i < p->nitems; i++)
		if (contains(p->items[i].label, q))
			p->shown[p->nshown++] = i;
	p->selecting = true;
	atom_list_count_set(p->list, p->nshown);
	if (p->nshown > 0)
		atom_list_selected_set(p->list, p->history_only ? p->nshown - 1 : 0);
	p->selecting = false;
}

static void add(struct palette *p, enum item_kind kind, enum action act,
	const char *insert, const char *label)
{
	if (p->nitems == MAX_ITEMS)
		return;
	struct item *it = &p->items[p->nitems++];
	memset(it, 0, sizeof *it);
	it->kind = kind;
	it->act = act;
	snprintf(it->insert, sizeof it->insert, "%s", insert != NULL ? insert : "");
	snprintf(it->label, sizeof it->label, "%s", label);
}

static void collect(struct palette *p)
{
	p->nitems = 0;
	char label[200];
	if (p->history_only) {
		struct history *h = &p->a->history;
		for (size_t i = 0; i < h->count; i++) {
			snprintf(label, sizeof label, "%s = %s", h->items[i].expr,
				h->items[i].result);
			add(p, ITEM_HISTORY, ACT_NONE, NULL, label);
			p->items[p->nitems - 1].history = i;
		}
		return;
	}
	size_t n;
	const struct action_info *acts = keys_actions(&n);
	for (size_t i = 0; i < n; i++) {
		if (acts[i].act == ACT_EXECUTE)
			continue;
		if (acts[i].keys[0] != '\0')
			snprintf(label, sizeof label, "%s  (%s) — %s", acts[i].name,
				acts[i].keys, acts[i].summary);
		else
			snprintf(label, sizeof label, "%s — %s", acts[i].name, acts[i].summary);
		add(p, ITEM_ACTION, acts[i].act, NULL, label);
	}
	const struct tm_builtin_info *fns;
	n = tm_builtins(&fns);
	for (size_t i = 0; i < n; i++) {
		char insert[48];
		snprintf(insert, sizeof insert, "%s(%s", fns[i].name,
			strcmp(fns[i].name, "rand") == 0 ? ")" : "");
		snprintf(label, sizeof label, "%s — %s", fns[i].signature, fns[i].summary);
		add(p, ITEM_FUNCTION, ACT_NONE, insert, label);
	}
	for (size_t i = 0; i < sizeof constants / sizeof constants[0]; i++) {
		snprintf(label, sizeof label, "%s — %s", constants[i].name,
			constants[i].what);
		add(p, ITEM_CONSTANT, ACT_NONE, constants[i].name, label);
	}
}

static void run(struct palette *p, size_t shown)
{
	if (shown >= p->nshown)
		return;
	struct item it = p->items[p->shown[shown]];
	struct app *a = p->a;
	app_overlay_close(a);
	switch (it.kind) {
	case ITEM_ACTION:
		app_run(a, it.act);
		break;
	case ITEM_FUNCTION:
	case ITEM_CONSTANT:
		app_insert(a, it.insert);
		break;
	case ITEM_HISTORY:
		if (it.history < a->history.count) {
			app_set_mode(a, MODE_SCIENTIFIC);
			scientific_set_text(a->scientific, a->history.items[it.history].expr);
		}
		break;
	}
}

static void on_changed(atom_widget *w, void *data)
{
	(void)w;
	filter(data);
}

static void on_activated(atom_widget *w, void *data)
{
	(void)w;
	struct palette *p = data;
	size_t sel = atom_list_selected_get(p->list);
	run(p, sel == ATOM_LIST_NONE ? 0 : sel);
}

static void on_select(atom_widget *w, void *data)
{
	struct palette *p = data;
	if (p->selecting)
		return;
	run(p, atom_list_selected_get(w));
}

static void build_row(atom_widget *row, void *data)
{
	(void)data;
	atom_widget *l = atom_label_add(row, "");
	atom_expand(l, 1, 0);
	atom_data_set(row, l);
}

static void fill_row(atom_widget *row, size_t index, void *data)
{
	struct palette *p = data;
	atom_widget *l = atom_data_get(row);
	if (l != NULL && index < p->nshown)
		atom_label_text_set(l, p->items[p->shown[index]].label);
}

void palette_move(struct palette *p, int delta)
{
	if (p->nshown == 0)
		return;
	size_t sel = atom_list_selected_get(p->list);
	size_t next;
	if (sel == ATOM_LIST_NONE)
		next = 0;
	else if (delta < 0)
		next = sel > 0 ? sel - 1 : 0;
	else
		next = sel + 1 < p->nshown ? sel + 1 : sel;
	p->selecting = true;
	atom_list_selected_set(p->list, next);
	p->selecting = false;
}

void palette_open(struct palette *p, bool history_only)
{
	p->history_only = history_only;
	atom_label_text_set(p->title, history_only ? "Find an earlier calculation" :
		"Run an action, or insert a function or constant");
	collect(p);
	atom_entry_text_set(p->search, "");
	filter(p);
	atom_focus(p->search);
}

struct palette *palette_build(struct app *a, atom_widget *parent)
{
	struct palette *p = calloc(1, sizeof *p);
	if (p == NULL)
		return NULL;
	p->a = a;
	p->title = atom_label_add(parent, "");
	atom_style(p->title, "title");
	p->search = atom_entry_add(parent);
	atom_style(p->search, "search");
	atom_entry_placeholder_set(p->search,
		"Type to filter; Up and Down choose, Enter runs, Escape closes");
	atom_on(p->search, ATOM_CHANGED, on_changed, p);
	atom_on(p->search, ATOM_ACTIVATED, on_activated, p);
	p->list = atom_list_add(parent, 28, build_row, fill_row, p);
	atom_expand(p->list, 1, 1);
	atom_on(p->list, ATOM_SELECTED, on_select, p);
	return p;
}

void palette_free(struct palette *p)
{
	free(p);
}
