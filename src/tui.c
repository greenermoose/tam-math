/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Terminal front end for tam-math on libtam-tui: Simple and Scientific
 * modes sharing calc.c and history.c with the graphical window. */
#include "tui.h"
#include "binds.h"

#include <tam_uni.h>

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TM_ROLE_ANSWER (TAM_TUI_ROLE_PROGRAM + 0)
#define TM_ROLE_BADGE  (TAM_TUI_ROLE_PROGRAM + 1)

static void set_status(struct tm_tui *s, bool err, const char *fmt, ...)
{
	va_list ap;
	s->status_err = err;
	va_start(ap, fmt);
	vsnprintf(s->status, sizeof s->status, fmt, ap);
	va_end(ap);
}

static size_t utf8_prev(const char *buf, size_t pos)
{
	if (pos == 0)
		return 0;
	do
		pos--;
	while (pos > 0 && ((unsigned char)buf[pos] & 0xc0) == 0x80);
	return pos;
}

static size_t utf8_next(const char *buf, size_t pos)
{
	size_t n = strlen(buf);
	if (pos >= n)
		return n;
	do
		pos++;
	while (pos < n && ((unsigned char)buf[pos] & 0xc0) == 0x80);
	return pos;
}

static size_t utf8_encode(uint32_t cp, char out[5])
{
	if (cp < 0x80) {
		out[0] = (char)cp;
		out[1] = '\0';
		return 1;
	}
	if (cp < 0x800) {
		out[0] = (char)(0xc0 | (cp >> 6));
		out[1] = (char)(0x80 | (cp & 0x3f));
		out[2] = '\0';
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = (char)(0xe0 | (cp >> 12));
		out[1] = (char)(0x80 | ((cp >> 6) & 0x3f));
		out[2] = (char)(0x80 | (cp & 0x3f));
		out[3] = '\0';
		return 3;
	}
	out[0] = (char)(0xf0 | (cp >> 18));
	out[1] = (char)(0x80 | ((cp >> 12) & 0x3f));
	out[2] = (char)(0x80 | ((cp >> 6) & 0x3f));
	out[3] = (char)(0x80 | (cp & 0x3f));
	out[4] = '\0';
	return 4;
}

static void update_preview(struct tm_tui *s)
{
	s->preview_err = false;
	s->preview_answer = false;
	if (s->mode == MODE_SIMPLE) {
		if (s->input[0] == '\0') {
			snprintf(s->preview, sizeof s->preview, "0");
			return;
		}
		if (!calc_simple_preview(&s->ctx, s->input, s->group, s->ascii,
		    s->preview, sizeof s->preview))
			s->preview[0] = '\0';
		return;
	}
	calc_scientific_preview(&s->ctx, s->input, s->group, s->ascii,
		s->preview, sizeof s->preview);
}

static void set_input(struct tm_tui *s, const char *text)
{
	snprintf(s->input, sizeof s->input, "%s", text != NULL ? text : "");
	s->cursor = strlen(s->input);
	s->just_evaluated = false;
	update_preview(s);
}

static void insert_text(struct tm_tui *s, const char *text)
{
	if (text == NULL || text[0] == '\0')
		return;
	if (s->mode == MODE_SIMPLE && s->just_evaluated) {
		char c = text[0];
		bool fresh = (c >= '0' && c <= '9') || c == '.' || c == '(';
		if (fresh) {
			s->input[0] = '\0';
			s->cursor = 0;
		}
		s->just_evaluated = false;
	}
	size_t len = strlen(s->input);
	size_t ins = strlen(text);
	if (len + ins >= sizeof s->input)
		return;
	if (s->cursor > len)
		s->cursor = len;
	memmove(s->input + s->cursor + ins, s->input + s->cursor,
		len - s->cursor + 1);
	memcpy(s->input + s->cursor, text, ins);
	s->cursor += ins;
	update_preview(s);
}

static void insert_codepoint(struct tm_tui *s, uint32_t cp)
{
	if (s->mode == MODE_SIMPLE && cp == '=') {
		tam_tui_event_t ev = { .type = TAM_TUI_EVENT_ACTION, .action = "evaluate" };
		tm_tui_handle_event(s, &ev);
		return;
	}
	if (cp == '*') {
		insert_text(s, s->ascii ? "*" : "×");
		return;
	}
	if (cp == '/') {
		insert_text(s, s->ascii ? "/" : "÷");
		return;
	}
	char buf[5];
	utf8_encode(cp, buf);
	insert_text(s, buf);
}

static void backspace_at_cursor(struct tm_tui *s)
{
	if (s->cursor == 0)
		return;
	size_t prev = utf8_prev(s->input, s->cursor);
	size_t len = strlen(s->input);
	memmove(s->input + prev, s->input + s->cursor, len - s->cursor + 1);
	s->cursor = prev;
	s->just_evaluated = false;
	update_preview(s);
}

static void delete_at_cursor(struct tm_tui *s)
{
	size_t len = strlen(s->input);
	if (s->cursor >= len)
		return;
	size_t next = utf8_next(s->input, s->cursor);
	memmove(s->input + s->cursor, s->input + next, len - next + 1);
	s->just_evaluated = false;
	update_preview(s);
}

static void sync_tape_tail(struct tm_tui *s)
{
	if (s->history.count > 0)
		tam_tui_list_set(&s->tape_list, s->history.count, s->history.count - 1);
	else
		tam_tui_list_set(&s->tape_list, 0, 0);
	s->recall = s->history.count;
}

