/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The paper tape of scientific mode. Each line is "expression TAB
 * result" in $XDG_STATE_HOME/tam-math/history (~/.local/state when the
 * variable is unset). New lines are appended as they happen; the file
 * is rewritten to its last HISTORY_MAX lines at start. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "calc.h"

static void item_free(struct history_item *it)
{
	free(it->expr);
	free(it->result);
	memset(it, 0, sizeof *it);
}

static void push(struct history *h, const char *expr, const char *result,
	tm_num value, bool error)
{
	if (h->count == HISTORY_MAX) {
		item_free(&h->items[0]);
		memmove(h->items, h->items + 1, (HISTORY_MAX - 1) * sizeof h->items[0]);
		h->count--;
	}
	struct history_item *it = &h->items[h->count];
	it->expr = strdup(expr);
	it->result = strdup(result);
	it->value = value;
	it->error = error;
	if (it->expr == NULL || it->result == NULL) {
		item_free(it);
		return;
	}
	h->count++;
}

static int make_dirs(const char *path)
{
	char buf[512];
	snprintf(buf, sizeof buf, "%s", path);
	for (char *p = buf + 1; *p != '\0'; p++) {
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(buf, 0700) != 0 && errno != EEXIST)
			return -1;
		*p = '/';
	}
	return 0;
}

static void rewrite(struct history *h)
{
	char tmp[600];
	snprintf(tmp, sizeof tmp, "%s.new", h->path);
	FILE *f = fopen(tmp, "w");
	if (f == NULL)
		return;
	for (size_t i = 0; i < h->count; i++)
		if (!h->items[i].error)
			fprintf(f, "%s\t%s\n", h->items[i].expr, h->items[i].result);
	if (fclose(f) == 0)
		rename(tmp, h->path);
	else
		remove(tmp);
}

void history_init(struct history *h, bool persist)
{
	memset(h, 0, sizeof *h);
	h->persist = persist;
	if (!persist)
		return;
	const char *state = getenv("XDG_STATE_HOME");
	const char *home = getenv("HOME");
	if (state != NULL && state[0] == '/')
		snprintf(h->path, sizeof h->path, "%s/tam-math/history", state);
	else if (home != NULL)
		snprintf(h->path, sizeof h->path, "%s/.local/state/tam-math/history", home);
	else
		h->persist = false;
	if (!h->persist)
		return;
	FILE *f = fopen(h->path, "r");
	if (f == NULL)
		return;
	char line[1024];
	size_t lines = 0;
	while (fgets(line, sizeof line, f) != NULL) {
		line[strcspn(line, "\n")] = '\0';
		char *tab = strchr(line, '\t');
		if (tab == NULL)
			continue;
		*tab = '\0';
		push(h, line, tab + 1, 0, false);
		lines++;
	}
	fclose(f);
	if (lines > HISTORY_MAX)
		rewrite(h);
}

void history_free(struct history *h)
{
	for (size_t i = 0; i < h->count; i++)
		item_free(&h->items[i]);
	h->count = 0;
}

void history_add(struct history *h, const char *expr, const char *result,
	tm_num value, bool error)
{
	push(h, expr, result, value, error);
	if (!h->persist || error || strchr(expr, '\n') != NULL)
		return;
	if (make_dirs(h->path) != 0)
		return;
	FILE *f = fopen(h->path, "a");
	if (f == NULL)
		return;
	fprintf(f, "%s\t%s\n", expr, result);
	fclose(f);
}

void history_clear(struct history *h)
{
	history_free(h);
	if (h->persist)
		remove(h->path);
}

int history_save_file(const struct history *h, const char *path)
{
	if (h == NULL || path == NULL)
		return -1;
	FILE *f = fopen(path, "w");
	if (f == NULL)
		return -1;
	for (size_t i = 0; i < h->count; i++)
		fprintf(f, "%s = %s\n", h->items[i].expr, h->items[i].result);
	if (fclose(f) != 0)
		return -1;
	return 0;
}
