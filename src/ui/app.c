/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The window: a header with the version and a close X, mode tabs, the angle unit, the page of each mode, the
 * keys guide (Ctrl+G), the palette (Ctrl+E) and a status line. All
 * keys pass through app_key first, so keypad keys type digits whatever
 * the Num Lock state and the standard Ctrl keys keep one meaning. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ui/ui.h"

/* Styles the built-in theme lacks: large display text, calculator
 * keys and mode tabs. They are added to the theme in use, so a user
 * theme still sets every colour. */
static const char extra_theme[] =
	"[style]\n"
	"entry.display.font = 26\n"
	"entry.display.padding = 10\n"
	"label.result.font = 30\n"
	"label.result.fg = fg\n"
	"label.preview.font = 17\n"
	"label.preview.fg = muted\n"
	"label.answer.font = 17\n"
	"label.answer.fg = primary\n"
	"label.error.font = 14\n"
	"label.error.fg = danger\n"
	"label.group.font = font-small\n"
	"label.group.fg = muted\n"
	"label.status.font = font-small\n"
	"label.status.fg = muted\n"
	"button.key.font = 20\n"
	"button.key.pad-y = 8\n"
	"button.op.font = 20\n"
	"button.op.pad-y = 8\n"
	"button.op.bg = card\n"
	"button.op:hover.bg = raised\n"
	"button.eq.font = 20\n"
	"button.eq.pad-y = 8\n"
	"button.eq.bg = accent-bg\n"
	"button.eq.fg = accent\n"
	"button.eq.border = #5c4f26\n"
	"button.eq:hover.bg = #4d4321\n"
	"button.fn.font = font-small\n"
	"button.fn.pad-x = 4\n"
	"button.fn.pad-y = 4\n"
	"button.pad.font = 16\n"
	"button.pad.pad-y = 5\n"
	"button.tab.bg = bg\n"
	"button.tab.border = bg\n"
	"button.tab.fg = muted\n"
	"button.tab:hover.bg = surface\n"
	"button.tabon.bg = accent-bg\n"
	"button.tabon.fg = accent\n"
	"button.tabon.border = #5c4f26\n"
	"button.tool.font = font-small\n"
	"button.tool.pad-x = 8\n"
	"button.tool.pad-y = 3\n";

static struct atom_theme theme;

static void extend_theme(void)
{
	const struct atom_theme *now = atom_theme_get();
	if (now != NULL)
		theme = *now;
	else
		atom_theme_defaults(&theme);
	if (atom_theme_load_string(&theme, extra_theme) == 0)
		atom_theme_set(&theme);
}

/* Formatting shared by the modes. */

void format_display(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size)
{
	tm_format_num(v, 15, base, fmt, true, out, size);
}

void format_plain(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size)
{
	tm_format_num(v, 15, base, fmt, false, out, size);
}

void autoclose(const char *in, char *out, size_t size)
{
	int open = 0;
	for (const char *p = in; *p != '\0'; p++) {
		if (*p == '(')
			open++;
		else if (*p == ')' && open > 0)
			open--;
	}
	snprintf(out, size, "%s", in);
	size_t n = strlen(out);
	while (open-- > 0 && n + 1 < size)
		out[n++] = ')';
	out[n] = '\0';
}

void app_status(struct app *a, const char *fmt, ...)
{
	char buf[256];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof buf, fmt, ap);
	va_end(ap);
	if (a->status != NULL)
		atom_label_text_set(a->status, buf);
}

static const char *angle_name(enum tm_angle a)
{
	return a == TM_DEG ? "DEG" : a == TM_GRAD ? "GRAD" : "RAD";
}

void app_memory_changed(struct app *a)
{
	char buf[96] = "";
	if (a->ctx.memory != 0) {
		char num[80];
		format_display(a->ctx.memory, 10, TM_FMT_AUTO, num, sizeof num);
		snprintf(buf, sizeof buf, "M = %s", num);
	}
	atom_label_text_set(a->memory_label, buf);
	atom_visible_set(a->memory_label, buf[0] != '\0');
}