static void evaluate_input(struct tm_tui *s)
{
	if (s->input[0] == '\0')
		return;
	if (s->mode == MODE_SIMPLE) {
		char shown[96], plain[96], err_msg[128];
		if (!calc_simple_eval(&s->ctx, &s->history, s->input,
		    s->group, s->ascii, shown, sizeof shown,
		    plain, sizeof plain, err_msg, sizeof err_msg)) {
			snprintf(s->preview, sizeof s->preview, "%s", err_msg);
			s->preview_err = true;
			s->preview_answer = false;
			set_status(s, true, "%s", err_msg);
			return;
		}
		snprintf(s->input, sizeof s->input, "%s", plain);
		s->cursor = strlen(s->input);
		snprintf(s->preview, sizeof s->preview, "%s", shown);
		snprintf(s->copy, sizeof s->copy, "%s", plain);
		s->preview_err = false;
		s->preview_answer = true;
		s->just_evaluated = true;
		set_status(s, false, "");
		sync_tape_tail(s);
		return;
	}
	char shown[128], plain[128], err_msg[160];
	enum tm_action act = TM_ACT_VALUE;
	if (!calc_scientific_eval(&s->ctx, &s->history, s->input,
	    s->group, s->ascii, shown, sizeof shown,
	    plain, sizeof plain, &act, err_msg, sizeof err_msg)) {
		snprintf(s->preview, sizeof s->preview, "%s", err_msg);
		s->preview_err = true;
		s->preview_answer = false;
		set_status(s, true, "%s", err_msg);
		return;
	}
	snprintf(s->copy, sizeof s->copy, "%s", plain);
	s->input[0] = '\0';
	s->cursor = 0;
	if (act == TM_ACT_VALUE)
		snprintf(s->preview, sizeof s->preview, "= %s", shown);
	else
		snprintf(s->preview, sizeof s->preview, "%s", shown);
	s->preview_err = false;
	s->preview_answer = true;
	set_status(s, false, "");
	sync_tape_tail(s);
}

static void recall_history(struct tm_tui *s, bool older)
{
	struct history *h = &s->history;
	if (h->count == 0)
		return;
	if (older) {
		if (s->recall > 0)
			s->recall--;
	} else if (s->recall < h->count) {
		s->recall++;
	}
	if (s->recall < h->count) {
		tam_tui_list_set(&s->tape_list, h->count, s->recall);
		set_input(s, h->items[s->recall].expr);
	} else {
		set_input(s, "");
	}
}

static void set_mode(struct tm_tui *s, enum mode mode)
{
	if (mode != MODE_SIMPLE && mode != MODE_SCIENTIFIC)
		mode = MODE_SCIENTIFIC;
	if (s->mode == MODE_SIMPLE || s->mode == MODE_SCIENTIFIC) {
		int cur = s->mode == MODE_SIMPLE ? 0 : 1;
		snprintf(s->inputs[cur], sizeof s->inputs[cur], "%s", s->input);
		s->cursors[cur] = s->cursor;
	}
	s->mode = mode;
	int nxt = mode == MODE_SIMPLE ? 0 : 1;
	snprintf(s->input, sizeof s->input, "%s", s->inputs[nxt]);
	s->cursor = s->cursors[nxt];
	if (mode == MODE_SIMPLE && s->focus == TM_FOCUS_TAPE)
		s->focus = TM_FOCUS_INPUT;
	s->btn_index = 0;
	s->just_evaluated = false;
	update_preview(s);
	if (s->tui != NULL) {
		tam_tui_guide_set(s->tui, "tam-math");
		tam_tui_guide_context(s->tui,
			mode == MODE_SIMPLE ? "Simple calculator" : "Scientific calculator",
			"Type a calculation and press Enter. Tab cycles controls; "
			"Ctrl+E runs any action or inserts any function.");
	}
}

