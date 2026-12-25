/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared by the window code (arch/overview.md). */
#ifndef TM_UI_H
#define TM_UI_H
#include <stdbool.h>
#include <stddef.h>

#include <atom/atom.h>

#include "tmath.h"

enum mode { MODE_SIMPLE, MODE_SCIENTIFIC, MODE_GRAPH, MODE_COUNT };

/* Every action has a lowercase hyphenated name (keys/keybindings.md),
 * which the command palette (Ctrl+E) lists. */
enum action {
	ACT_NONE,
	ACT_QUIT, ACT_GUIDANCE, ACT_EXECUTE, ACT_FIND,
	ACT_MODE_SIMPLE, ACT_MODE_SCIENTIFIC, ACT_MODE_GRAPH,
	ACT_EVALUATE, ACT_CANCEL, ACT_CLEAR_ENTRY, ACT_CLEAR_HISTORY,
	ACT_COPY, ACT_SAVE, ACT_ANGLE,
	ACT_HISTORY_PREV, ACT_HISTORY_NEXT,
	ACT_MEMORY_ADD, ACT_MEMORY_SUBTRACT, ACT_MEMORY_RECALL, ACT_MEMORY_CLEAR,
	ACT_ZOOM_IN, ACT_ZOOM_OUT, ACT_VIEW_RESET, ACT_VIEW_FIT,
	ACT_VIEW_AUTO, ACT_VIEW_1D, ACT_VIEW_2D, ACT_VIEW_3D,
	ACT_NEW_FORMULA,
	ACT_COUNT
};

struct action_info {
	enum action act;
	const char *name;    /* "view-reset" */
	const char *keys;    /* "Ctrl+0", or "" */
	const char *summary;
};

const struct action_info *keys_actions(size_t *count);
const struct action_info *keys_action_info(enum action act);
/* The action bound to a key for the whole window, or ACT_NONE. */
enum action keys_lookup(uint32_t code, unsigned mods);
/* The text a keypad key types, whatever the Num Lock state, or NULL.
 * Keypad Enter and = are ACT_EVALUATE, not text. */
const char *keys_keypad_text(uint32_t code);
/* The text an ordinary key types in a calculator line, replacing * and
 * / by × and ÷, or NULL to leave the key to the entry. */
const char *keys_typed_text(const char *keysym, unsigned mods);

/* History of the scientific mode: expression and result per line,
 * kept in $XDG_STATE_HOME/tam-math/history. */
#define HISTORY_MAX 500
struct history_item {
	char *expr;
	char *result;   /* as shown, or the error message */
	tm_num value;
	bool error;
};
struct history {
	struct history_item items[HISTORY_MAX];
	size_t count;
	char path[512];
	bool persist;
};
void history_init(struct history *h, bool persist);
void history_free(struct history *h);
void history_add(struct history *h, const char *expr, const char *result,
	tm_num value, bool error);
void history_clear(struct history *h);

struct app;

/* Each mode builds its page into parent and handles its own keys. */
struct simple;
struct simple *simple_build(struct app *a, atom_widget *parent);
void simple_free(struct simple *s);
void simple_insert(struct simple *s, const char *text);
bool simple_action(struct simple *s, enum action act);
void simple_focus(struct simple *s);
const char *simple_copy_text(struct simple *s);

struct scientific;
struct scientific *scientific_build(struct app *a, atom_widget *parent);
void scientific_free(struct scientific *s);
void scientific_insert(struct scientific *s, const char *text);
bool scientific_action(struct scientific *s, enum action act);
void scientific_focus(struct scientific *s);
const char *scientific_copy_text(struct scientific *s);
void scientific_angle_changed(struct scientific *s);
atom_widget *scientific_entry(struct scientific *s);
void scientific_set_text(struct scientific *s, const char *text);

struct graph;
struct graph *graph_build(struct app *a, atom_widget *parent);
void graph_free(struct graph *g);
void graph_insert(struct graph *g, const char *text);
bool graph_action(struct graph *g, enum action act);
void graph_focus(struct graph *g);
const char *graph_copy_text(struct graph *g);
void graph_angle_changed(struct graph *g);
atom_widget *graph_focused_entry(struct graph *g);
/* For tests: set formula i (adding rows as needed) and redraw. */
void graph_formula_set(struct graph *g, size_t i, const char *text);
/* For tests: drive the canvas as the pointer would. */
atom_widget *graph_canvas(struct graph *g);
struct view3d;
const struct view3d *graph_view3d(struct graph *g);
int graph_view_kind(struct graph *g);

/* The command palette (Ctrl+E) and history search (Ctrl+F). */
struct palette;
struct palette *palette_build(struct app *a, atom_widget *parent);
void palette_free(struct palette *p);
void palette_open(struct palette *p, bool history_only);
void palette_move(struct palette *p, int delta);

struct app {
	atom_widget *win;
	struct tm_ctx ctx;
	struct history history;
	enum mode mode;
	atom_widget *tabs[MODE_COUNT];
	atom_widget *pages[MODE_COUNT];
	atom_widget *angle_button;
	atom_widget *memory_label;
	atom_widget *status;
	atom_widget *close_button; /* the header's X */
	atom_widget *guidance, *palette_page;
	struct simple *simple;
	struct scientific *scientific;
	struct graph *graph;
	struct palette *palette;
	bool overlay;          /* guidance or palette is showing */
	bool palette_shown;
	char version[32];
};

int app_build(struct app *a, atom_widget *win, enum mode mode, bool persist);
void app_free(struct app *a);
void app_set_mode(struct app *a, enum mode mode);
void app_run(struct app *a, enum action act);
void app_status(struct app *a, const char *fmt, ...)
	__attribute__((format(printf, 2, 3)));
void app_overlay_close(struct app *a);
/* Insert text where the current mode takes input. */
void app_insert(struct app *a, const char *text);
void app_memory_changed(struct app *a);
/* The key filter, exposed for tests. */
bool app_key(atom_widget *win, uint32_t code, unsigned mods,
	const char *keysym, bool pressed, void *data);

/* Format a result for display (digit groups) or for copying (plain). */
void format_display(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size);
void format_plain(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size);
/* Close unclosed brackets, as desk calculators do: "sin(30" works. */
void autoclose(const char *in, char *out, size_t size);

#endif
