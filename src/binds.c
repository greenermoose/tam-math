/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared libtam-tui action table for tam-math. Follows the Tamlinux
 * keybinding standard: text_input = true keeps bare printable letters
 * free for calculator expressions while Ctrl/Alt chords work everywhere. */
#include "binds.h"

#include <stdlib.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static const tam_tui_action_t builtin[] = {
	{ "guidance",        "Guide",                     { "Ctrl+G" },    TAM_TUI_HINT },
	{ "quit",            "Quit",                      { "Ctrl+Q" },    TAM_TUI_HINT },
	{ "execute",         "Commands",                  { "Ctrl+E" },    TAM_TUI_HINT },
	{ "find",            "Find in history",           { "Ctrl+F" },    TAM_TUI_HINT | TAM_TUI_MENU },
	{ "evaluate",        "Calculate",                 { "Enter" },     0 },
	{ "cancel-mode",     "Cancel / clear",            { "Escape" },    0 },
	{ "kill-line",       "Clear the line",            { "Ctrl+K" },    TAM_TUI_MENU },
	{ "clear-screen",    "Clear the history",         { "Ctrl+L" },    TAM_TUI_MENU },
	{ "copy",            "Copy result",               { "Ctrl+C" },    TAM_TUI_MENU },
	{ "save",            "Save history",              { "Ctrl+S" },    TAM_TUI_MENU },
	{ "mode-simple",     "Simple calculator",         { "Alt+1" },     TAM_TUI_MENU },
	{ "mode-scientific", "Scientific calculator",     { "Alt+2" },     TAM_TUI_MENU },
	{ "angle-unit",      "Switch angle unit",         { "Alt+A" },     TAM_TUI_MENU },
	{ "history-prev",    "Previous calculation",      { "Up" },        0 },
	{ "history-next",    "Next calculation",          { "Down" },      0 },
	{ "left",            "Move cursor left",          { "Left" },      0 },
	{ "right",           "Move cursor right",         { "Right" },     0 },
	{ "home",            "Start of line",             { "Home" },      0 },
	{ "end",             "End of line",               { "End" },       0 },
	{ "backspace",       "Delete backward",           { "Backspace" }, 0 },
	{ "delete",          "Delete forward",            { "Delete" },    0 },
	{ "next-pane",       "Next control group",        { "Tab" },       0 },
	{ "previous-pane",   "Previous control group",    { "Shift+Tab" }, 0 },
	{ "memory-add",      "Add result to memory (M+)", { NULL },        TAM_TUI_MENU },
	{ "memory-subtract", "Subtract from memory (M-)", { NULL },        TAM_TUI_MENU },
	{ "memory-recall",   "Insert memory (MR)",        { NULL },        TAM_TUI_MENU },
	{ "memory-clear",    "Clear memory (MC)",         { NULL },        TAM_TUI_MENU },
	{ "pause",           "Pause tam-math",            { "Ctrl+P" },    0 },
	{ "reload-keys",     "Reload keys",               { NULL },        TAM_TUI_MENU },
};

tam_tui_actions_t *tm_binds_new(bool user, char *err, size_t cap)
{
	if (err != NULL && cap > 0)
		err[0] = '\0';
	tam_tui_actions_t *a = tam_tui_actions_new("tam-math");
	if (a == NULL) {
		if (err != NULL && cap > 0)
			snprintf(err, cap, "out of memory");
		return NULL;
	}
	if (tam_tui_actions_add(a, TM_TUI_VIEW, builtin, COUNT(builtin)) < 0 ||
	    tam_tui_actions_key_layer(a, true, NULL, NULL) < 0) {
		if (err != NULL && cap > 0)
			snprintf(err, cap, "out of memory");
		tam_tui_actions_free(a);
		return NULL;
	}
	const char *prefix = getenv("TAM_MATH_PREFIX");
	if (tam_tui_actions_load(a, user, prefix, err, cap) < 0) {
		char key[64];
		if (!tam_tui_actions_key(a, TM_TUI_VIEW, "quit", key, sizeof key)) {
			tam_tui_actions_free(a);
			return NULL;
		}
	}
	return a;
}

static int write_binds(void *ctx, const char *buf, size_t len)
{
	FILE *out = ctx;
	return fwrite(buf, 1, len, out) == len ? 0 : -1;
}

int tm_binds_print(FILE *out)
{
	tam_tui_actions_t *a = tm_binds_new(true, NULL, 0);
	if (a == NULL)
		return -1;
	int rc = tam_tui_actions_binds(a, write_binds, out);
	tam_tui_actions_free(a);
	return rc;
}