static bool ci_contains(const char *hay, const char *needle)
{
	if (needle == NULL || needle[0] == '\0')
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

static void filter_tape_to_query(struct tm_tui *s, const char *query)
{
	size_t matches = 0;
	size_t last = SIZE_MAX;
	for (size_t i = 0; i < s->history.count; i++) {
		if (ci_contains(s->history.items[i].expr, query) ||
		    ci_contains(s->history.items[i].result, query)) {
			matches++;
			last = i;
		}
	}
	char note[64];
	if (last != SIZE_MAX) {
		tam_tui_list_set(&s->tape_list, s->history.count, last);
		snprintf(note, sizeof note, "%zu match%s", matches, matches == 1 ? "" : "es");
	} else {
		snprintf(note, sizeof note, "No match");
	}
	if (s->tui != NULL)
		tam_tui_prompt_note(s->tui, note);
}

static const char *lookup_insertable(const char *line, char *out, size_t cap)
{
	if (line == NULL || line[0] == '\0')
		return NULL;
	const struct tm_builtin_info *fns;
	size_t n = tm_builtins(&fns);
	for (size_t i = 0; i < n; i++) {
		if (strcmp(line, fns[i].name) == 0 ||
		    strcmp(line, fns[i].signature) == 0) {
			snprintf(out, cap, "%s(%s", fns[i].name,
				strcmp(fns[i].name, "rand") == 0 ? ")" : "");
			return out;
		}
	}
	const struct calc_constant *consts = calc_constants(&n);
	for (size_t i = 0; i < n; i++) {
		if (strcmp(line, consts[i].name) == 0) {
			snprintf(out, cap, "%s", consts[i].name);
			return out;
		}
	}
	if (strcmp(line, "pi") == 0) {
		snprintf(out, cap, "π");
		return out;
	}
	if (strcmp(line, "phi") == 0) {
		snprintf(out, cap, "φ");
		return out;
	}
	if (strcmp(line, "tau") == 0) {
		snprintf(out, cap, "τ");
		return out;
	}
	return NULL;
}

static bool accept_command_text(const char *line)
{
	char buf[64];
	return lookup_insertable(line, buf, sizeof buf) != NULL;
}

static bool complete_command_text(void *ctx, const char *text, int direction,
	char *out, size_t cap)
{
	(void)ctx;
	const char *candidates[96];
	size_t ncand = 0;
	const struct tm_builtin_info *fns;
	size_t n = tm_builtins(&fns);
	for (size_t i = 0; i < n && ncand < 96; i++)
		if (text[0] == '\0' || ci_contains(fns[i].name, text))
			candidates[ncand++] = fns[i].name;
	const struct calc_constant *consts = calc_constants(&n);
	for (size_t i = 0; i < n && ncand < 96; i++)
		if (text[0] == '\0' || ci_contains(consts[i].name, text))
			candidates[ncand++] = consts[i].name;
	if (ncand == 0)
		return false;
	size_t idx = 0;
	for (size_t i = 0; i < ncand; i++) {
		if (strcmp(candidates[i], text) == 0) {
			if (direction >= 0)
				idx = (i + 1) % ncand;
			else
				idx = (i + ncand - 1) % ncand;
			break;
		}
	}
	snprintf(out, cap, "%s", candidates[idx]);
	return true;
}

static size_t tape_count(void *ctx)
{
	const struct tm_tui *s = ctx;
	return s->history.count;
}

static void tape_row(void *ctx, size_t index, tam_tui_row_t *out)
{
	const struct tm_tui *s = ctx;
	if (index >= s->history.count)
		return;
	static char res_buf[192];
	out->cells[0] = s->history.items[index].expr;
	snprintf(res_buf, sizeof res_buf, "= %s", s->history.items[index].result);
	out->cells[1] = res_buf;
	out->role = TAM_TUI_ROLE_TEXT;
}

/* ---- Control tables for clickable + keyboard-focusable buttons ---- */

static const tam_tui_button_t simple_btns_utf8[5][4] = {
	{ { "C", "kill-line" }, { "⌫", "backspace" }, { "%", "ins:%" }, { "÷", "ins:÷" } },
	{ { "7", "ins:7" },     { "8", "ins:8" },     { "9", "ins:9" }, { "×", "ins:×" } },
	{ { "4", "ins:4" },     { "5", "ins:5" },     { "6", "ins:6" }, { "−", "ins:-" } },
	{ { "1", "ins:1" },     { "2", "ins:2" },     { "3", "ins:3" }, { "+", "ins:+" } },
	{ { "±", "toggle-sign" }, { "0", "ins:0" },   { ".", "ins:." }, { "=", "evaluate" } },
};

static const tam_tui_button_t simple_btns_ascii[5][4] = {
	{ { "C", "kill-line" }, { "<-", "backspace" }, { "%", "ins:%" }, { "/", "ins:/" } },
	{ { "7", "ins:7" },     { "8", "ins:8" },      { "9", "ins:9" }, { "*", "ins:*" } },
	{ { "4", "ins:4" },     { "5", "ins:5" },      { "6", "ins:6" }, { "-", "ins:-" } },
	{ { "1", "ins:1" },     { "2", "ins:2" },      { "3", "ins:3" }, { "+", "ins:+" } },
	{ { "+/-", "toggle-sign" }, { "0", "ins:0" },  { ".", "ins:." }, { "=", "evaluate" } },
};

static const tam_tui_button_t sci_fn_utf8[3][6] = {
	{ { "sin", "ins:sin(" }, { "cos", "ins:cos(" }, { "tan", "ins:tan(" },
	  { "√", "ins:√(" },     { "ln", "ins:ln(" },   { "log", "ins:log(" } },
	{ { "π", "ins:π" },      { "e", "ins:e" },      { "ans", "ins:ans" },
	  { "^", "ins:^" },      { "!", "ins:!" },      { "°", "ins:°" } },
	{ { "hex", "ins:hex(" }, { "bin", "ins:bin(" }, { "M+", "memory-add" },
	  { "M−", "memory-subtract" }, { "MR", "memory-recall" }, { "MC", "memory-clear" } },
};

static const tam_tui_button_t sci_fn_ascii[3][6] = {
	{ { "sin", "ins:sin(" }, { "cos", "ins:cos(" }, { "tan", "ins:tan(" },
	  { "sqrt", "ins:sqrt(" }, { "ln", "ins:ln(" }, { "log", "ins:log(" } },
	{ { "pi", "ins:pi" },    { "e", "ins:e" },      { "ans", "ins:ans" },
	  { "^", "ins:^" },      { "!", "ins:!" },      { "deg", "ins:deg(" } },
	{ { "hex", "ins:hex(" }, { "bin", "ins:bin(" }, { "M+", "memory-add" },
	  { "M-", "memory-subtract" }, { "MR", "memory-recall" }, { "MC", "memory-clear" } },
};

static const tam_tui_button_t sci_pad_utf8[5][4] = {
	{ { "(", "ins:(" }, { ")", "ins:)" }, { ",", "ins:, " }, { "÷", "ins:÷" } },
	{ { "7", "ins:7" }, { "8", "ins:8" }, { "9", "ins:9" },  { "×", "ins:×" } },
	{ { "4", "ins:4" }, { "5", "ins:5" }, { "6", "ins:6" },  { "−", "ins:-" } },
	{ { "1", "ins:1" }, { "2", "ins:2" }, { "3", "ins:3" },  { "+", "ins:+" } },
	{ { "0", "ins:0" }, { ".", "ins:." }, { "C", "kill-line" }, { "=", "evaluate" } },
};

static const tam_tui_button_t sci_pad_ascii[5][4] = {
	{ { "(", "ins:(" }, { ")", "ins:)" }, { ",", "ins:, " }, { "/", "ins:/" } },
	{ { "7", "ins:7" }, { "8", "ins:8" }, { "9", "ins:9" },  { "*", "ins:*" } },
	{ { "4", "ins:4" }, { "5", "ins:5" }, { "6", "ins:6" },  { "-", "ins:-" } },
	{ { "1", "ins:1" }, { "2", "ins:2" }, { "3", "ins:3" },  { "+", "ins:+" } },
	{ { "0", "ins:0" }, { ".", "ins:." }, { "C", "kill-line" }, { "=", "evaluate" } },
};

static void draw_button_row(struct tm_tui *s, tam_tui_rect_t area, int row,
	const tam_tui_button_t *row_btns, size_t count)
{
	if (row < 0 || row >= area.rows)
		return;
	size_t current = SIZE_MAX;
	size_t base = s->btn_count;
	for (size_t i = 0; i < count && s->btn_count < 48; i++) {
		if (s->focus == TM_FOCUS_BUTTONS && s->btn_index == s->btn_count)
			current = i;
		s->btn_refs[s->btn_count++] = &row_btns[i];
	}
	(void)base;
	tam_tui_buttons(s->tui, area, row, row_btns, count, current);
}

static void draw_input_and_preview(struct tm_tui *s, tam_tui_rect_t area, int row)
{
	if (row + 1 >= area.rows || area.cols <= 4)
		return;
	tam_tui_rect_t line_rect = { area.row + row, area.col, 1, area.cols };
	tam_tui_fill(s->tui, line_rect, TAM_TUI_ROLE_CURRENT);
	const char *prompt = "> ";
	tam_tui_put(s->tui, area, row, 0, prompt, TAM_TUI_NUL, TAM_TUI_ROLE_ACCENT);
	size_t plen = 2;
	int avail = area.cols - (int)plen - 1;
	if (avail < 1)
		avail = 1;
	/* Keep the cursor visible when the line scrolls horizontally. */
	size_t start = 0;
	if (s->cursor > (size_t)avail) {
		start = s->cursor - (size_t)avail;
		while (start < s->cursor && ((unsigned char)s->input[start] & 0xc0) == 0x80)
			start++;
	}
	tam_tui_put(s->tui, area, row, (int)plen, s->input + start, TAM_TUI_NUL,
		TAM_TUI_ROLE_CURRENT);
	if (s->focus == TM_FOCUS_INPUT) {
		int col_off = 0;
		for (size_t p = start; p < s->cursor && s->input[p] != '\0';) {
			p = utf8_next(s->input, p);
			col_off++;
		}
		int cur_col = (int)plen + col_off;
		if (cur_col >= area.cols)
			cur_col = area.cols - 1;
		tam_tui_cursor(s->tui, area, row, cur_col);
	}
	int role = s->preview_err ? TAM_TUI_ROLE_ERROR
		: s->preview_answer ? TM_ROLE_ANSWER : TAM_TUI_ROLE_DIM;
	const char *shown = s->preview[0] != '\0' ? s->preview
		: (s->mode == MODE_SIMPLE ? "0" : "");
	tam_tui_put(s->tui, area, row + 1, 2, shown, TAM_TUI_NUL, role);
}

void tm_tui_draw(struct tm_tui *s)
{
	if (s == NULL || s->tui == NULL)
		return;
	s->btn_count = 0;
	tam_tui_frame_begin(s->tui);

	static const char *const mode_names[] = { "Simple", "Scientific" };
	tam_tui_rect_t tabs_area = tam_tui_title(s->tui, "tam-math",
		s->mode == MODE_SIMPLE ? "Simple" : "Scientific");
	tam_tui_tabs(s->tui, tabs_area, mode_names, 2,
		s->mode == MODE_SIMPLE ? 0 : 1);

	tam_tui_rect_t body = tam_tui_body(s->tui);
	if (!tam_tui_too_small(s->tui) && body.rows >= 4 && body.cols >= 20) {
		/* Row 0: Toolbar buttons + Memory badge. */
		static tam_tui_button_t tb_simple[3];
		static tam_tui_button_t tb_sci[5];
		const char *ang = calc_angle_name(s->ctx.angle);
		if (s->mode == MODE_SIMPLE) {
			tb_simple[0] = (tam_tui_button_t){ ang, "angle-unit" };
			tb_simple[1] = (tam_tui_button_t){ "Clear", "kill-line" };
			tb_simple[2] = (tam_tui_button_t){ "Guide", "guidance" };
			draw_button_row(s, body, 0, tb_simple, 3);
		} else {
			tb_sci[0] = (tam_tui_button_t){ ang, "angle-unit" };
			tb_sci[1] = (tam_tui_button_t){ "Clear", "kill-line" };
			tb_sci[2] = (tam_tui_button_t){ "Find", "find" };
			tb_sci[3] = (tam_tui_button_t){ "Save", "save" };
			tb_sci[4] = (tam_tui_button_t){ "Guide", "guidance" };
			draw_button_row(s, body, 0, tb_sci, 5);
		}
		if (s->ctx.memory != 0) {
			char mem[96], num[80];
			calc_format_num(s->ctx.memory, 10, TM_FMT_AUTO,
				s->group, s->ascii, num, sizeof num);
			snprintf(mem, sizeof mem, "M = %s", num);
			int mcol = body.cols - (int)strlen(mem) - 1;
			if (mcol > 36)
				tam_tui_put(s->tui, body, 0, mcol, mem, TAM_TUI_NUL, TM_ROLE_BADGE);
		}

		if (s->mode == MODE_SIMPLE) {
			draw_input_and_preview(s, body, 2);
			const tam_tui_button_t (*btns)[4] =
				s->ascii ? simple_btns_ascii : simple_btns_utf8;
			for (int r = 0; r < 5 && 5 + r < body.rows; r++)
				draw_button_row(s, body, 5 + r, btns[r], 4);
		} else {
			/* Scientific: stacked Paper Tape + Input/Preview + Fn/Pad panes. */
			const tam_tui_pane_t panes[3] = {
				{ .min = 3, .weight = 1, .keep = 2 },
				{ .min = 2, .weight = 0, .keep = 3 },
				{ .min = 5, .weight = 0, .keep = 1 },
			};
			tam_tui_rect_t rects[3];
			tam_tui_rect_t rest = { body.row + 1, body.col, body.rows - 1, body.cols };
			int open = tam_tui_split(s->tui, rest, TAM_TUI_STACKED, panes, 3, rects);
			if (open >= 1 && rects[0].rows > 0) {
				static const tam_tui_column_t cols[2] = {
					{ .size = { .min = 8, .weight = 2, .keep = 2 }, .right = false },
					{ .size = { .min = 6, .weight = 1, .keep = 1 }, .right = true,
					  .cell_role = TAM_TUI_ROLE_ACCENT },
				};
				const tam_tui_list_model_t model = {
					.count = tape_count,
					.row = tape_row,
					.ctx = s,
					.columns = cols,
					.ncolumns = 2,
				};
				tam_tui_list_draw(s->tui, rects[0], &s->tape_list, &model,
					s->focus == TM_FOCUS_TAPE);
			}
			if (rects[1].rows >= 2)
				draw_input_and_preview(s, rects[1], 0);
			if (rects[2].rows >= 5) {
				const tam_tui_button_t (*fns)[6] =
					s->ascii ? sci_fn_ascii : sci_fn_utf8;
				const tam_tui_button_t (*pad)[4] =
					s->ascii ? sci_pad_ascii : sci_pad_utf8;
				if (rects[2].cols >= 74) {
					const tam_tui_pane_t bot[2] = {
						{ .min = 42, .weight = 2, .keep = 1 },
						{ .min = 24, .weight = 1, .keep = 2 },
					};
					tam_tui_rect_t br[2];
					(void)tam_tui_split(s->tui, rects[2],
						TAM_TUI_SIDE_BY_SIDE, bot, 2, br);
					for (int r = 0; r < 3 && r < br[0].rows; r++)
						draw_button_row(s, br[0], r, fns[r], 6);
					for (int r = 0; r < 5 && r < br[1].rows; r++)
						draw_button_row(s, br[1], r, pad[r], 4);
				} else {
					for (int r = 0; r < 5 && r < rects[2].rows; r++)
						draw_button_row(s, rects[2], r, pad[r], 4);
				}
			}
		}
	}

	tam_tui_status_t st = {
		.left = s->status[0] != '\0' ? s->status : NULL,
		.left_role = s->status_err ? TAM_TUI_ROLE_ERROR : TAM_TUI_ROLE_STATUS,
		.hints = tam_tui_hints(s->tui),
		.version = s->version,
		.name = "tam-math",
	};
	tam_tui_status(s->tui, &st);
	(void)tam_tui_frame_end(s->tui);
}

static void run_action(struct tm_tui *s, const char *act)
{
	if (act == NULL)
		return;
	if (strncmp(act, "ins:", 4) == 0) {
		insert_text(s, act + 4);
		return;
	}
	if (strcmp(act, "quit") == 0) {
		s->running = false;
		return;
	}
	if (strcmp(act, "guidance") == 0) {
		if (s->tui != NULL) {
			tam_tui_guide_set(s->tui, "tam-math");
			tam_tui_guide_context(s->tui,
				s->mode == MODE_SIMPLE ? "Simple calculator" : "Scientific calculator",
				"Type a calculation and press Enter. Tab cycles controls; "
				"Ctrl+E runs any action or inserts any function.");
			(void)tam_tui_help(s->tui);
		}
		return;
	}
	if (strcmp(act, "execute") == 0) {
		if (s->tui != NULL) {
			tam_tui_prompt_options_t po = {
				.complete_step = complete_command_text,
				.ctx = s,
				.max_bytes = 256,
			};
			tam_tui_menu_title(s->tui, "tam-math commands & functions");
			if (tam_tui_command_menu(s->tui, accept_command_text, &po) == 0)
				s->palette_open = true;
		}
		return;
	}
	if (strcmp(act, "find") == 0) {
		if (s->mode == MODE_SIMPLE)
			set_mode(s, MODE_SCIENTIFIC);
		if (s->tui != NULL) {
			tam_tui_prompt_options_t po = {
				.label = "Find",
				.submit = "Recall",
			};
			if (tam_tui_prompt(s->tui, &po) == 0) {
				s->find_open = true;
				filter_tape_to_query(s, "");
			}
		}
		return;
	}
	if (strcmp(act, "reload-keys") == 0) {
		char err[192] = "";
		if (tam_tui_actions_reload(s->actions, err, sizeof err) < 0)
			set_status(s, true, "Key reload failed: %s", err);
		else
			set_status(s, false, "Reloaded keybindings");
		return;
	}
	if (strcmp(act, "mode-simple") == 0) {
		set_mode(s, MODE_SIMPLE);
		set_status(s, false, "");
		return;
	}
	if (strcmp(act, "mode-scientific") == 0) {
		set_mode(s, MODE_SCIENTIFIC);
		set_status(s, false, "");
		return;
	}
	if (strcmp(act, "angle-unit") == 0) {
		s->ctx.angle = (s->ctx.angle + 1) % 3;
		update_preview(s);
		set_status(s, false, "Angles in %s", calc_angle_full(s->ctx.angle));
		return;
	}
	if (strcmp(act, "next-pane") == 0 || strcmp(act, "previous-pane") == 0) {
		int dir = strcmp(act, "next-pane") == 0 ? 1 : -1;
		for (int step = 0; step < TM_FOCUS_COUNT; step++) {
			int next = ((int)s->focus + dir + TM_FOCUS_COUNT) % TM_FOCUS_COUNT;
			s->focus = (enum tm_tui_focus)next;
			if (s->focus == TM_FOCUS_TAPE &&
			    (s->mode != MODE_SCIENTIFIC || s->history.count == 0))
				continue;
			if (s->focus == TM_FOCUS_BUTTONS && s->btn_count == 0)
				continue;
			break;
		}
		return;
	}
	if (strcmp(act, "evaluate") == 0) {
		if (s->focus == TM_FOCUS_BUTTONS && s->btn_index < s->btn_count) {
			run_action(s, s->btn_refs[s->btn_index]->action);
			return;
		}
		if (s->focus == TM_FOCUS_TAPE) {
			if (s->tape_list.current < s->history.count) {
				set_input(s, s->history.items[s->tape_list.current].expr);
				s->focus = TM_FOCUS_INPUT;
			}
			return;
		}
		evaluate_input(s);
		return;
	}
	if (strcmp(act, "cancel-mode") == 0) {
		if (s->focus != TM_FOCUS_INPUT) {
			s->focus = TM_FOCUS_INPUT;
			return;
		}
		set_input(s, "");
		s->copy[0] = '\0';
		s->preview_err = false;
		s->preview_answer = false;
		set_status(s, false, "");
		return;
	}
	if (strcmp(act, "kill-line") == 0) {
		set_input(s, "");
		s->copy[0] = '\0';
		s->preview_err = false;
		s->preview_answer = false;
		set_status(s, false, "");
		return;
	}
	if (strcmp(act, "clear-screen") == 0) {
		if (s->mode == MODE_SCIENTIFIC) {
			history_clear(&s->history);
			sync_tape_tail(s);
			set_status(s, false, "History cleared");
		} else {
			set_input(s, "");
			s->copy[0] = '\0';
		}
		return;
	}
	if (strcmp(act, "backspace") == 0) {
		backspace_at_cursor(s);
		return;
	}
	if (strcmp(act, "delete") == 0) {
		delete_at_cursor(s);
		return;
	}
	if (strcmp(act, "toggle-sign") == 0) {
		if (calc_toggle_sign(s->input, sizeof s->input)) {
			s->cursor = strlen(s->input);
			s->just_evaluated = false;
			update_preview(s);
		}
		return;
	}
	if (strcmp(act, "left") == 0) {
		if (s->focus == TM_FOCUS_BUTTONS && s->btn_index > 0)
			s->btn_index--;
		else if (s->focus == TM_FOCUS_INPUT)
			s->cursor = utf8_prev(s->input, s->cursor);
		return;
	}
	if (strcmp(act, "right") == 0) {
		if (s->focus == TM_FOCUS_BUTTONS && s->btn_index + 1 < s->btn_count)
			s->btn_index++;
		else if (s->focus == TM_FOCUS_INPUT)
			s->cursor = utf8_next(s->input, s->cursor);
		return;
	}
	if (strcmp(act, "home") == 0) {
		if (s->focus == TM_FOCUS_BUTTONS)
			s->btn_index = 0;
		else
			s->cursor = 0;
		return;
	}
	if (strcmp(act, "end") == 0) {
		if (s->focus == TM_FOCUS_BUTTONS && s->btn_count > 0)
			s->btn_index = s->btn_count - 1;
		else
			s->cursor = strlen(s->input);
		return;
	}
	if (strcmp(act, "history-prev") == 0 || strcmp(act, "history-next") == 0) {
		bool older = strcmp(act, "history-prev") == 0;
		if (s->focus == TM_FOCUS_TAPE) {
			tam_tui_list_move(&s->tape_list, s->history.count, older ? -1 : 1);
			return;
		}
		if (s->focus == TM_FOCUS_BUTTONS && s->btn_count > 0) {
			if (older && s->btn_index >= 4)
				s->btn_index -= 4;
			else if (!older && s->btn_index + 4 < s->btn_count)
				s->btn_index += 4;
			return;
		}
		if (s->mode == MODE_SCIENTIFIC)
			recall_history(s, older);
		return;
	}
	if (strcmp(act, "copy") == 0) {
		const char *text = s->copy[0] != '\0' ? s->copy
			: (s->input[0] != '\0' ? s->input : s->preview);
		if (text == NULL || text[0] == '\0') {
			set_status(s, false, "Nothing to copy");
			return;
		}
		if (s->tty != NULL && tam_tty_osc52_copy(s->tty, text, strlen(text)) == 0)
			set_status(s, false, "Copied %s", text);
		else if (s->tty == NULL)
			set_status(s, false, "Copied %s", text);
		else
			set_status(s, true, "Cannot copy to terminal clipboard");
		return;
	}
	if (strcmp(act, "save") == 0) {
		const char *home = getenv("HOME");
		if (home == NULL) {
			set_status(s, true, "HOME is not set");
			return;
		}
		char path[512];
		snprintf(path, sizeof path, "%s/tam-math-history.txt", home);
		if (history_save_file(&s->history, path) == 0)
			set_status(s, false, "Saved the history to %s", path);
		else
			set_status(s, true, "Cannot write %s", path);
		return;
	}
	if (strcmp(act, "memory-add") == 0) {
		s->ctx.memory += s->ctx.ans;
		return;
	}
	if (strcmp(act, "memory-subtract") == 0) {
		s->ctx.memory -= s->ctx.ans;
		return;
	}
	if (strcmp(act, "memory-clear") == 0) {
		s->ctx.memory = 0;
		return;
	}
	if (strcmp(act, "memory-recall") == 0) {
		char num[80];
		format_plain(s->ctx.memory, 10, TM_FMT_AUTO, num, sizeof num);
		insert_text(s, num);
		return;
	}
	if (strcmp(act, "pause") == 0) {
		if (s->tui != NULL && s->tty != NULL) {
			(void)tam_tui_suspend(s->tui);
			(void)tam_tty_job_stop(s->tty);
			(void)tam_tui_resume(s->tui);
		}
		return;
	}
}

void tm_tui_handle_event(struct tm_tui *s, const tam_tui_event_t *ev)
{
	if (s == NULL || ev == NULL)
		return;
	switch (ev->type) {
	case TAM_TUI_EVENT_ACTION:
		if (s->palette_open)
			s->palette_open = false;
		run_action(s, ev->action);
		break;
	case TAM_TUI_EVENT_TEXT:
		insert_codepoint(s, ev->codepoint);
		break;
	case TAM_TUI_EVENT_PASTE:
		if (ev->text != NULL && ev->len > 0) {
			char buf[512];
			size_t n = ev->len < sizeof buf - 1 ? ev->len : sizeof buf - 1;
			memcpy(buf, ev->text, n);
			buf[n] = '\0';
			for (size_t i = 0; i < n; i++)
				if (buf[i] == '\r' || buf[i] == '\n')
					buf[i] = ' ';
			insert_text(s, buf);
		}
		break;
	case TAM_TUI_EVENT_TAB:
		if (ev->index == 0)
			set_mode(s, MODE_SIMPLE);
		else if (ev->index == 1)
			set_mode(s, MODE_SCIENTIFIC);
		break;
	case TAM_TUI_EVENT_FOCUS:
		if (ev->target == &s->tape_list && ev->index < s->history.count) {
			set_input(s, s->history.items[ev->index].expr);
			s->focus = TM_FOCUS_INPUT;
		}
		break;
	case TAM_TUI_EVENT_CHANGE:
		if (s->find_open)
			filter_tape_to_query(s, ev->text);
		break;
	case TAM_TUI_EVENT_SUBMIT:
		if (s->find_open) {
			s->find_open = false;
			if (s->tape_list.current < s->history.count) {
				set_input(s, s->history.items[s->tape_list.current].expr);
				s->focus = TM_FOCUS_INPUT;
			}
		} else if (s->palette_open) {
			s->palette_open = false;
			char ins[64];
			if (lookup_insertable(ev->text, ins, sizeof ins) != NULL)
				insert_text(s, ins);
		}
		break;
	case TAM_TUI_EVENT_CANCEL:
		s->find_open = false;
		s->palette_open = false;
		break;
	case TAM_TUI_EVENT_SCROLL:
	case TAM_TUI_EVENT_REDRAW:
	case TAM_TUI_EVENT_HOVER:
	default:
		break;
	}
}

static void configure_styles(tam_tui_t *t)
{
	(void)tam_tui_style(t, TAM_TUI_COLORS_256, TM_ROLE_ANSWER,
		(tam_tui_style_t){ 2, -1, TAM_TUI_BOLD });
	(void)tam_tui_style(t, TAM_TUI_COLORS_8, TM_ROLE_ANSWER,
		(tam_tui_style_t){ 2, -1, TAM_TUI_BOLD });
	(void)tam_tui_style(t, TAM_TUI_COLORS_NONE, TM_ROLE_ANSWER,
		(tam_tui_style_t){ -1, -1, TAM_TUI_BOLD });

	(void)tam_tui_style(t, TAM_TUI_COLORS_256, TM_ROLE_BADGE,
		(tam_tui_style_t){ 3, -1, TAM_TUI_BOLD });
	(void)tam_tui_style(t, TAM_TUI_COLORS_8, TM_ROLE_BADGE,
		(tam_tui_style_t){ 3, -1, TAM_TUI_BOLD });
	(void)tam_tui_style(t, TAM_TUI_COLORS_NONE, TM_ROLE_BADGE,
		(tam_tui_style_t){ -1, -1, TAM_TUI_BOLD });
}

int tm_tui_init(struct tm_tui *s, tam_tty_t *tty, tam_tui_t *tui,
	enum mode mode, bool persist, bool user_keys,
	const char *version, const char *notice)
{
	if (s == NULL)
		return -1;
	memset(s, 0, sizeof *s);
	s->tty = tty;
	s->tui = tui;
	s->version = version != NULL ? version : "0.0.0";
	tm_ctx_init(&s->ctx);
	history_init(&s->history, persist);
	sync_tape_tail(s);

	char err[192] = "";
	s->actions = tm_binds_new(user_keys, err, sizeof err);
	if (s->actions == NULL) {
		history_free(&s->history);
		tm_ctx_clear(&s->ctx);
		return -1;
	}

	if (s->tui == NULL) {
		tam_tui_options_t opts = {
			.tty = tty,
			.colors = TAM_TUI_COLORS_AUTO,
			.chars = TAM_TUI_CHARS_AUTO,
			.editor_input = true,
		};
		s->tui = tam_tui_open(&opts);
		if (s->tui == NULL) {
			tam_tui_actions_free(s->actions);
			history_free(&s->history);
			tm_ctx_clear(&s->ctx);
			return -1;
		}
		s->owns_tui = true;
	}
	s->ascii = !tam_locale_init();
	if (tty != NULL && tty->colors > 0 && tty->colors <= 16)
		s->group = false; /* avoid missing U+2009 glyph on Linux VGA console */
	else
		s->group = !s->ascii;
	configure_styles(s->tui);
	tam_tui_use(s->tui, s->actions, TM_TUI_VIEW);
	s->running = true;
	set_mode(s, mode);
	if (notice != NULL && notice[0] != '\0')
		set_status(s, false, "%s", notice);
	else if (err[0] != '\0')
		set_status(s, true, "%s", err);
	return 0;
}

void tm_tui_free(struct tm_tui *s)
{
	if (s == NULL)
		return;
	if (s->owns_tui && s->tui != NULL) {
		tam_tui_close(s->tui);
		s->tui = NULL;
	}
	tam_tui_actions_free(s->actions);
	s->actions = NULL;
	history_free(&s->history);
	tm_ctx_clear(&s->ctx);
}

int tm_math_tui(enum mode mode, bool persist, const char *version,
	const char *notice)
{
	tam_tty_t tty;
	if (tam_tty_open(&tty, STDIN_FILENO, STDOUT_FILENO) < 0 || !tty.interactive) {
		fprintf(stderr, "tam-math: terminal mode needs an interactive terminal\n");
		return 1;
	}
	if (tam_tty_install_restore(&tty) < 0 || tam_tty_watch_resize(&tty) < 0) {
		tam_tty_close(&tty);
		fprintf(stderr, "tam-math: cannot set up terminal: %s\n", strerror(errno));
		return 1;
	}
	struct tm_tui s;
	if (tm_tui_init(&s, &tty, NULL, mode, persist, true, version, notice) < 0) {
		tam_tty_close(&tty);
		fprintf(stderr, "tam-math: cannot open terminal interface: %s\n",
			strerror(errno));
		return 1;
	}
	int watch_fd = tam_tui_keys_watch(s.actions);
	if (watch_fd >= 0)
		tam_tty_watch_fd(&tty, watch_fd);

	tm_tui_draw(&s);
	while (s.running) {
		int timeout = tam_tui_waiting(s.tui) ? 50 : -1;
		char buf[1024];
		int n = tam_tty_read(&tty, buf, sizeof buf, timeout);
		if (n == TAM_TTY_EOF || (n < 0 && n != TAM_TTY_RESIZED && n != TAM_TTY_WOKEN))
			break;
		if (n == TAM_TTY_RESIZED || tam_tty_resized(&tty)) {
			(void)tam_tui_resize(s.tui, tty.rows, tty.cols);
		}
		if (n == TAM_TTY_WOKEN && watch_fd >= 0 &&
		    tam_tui_keys_signaled(s.actions, watch_fd)) {
			run_action(&s, "reload-keys");
		}
		if (n > 0) {
			int off = 0;
			while (off < n) {
				int used = tam_tui_feed(s.tui, buf + off, (size_t)(n - off));
				if (used <= 0)
					break;
				off += used;
				tam_tui_event_t ev;
				while (tam_tui_next(s.tui, &ev) == 1)
					tm_tui_handle_event(&s, &ev);
			}
		} else if (n == 0 && tam_tui_waiting(s.tui)) {
			tam_tui_event_t ev;
			while (tam_tui_timeout(s.tui, &ev) == 1)
				tm_tui_handle_event(&s, &ev);
		}
		if (s.running)
			tm_tui_draw(&s);
	}
	if (watch_fd >= 0) {
		tam_tty_watch_fd(&tty, -1);
		close(watch_fd);
	}
	tm_tui_free(&s);
	tam_tty_close(&tty);
	return 0;
}