static void show_page(struct app *a)
{
	for (int i = 0; i < MODE_COUNT; i++) {
		atom_visible_set(a->pages[i], !a->overlay && (int)a->mode == i);
		atom_style(a->tabs[i], (int)a->mode == i ? "tabon" : "tab");
	}
}

static void focus_mode(struct app *a)
{
	switch (a->mode) {
	case MODE_SIMPLE: simple_focus(a->simple); break;
	case MODE_SCIENTIFIC: scientific_focus(a->scientific); break;
	default: graph_focus(a->graph); break;
	}
}

void app_overlay_close(struct app *a)
{
	if (!a->overlay)
		return;
	a->overlay = false;
	a->palette_shown = false;
	atom_visible_set(a->guidance, false);
	atom_visible_set(a->palette_page, false);
	show_page(a);
	focus_mode(a);
}

void app_set_mode(struct app *a, enum mode mode)
{
	if (mode >= MODE_COUNT)
		return;
	a->overlay = false;
	a->palette_shown = false;
	atom_visible_set(a->guidance, false);
	atom_visible_set(a->palette_page, false);
	a->mode = mode;
	show_page(a);
	focus_mode(a);
	static const char *const names[] = { "Simple", "Scientific", "Graph" };
	char title[64];
	snprintf(title, sizeof title, "tam-math: %s", names[mode]);
	atom_win_title_set(a->win, title);
}

void app_insert(struct app *a, const char *text)
{
	if (a->overlay)
		app_overlay_close(a);
	switch (a->mode) {
	case MODE_SIMPLE: simple_insert(a->simple, text); break;
	case MODE_SCIENTIFIC: scientific_insert(a->scientific, text); break;
	default: graph_insert(a->graph, text); break;
	}
}

static bool mode_action(struct app *a, enum action act)
{
	switch (a->mode) {
	case MODE_SIMPLE: return simple_action(a->simple, act);
	case MODE_SCIENTIFIC: return scientific_action(a->scientific, act);
	default: return graph_action(a->graph, act);
	}
}

static const char *copy_text(struct app *a)
{
	switch (a->mode) {
	case MODE_SIMPLE: return simple_copy_text(a->simple);
	case MODE_SCIENTIFIC: return scientific_copy_text(a->scientific);
	default: return graph_copy_text(a->graph);
	}
}

static void toggle_guidance(struct app *a)
{
	bool showing = a->overlay;
	app_overlay_close(a);
	if (showing)
		return;
	a->overlay = true;
	show_page(a);
	atom_visible_set(a->guidance, true);
}

void app_run(struct app *a, enum action act)
{
	switch (act) {
	case ACT_NONE:
	case ACT_COUNT:
		return;
	case ACT_QUIT:
		atom_quit(0);
		return;
	case ACT_GUIDANCE:
		toggle_guidance(a);
		return;
	case ACT_EXECUTE:
	case ACT_FIND:
		a->overlay = true;
		show_page(a);
		atom_visible_set(a->guidance, false);
		atom_visible_set(a->palette_page, true);
		a->palette_shown = true;
		palette_open(a->palette, act == ACT_FIND);
		return;
	case ACT_MODE_SIMPLE:
		app_set_mode(a, MODE_SIMPLE);
		return;
	case ACT_MODE_SCIENTIFIC:
		app_set_mode(a, MODE_SCIENTIFIC);
		return;
	case ACT_MODE_GRAPH:
		app_set_mode(a, MODE_GRAPH);
		return;
	case ACT_CANCEL:
		if (a->overlay) {
			app_overlay_close(a);
			return;
		}
		mode_action(a, act);
		app_status(a, "%s", "");
		return;
	case ACT_ANGLE:
		a->ctx.angle = (a->ctx.angle + 1) % 3;
		atom_button_text_set(a->angle_button, angle_name(a->ctx.angle));
		scientific_angle_changed(a->scientific);
		graph_angle_changed(a->graph);
		app_status(a, "Angles in %s", a->ctx.angle == TM_DEG ? "degrees" :
			a->ctx.angle == TM_GRAD ? "grads" : "radians");
		return;
	case ACT_COPY: {
		const char *text = copy_text(a);
		if (text == NULL || text[0] == '\0') {
			app_status(a, "%s", "Nothing to copy");
			return;
		}
		if (atom_clipboard_set(a->win, text) == 0)
			app_status(a, "Copied %s", text);
		else
			app_status(a, "%s", "The clipboard is not available");
		return;
	}
	case ACT_MEMORY_ADD:
	case ACT_MEMORY_SUBTRACT:
	case ACT_MEMORY_CLEAR:
		if (act == ACT_MEMORY_CLEAR)
			a->ctx.memory = 0;
		else
			a->ctx.memory += act == ACT_MEMORY_ADD ? a->ctx.ans : -a->ctx.ans;
		app_memory_changed(a);
		return;
	case ACT_MEMORY_RECALL: {
		char num[80];
		format_plain(a->ctx.memory, 10, TM_FMT_AUTO, num, sizeof num);
		app_insert(a, num);
		return;
	}
	default:
		if (a->overlay)
			app_overlay_close(a);
		if (!mode_action(a, act)) {
			const struct action_info *info = keys_action_info(act);
			if (info != NULL && act != ACT_EVALUATE)
				app_status(a, "%s does nothing in this mode", info->name);
		}
		return;
	}
}

