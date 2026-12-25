/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The action map. Keys follow the Tamlinux keybinding standard: each
 * Ctrl key has its one meaning everywhere, Alt holds tam-math's own
 * keys, Meta is never bound. keys/keybindings.md is the readable copy
 * of this table; change both together. */
#include <string.h>

#include "ui/ui.h"

static const struct action_info actions[] = {
	{ ACT_QUIT, "quit", "Ctrl+Q", "Quit tam-math" },
	{ ACT_GUIDANCE, "guidance", "Ctrl+G", "Show or hide the keys and mouse guide" },
	{ ACT_EXECUTE, "execute", "Ctrl+E", "Run any action or insert any function by name" },
	{ ACT_FIND, "find", "Ctrl+F", "Find an earlier calculation" },
	{ ACT_MODE_SIMPLE, "mode-simple", "Alt+1", "Simple calculator" },
	{ ACT_MODE_SCIENTIFIC, "mode-scientific", "Alt+2", "Scientific calculator" },
	{ ACT_MODE_GRAPH, "mode-graph", "Alt+3", "Graphing calculator" },
	{ ACT_EVALUATE, "evaluate", "Enter", "Calculate (also = and keypad Enter)" },
	{ ACT_CANCEL, "cancel-mode", "Escape", "Close a guide or palette, otherwise close the window" },
	{ ACT_CLEAR_ENTRY, "kill-line", "Ctrl+K", "Clear the line" },
	{ ACT_CLEAR_HISTORY, "clear-screen", "Ctrl+L", "Clear the history" },
	{ ACT_COPY, "copy", "Ctrl+C", "Copy the selection, or the result when nothing is selected" },
	{ ACT_SAVE, "save", "Ctrl+S", "Save the history as text, or the graph as an image" },
	{ ACT_ANGLE, "angle-unit", "Alt+A", "Switch between radians, degrees and grads" },
	{ ACT_HISTORY_PREV, "history-prev", "Up", "Recall the previous calculation" },
	{ ACT_HISTORY_NEXT, "history-next", "Down", "Recall the next calculation" },
	{ ACT_MEMORY_ADD, "memory-add", "", "Add the result to memory (M+)" },
	{ ACT_MEMORY_SUBTRACT, "memory-subtract", "", "Subtract the result from memory (M-)" },
	{ ACT_MEMORY_RECALL, "memory-recall", "", "Insert the memory (MR)" },
	{ ACT_MEMORY_CLEAR, "memory-clear", "", "Clear the memory (MC)" },
	{ ACT_ZOOM_IN, "zoom-in", "Ctrl+=", "Zoom the graph in" },
	{ ACT_ZOOM_OUT, "zoom-out", "Ctrl+-", "Zoom the graph out" },
	{ ACT_VIEW_RESET, "view-reset", "Ctrl+0", "Reset the graph view" },
	{ ACT_VIEW_FIT, "view-fit", "", "Fit the graph to what is drawn" },
	{ ACT_VIEW_AUTO, "view-auto", "", "Choose 1D, 2D or 3D from the formulas" },
	{ ACT_VIEW_1D, "view-1d", "", "Show the number line" },
	{ ACT_VIEW_2D, "view-2d", "", "Show the plane" },
	{ ACT_VIEW_3D, "view-3d", "", "Show 3D" },
	{ ACT_NEW_FORMULA, "new", "Ctrl+N", "Start a new formula" },
};

const struct action_info *keys_actions(size_t *count)
{
	*count = sizeof actions / sizeof actions[0];
	return actions;
}

const struct action_info *keys_action_info(enum action act)
{
	for (size_t i = 0; i < sizeof actions / sizeof actions[0]; i++)
		if (actions[i].act == act)
			return &actions[i];
	return NULL;
}

enum action keys_lookup(uint32_t code, unsigned mods)
{
	mods &= ~(unsigned)ATOM_MOD_ALTGR;
	if (mods == ATOM_MOD_CTRL) {
		switch (code) {
		case ATOM_KEY_Q: return ACT_QUIT;
		case ATOM_KEY_G: return ACT_GUIDANCE;
		case ATOM_KEY_E: return ACT_EXECUTE;
		case ATOM_KEY_F: return ACT_FIND;
		case ATOM_KEY_K: return ACT_CLEAR_ENTRY;
		case ATOM_KEY_L: return ACT_CLEAR_HISTORY;
		case ATOM_KEY_S: return ACT_SAVE;
		case ATOM_KEY_N: return ACT_NEW_FORMULA;
		case ATOM_KEY_EQUAL: case ATOM_KEY_KPPLUS: return ACT_ZOOM_IN;
		case ATOM_KEY_MINUS: case ATOM_KEY_KPMINUS: return ACT_ZOOM_OUT;
		case ATOM_KEY_0: case ATOM_KEY_KP0: return ACT_VIEW_RESET;
		default: return ACT_NONE;
		}
	}
	/* Ctrl+Shift+= is how many keyboards type Ctrl++. */
	if (mods == (ATOM_MOD_CTRL | ATOM_MOD_SHIFT) && code == ATOM_KEY_EQUAL)
		return ACT_ZOOM_IN;
	if (mods == ATOM_MOD_ALT) {
		switch (code) {
		case ATOM_KEY_1: return ACT_MODE_SIMPLE;
		case ATOM_KEY_2: return ACT_MODE_SCIENTIFIC;
		case ATOM_KEY_3: return ACT_MODE_GRAPH;
		case ATOM_KEY_A: return ACT_ANGLE;
		default: return ACT_NONE;
		}
	}
	if (mods == 0 || mods == ATOM_MOD_SHIFT) {
		switch (code) {
		case ATOM_KEY_KPENTER: return ACT_EVALUATE;
		case ATOM_KEY_ESC: return mods == 0 ? ACT_CANCEL : ACT_NONE;
		default: return ACT_NONE;
		}
	}
	return ACT_NONE;
}

const char *keys_keypad_text(uint32_t code)
{
	switch (code) {
	case ATOM_KEY_KP0: return "0";
	case ATOM_KEY_KP1: return "1";
	case ATOM_KEY_KP2: return "2";
	case ATOM_KEY_KP3: return "3";
	case ATOM_KEY_KP4: return "4";
	case ATOM_KEY_KP5: return "5";
	case ATOM_KEY_KP6: return "6";
	case ATOM_KEY_KP7: return "7";
	case ATOM_KEY_KP8: return "8";
	case ATOM_KEY_KP9: return "9";
	case ATOM_KEY_KPDOT: return ".";
	case ATOM_KEY_KPPLUS: return "+";
	case ATOM_KEY_KPMINUS: return "-";
	case ATOM_KEY_KPASTERISK: return "×";
	case ATOM_KEY_KPSLASH: return "÷";
	case 121: return ".";  /* KEY_KPCOMMA */
	case 179: return "(";  /* KEY_KPLEFTPAREN */
	case 180: return ")";  /* KEY_KPRIGHTPAREN */
	default: return NULL;
	}
}

const char *keys_typed_text(const char *keysym, unsigned mods)
{
	if (keysym == NULL || (mods & (ATOM_MOD_CTRL | ATOM_MOD_ALT | ATOM_MOD_META)))
		return NULL;
	if (strcmp(keysym, "asterisk") == 0)
		return "×";
	if (strcmp(keysym, "slash") == 0)
		return "÷";
	return NULL;
}
