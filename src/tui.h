/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Terminal front end for tam-math on libtam-tui (Simple and Scientific). */
#ifndef TM_TUI_H
#define TM_TUI_H
#include <stdbool.h>
#include <stddef.h>

#include <tam_tty.h>
#include <tam_tui.h>

#include "calc.h"

enum tm_tui_focus {
	TM_FOCUS_INPUT = 0,
	TM_FOCUS_TAPE,
	TM_FOCUS_BUTTONS,
	TM_FOCUS_COUNT
};

struct tm_tui {
	tam_tty_t *tty;
	tam_tui_t *tui;
	tam_tui_actions_t *actions;
	struct tm_ctx ctx;
	struct history history;
	enum mode mode;
	bool ascii;
	bool group;
	bool running;
	bool owns_tui;
	bool find_open;
	bool palette_open;

	char inputs[2][1024];
	size_t cursors[2];
	char input[1024];
	size_t cursor;           /* byte offset in input */
	char preview[160];
	bool preview_err;
	bool preview_answer;
	bool just_evaluated;
	char copy[160];
	char status[256];
	bool status_err;

	tam_tui_list_t tape_list;
	size_t recall;

	enum tm_tui_focus focus;
	size_t btn_index;
	size_t btn_count;
	const tam_tui_button_t *btn_refs[48];

	const char *version;
};

/* Initialize and free a terminal calculator session. If tui is NULL,
 * opens an interactive tam_tui_t on tty. */
int tm_tui_init(struct tm_tui *s, tam_tty_t *tty, tam_tui_t *tui,
	enum mode mode, bool persist, bool user_keys,
	const char *version, const char *notice);
void tm_tui_free(struct tm_tui *s);

/* Draw one frame and handle a single decoded event. Exposed for unit tests. */
void tm_tui_draw(struct tm_tui *s);
void tm_tui_handle_event(struct tm_tui *s, const tam_tui_event_t *ev);

/* Run interactive terminal mode on stdin/stdout. Returns 0 on success. */
int tm_math_tui(enum mode mode, bool persist, const char *version,
	const char *notice);

#endif