static atom_widget *focused_entry(struct app *a)
{
	switch (a->mode) {
	case MODE_SIMPLE:
	case MODE_SCIENTIFIC: {
		atom_widget *e = a->mode == MODE_SIMPLE ? NULL :
			scientific_entry(a->scientific);
		if (e != NULL && atom_focused(e))
			return e;
		return NULL;
	}
	default:
		return graph_focused_entry(a->graph);
	}
}

bool app_key(atom_widget *win, uint32_t code, unsigned mods,
	const char *keysym, bool pressed, void *data)
{
	(void)win;
	struct app *a = data;
	mods &= ~(unsigned)ATOM_MOD_ALTGR;
	if (mods & ATOM_MOD_META)
		return false; /* Meta belongs to tam-pane */
	/* Ctrl+C copies a selection in the line; with none it copies the
	 * result. */
	if (mods == ATOM_MOD_CTRL && code == ATOM_KEY_C) {
		atom_widget *e = focused_entry(a);
		if (a->mode == MODE_SIMPLE)
			e = NULL;
		if (e != NULL && atom_entry_selection_get(e, NULL, NULL))
			return false;
		if (a->overlay)
			return false;
		if (pressed)
			app_run(a, ACT_COPY);
		return true;
	}
	enum action act = keys_lookup(code, mods);
	/* The Escape key closes the window; a guide or palette goes first.
	 * The C keys still clear the line through ACT_CANCEL. */
	if (code == ATOM_KEY_ESC && act == ACT_CANCEL && !a->overlay)
		act = ACT_QUIT;
	if (act != ACT_NONE) {
		if (pressed)
			app_run(a, act);
		return true;
	}
	if (a->overlay) {
		if (a->palette_shown && mods == 0 &&
		    (code == ATOM_KEY_UP || code == ATOM_KEY_DOWN)) {
			if (pressed)
				palette_move(a->palette, code == ATOM_KEY_UP ? -1 : 1);
			return true;
		}
		return false;
	}
	const char *kp = keys_keypad_text(code);
	if (kp != NULL && (mods & ~(unsigned)ATOM_MOD_SHIFT) == 0) {
		if (pressed)
			app_insert(a, kp);
		return true;
	}
	if (a->mode == MODE_SIMPLE && mods == 0 && code == ATOM_KEY_ENTER) {
		if (pressed)
			app_run(a, ACT_EVALUATE);
		return true;
	}
	if (a->mode == MODE_SIMPLE && mods == 0 && keysym != NULL &&
	    strcmp(keysym, "equal") == 0) {
		if (pressed)
			app_run(a, ACT_EVALUATE);
		return true;
	}
	if (a->mode == MODE_SCIENTIFIC && mods == 0 &&
	    (code == ATOM_KEY_UP || code == ATOM_KEY_DOWN) &&
	    atom_focused(scientific_entry(a->scientific))) {
		if (pressed)
			app_run(a, code == ATOM_KEY_UP ? ACT_HISTORY_PREV : ACT_HISTORY_NEXT);
		return true;
	}
	const char *typed = keys_typed_text(keysym, mods);
	if (typed != NULL && (a->mode == MODE_SIMPLE || focused_entry(a) != NULL)) {
		if (pressed)
			app_insert(a, typed);
		return true;
	}
	return false;
}

static void on_tab(atom_widget *w, void *data)
{
	struct app *a = data;
	for (int i = 0; i < MODE_COUNT; i++)
		if (a->tabs[i] == w)
			app_set_mode(a, (enum mode)i);
}

static void on_angle(atom_widget *w, void *data)
{
	(void)w;
	app_run(data, ACT_ANGLE);
}

static void on_close_guide(atom_widget *w, void *data)
{
	(void)w;
	app_overlay_close(data);
}

static void on_quit(atom_widget *w, void *data)
{
	(void)w;
	app_run(data, ACT_QUIT);
}

static void on_help(atom_widget *w, void *data)
{
	(void)w;
	app_run(data, ACT_GUIDANCE);
}

static void guide_row(atom_widget *table, size_t row, const char *keys,
	const char *what)
{
	atom_widget *k = atom_label_add(atom_table_cell_add(table, 0, row, 1, 1), keys);
	atom_style(k, "keycap");
	atom_align(k, ATOM_START, ATOM_CENTER);
	atom_label_add(atom_table_cell_add(table, 1, row, 1, 1), what);
}

static void build_guidance(struct app *a, atom_widget *parent)
{
	a->guidance = atom_box_add(parent, ATOM_VERTICAL);
	atom_expand(a->guidance, 1, 1);
	atom_widget *head = atom_box_add(a->guidance, ATOM_HORIZONTAL);
	atom_widget *title = atom_label_add(head, "Keys and mouse");
	atom_style(title, "title");
	atom_expand(title, 1, 0);
	atom_widget *close = atom_button_add(head, "Close (Escape)");
	atom_style(close, "tool");
	atom_on(close, ATOM_CLICKED, on_close_guide, a);
	atom_widget *scroll = atom_scroller_add(a->guidance);
	atom_expand(scroll, 1, 1);
	atom_widget *col = atom_box_add(scroll, ATOM_VERTICAL);
	size_t count;
	const struct action_info *acts = keys_actions(&count);
	static const struct { const char *keys, *what; } extra[] = {
		{ "Keypad", "Digits and + - * / type whether Num Lock is on or off" },
		{ "* and /", "Typed as × and ÷" },
		{ "Ctrl+Z / Ctrl+Y", "Undo and redo in the line" },
		{ "Ctrl+X / Ctrl+V", "Cut and paste" },
		{ "Ctrl+A", "Select the whole line" },
		{ "Tab", "Move between the line, the keys and the graph" },
		{ "Drag (2D)", "Pan the graph" },
		{ "Drag (3D)", "Rotate the view" },
		{ "Right-drag (3D)", "Pan the view (middle-drag and Shift+drag pan too)" },
		{ "Wheel", "Zoom around the pointer" },
		{ "Arrows", "With the graph focused: pan in 2D, rotate in 3D; Shift+arrows pan in 3D" },
	};
	size_t rows = 0;
	for (size_t i = 0; i < count; i++)
		if (acts[i].keys[0] != '\0')
			rows++;
	atom_widget *table = atom_table_add(col, 2, rows + sizeof extra / sizeof extra[0]);
	atom_table_column_expand_set(table, 1, 1);
	size_t row = 0;
	for (size_t i = 0; i < count; i++)
		if (acts[i].keys[0] != '\0')
			guide_row(table, row++, acts[i].keys, acts[i].summary);
	for (size_t i = 0; i < sizeof extra / sizeof extra[0]; i++)
		guide_row(table, row++, extra[i].keys, extra[i].what);
	atom_widget *note = atom_label_add(col,
		"Ctrl+E lists every action and function by name. Meta keys belong "
		"to the desktop and are never used here.");
	atom_label_wrap_set(note, true);
	atom_style(note, "muted");
	atom_visible_set(a->guidance, false);
}

int app_build(struct app *a, atom_widget *win, enum mode mode, bool persist)
{
	extend_theme();
	a->win = win;
	tm_ctx_init(&a->ctx);
	history_init(&a->history, persist);

	atom_widget *col = atom_box_add(win, ATOM_VERTICAL);
	atom_expand(col, 1, 1);
	atom_widget *header = atom_box_add(col, ATOM_HORIZONTAL);
	atom_widget *ver = atom_label_add(header, a->version);
	atom_style(ver, "status");
	atom_align(ver, ATOM_END, ATOM_CENTER);
	atom_expand(ver, 1, 0);
	a->close_button = atom_button_add(header, "×");
	atom_style(a->close_button, "tool");
	atom_tooltip_set(a->close_button, "Quit (Escape or Ctrl+Q)");
	atom_on(a->close_button, ATOM_CLICKED, on_quit, a);
	atom_widget *bar = atom_box_add(col, ATOM_HORIZONTAL);
	static const char *const labels[] = { "Simple", "Scientific", "Graph" };
	static const char *const tips[] = { "Alt+1", "Alt+2", "Alt+3" };
	for (int i = 0; i < MODE_COUNT; i++) {
		a->tabs[i] = atom_button_add(bar, labels[i]);
		atom_tooltip_set(a->tabs[i], tips[i]);
		atom_on(a->tabs[i], ATOM_CLICKED, on_tab, a);
	}
	atom_widget *gap = atom_box_add(bar, ATOM_HORIZONTAL);
	atom_expand(gap, 1, 0);
	a->memory_label = atom_label_add(bar, "");
	atom_style(a->memory_label, "badge");
	atom_align(a->memory_label, ATOM_END, ATOM_CENTER);
	atom_visible_set(a->memory_label, false);
	a->angle_button = atom_button_add(bar, angle_name(a->ctx.angle));
	atom_style(a->angle_button, "tool");
	atom_tooltip_set(a->angle_button, "Angle unit: radians, degrees or grads (Alt+A)");
	atom_on(a->angle_button, ATOM_CLICKED, on_angle, a);
	atom_widget *help = atom_button_add(bar, "Keys");
	atom_style(help, "tool");
	atom_tooltip_set(help, "Keys and mouse (Ctrl+G)");
	atom_on(help, ATOM_CLICKED, on_help, a);

	atom_widget *stack = atom_box_add(col, ATOM_VERTICAL);
	atom_expand(stack, 1, 1);
	for (int i = 0; i < MODE_COUNT; i++) {
		a->pages[i] = atom_box_add(stack, ATOM_VERTICAL);
		atom_expand(a->pages[i], 1, 1);
	}
	a->simple = simple_build(a, a->pages[MODE_SIMPLE]);
	a->scientific = scientific_build(a, a->pages[MODE_SCIENTIFIC]);
	a->graph = graph_build(a, a->pages[MODE_GRAPH]);
	build_guidance(a, stack);
	a->palette_page = atom_box_add(stack, ATOM_VERTICAL);
	atom_expand(a->palette_page, 1, 1);
	a->palette = palette_build(a, a->palette_page);
	atom_visible_set(a->palette_page, false);
	if (a->simple == NULL || a->scientific == NULL || a->graph == NULL ||
	    a->palette == NULL)
		return -1;

	atom_widget *foot = atom_box_add(col, ATOM_HORIZONTAL);
	a->status = atom_label_add(foot, "");
	atom_style(a->status, "status");
	atom_expand(a->status, 1, 0);

	atom_win_key_filter_set(win, app_key, a);
	app_set_mode(a, mode);
	return 0;
}

void app_free(struct app *a)
{
	simple_free(a->simple);
	scientific_free(a->scientific);
	graph_free(a->graph);
	palette_free(a->palette);
	history_free(&a->history);
	tm_ctx_clear(&a->ctx);
}
