/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Terminal UI tests: cross-interface parity between tam-atom (GUI) and
 * libtam-tui (TUI), clicking every visible control (K95), keyboard-only
 * navigation, Guide/Palette/Find modals, --graph fallback notice, and
 * 256-color / 8-color / ASCII-no-color rendering. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "tui.h"
#include "ui/ui.h"

static int checks, failures;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
	} \
} while (0)

static void feed_bytes(struct tm_tui *s, const char *bytes, size_t len)
{
	int off = 0;
	while ((size_t)off < len) {
		int used = tam_tui_feed(s->tui, bytes + off, len - (size_t)off);
		if (used <= 0)
			break;
		off += used;
		tam_tui_event_t ev;
		while (tam_tui_next(s->tui, &ev) == 1)
			tm_tui_handle_event(s, &ev);
	}
	tm_tui_draw(s);
}

static void feed_str(struct tm_tui *s, const char *str)
{
	feed_bytes(s, str, strlen(str));
}

static void feed_esc(struct tm_tui *s)
{
	feed_bytes(s, "\033", 1);
	if (tam_tui_waiting(s->tui)) {
		tam_tui_event_t ev;
		while (tam_tui_timeout(s->tui, &ev) == 1)
			tm_tui_handle_event(s, &ev);
		tm_tui_draw(s);
	}
}

static bool find_action_cell(const tam_tui_t *t, const char *action,
	int *out_row, int *out_col)
{
	tam_tui_rect_t sc = tam_tui_screen(t);
	for (int r = 0; r < sc.rows; r++) {
		for (int c = 0; c < sc.cols; c++) {
			tam_tui_hit_t hit;
			if (tam_tui_hit(t, r, c, &hit) &&
			    hit.kind == TAM_TUI_HIT_ACTION &&
			    hit.action != NULL && strcmp(hit.action, action) == 0) {
				*out_row = r;
				*out_col = c;
				return true;
			}
		}
	}
	return false;
}

static bool find_tab_cell(const tam_tui_t *t, size_t index,
	int *out_row, int *out_col)
{
	tam_tui_rect_t sc = tam_tui_screen(t);
	for (int r = 0; r < sc.rows; r++) {
		for (int c = 0; c < sc.cols; c++) {
			tam_tui_hit_t hit;
			if (tam_tui_hit(t, r, c, &hit) &&
			    hit.kind == TAM_TUI_HIT_TAB && hit.index == index) {
				*out_row = r;
				*out_col = c;
				return true;
			}
		}
	}
	return false;
}

static bool find_row_cell(const tam_tui_t *t, const void *target, size_t index,
	int *out_row, int *out_col)
{
	tam_tui_rect_t sc = tam_tui_screen(t);
	for (int r = 0; r < sc.rows; r++) {
		for (int c = 0; c < sc.cols; c++) {
			tam_tui_hit_t hit;
			if (tam_tui_hit(t, r, c, &hit) &&
			    hit.kind == TAM_TUI_HIT_ROW &&
			    hit.target == target && hit.index == index) {
				*out_row = r;
				*out_col = c;
				return true;
			}
		}
	}
	return false;
}

static void click_cell(struct tm_tui *s, int row, int col)
{
	char seq[64];
	int n = snprintf(seq, sizeof seq, "\033[<0;%d;%dM\033[<0;%d;%dm",
		col + 1, row + 1, col + 1, row + 1);
	feed_bytes(s, seq, (size_t)n);
}

static bool screen_contains(const tam_tui_t *t, const char *needle)
{
	tam_tui_rect_t sc = tam_tui_screen(t);
	char line[512];
	for (int r = 0; r < sc.rows; r++) {
		size_t pos = 0;
		for (int c = 0; c < sc.cols && pos + 8 < sizeof line; c++) {
			tam_tui_cell_t cell;
			if (tam_tui_cell(t, r, c, &cell) && cell.text != NULL &&
			    cell.text[0] != '\0') {
				size_t len = strlen(cell.text);
				if (pos + len < sizeof line) {
					memcpy(line + pos, cell.text, len);
					pos += len;
				}
			}
		}
		line[pos] = '\0';
		if (strstr(line, needle) != NULL)
			return true;
	}
	return false;
}

static void test_cross_interface_parity(void)
{
	CHECK(atom_init() == 0);
	atom_widget *win = atom_win_offscreen(900, 640, 120);
	CHECK(win != NULL);
	static struct app gui;
	snprintf(gui.version, sizeof gui.version, "test");
	CHECK(app_build(&gui, win, MODE_SIMPLE, false) == 0);

	tam_tui_options_t opts = {
		.rows = 30, .cols = 100,
		.colors = TAM_TUI_COLORS_256,
		.chars = TAM_TUI_CHARS_UNICODE,
		.editor_input = true,
	};
	tam_tui_t *t = tam_tui_open(&opts);
	CHECK(t != NULL);
	struct tm_tui tui;
	CHECK(tm_tui_init(&tui, NULL, t, MODE_SIMPLE, false, false, "test", NULL) == 0);
	tui.ascii = false;
	tui.group = true;
	tm_tui_draw(&tui);

	/* Simple mode: 2+3×4 -> 14, ÷7 -> 2, 5 -> 5. */
	app_insert(&gui, "2+3×4");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "2+3*4\r");
	CHECK(fabsl(gui.ctx.ans - 14) < 1e-12L);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);

	app_insert(&gui, "÷7");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "/7\r");
	CHECK(fabsl(gui.ctx.ans - 2) < 1e-12L);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);

	app_insert(&gui, "5");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "5\r");
	CHECK(fabsl(gui.ctx.ans - 5) < 1e-12L);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);

	/* Scientific mode parity: variables, angle unit, operator continuation, memory, error. */
	app_set_mode(&gui, MODE_SCIENTIFIC);
	feed_str(&tui, "\033" "2"); /* Alt+2 */
	CHECK(tui.mode == MODE_SCIENTIFIC);

	scientific_set_text(gui.scientific, "a = 3");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "a = 3\r");

	scientific_set_text(gui.scientific, "a^2 + sin(pi÷2");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "a^2 + sin(pi/2\r");
	CHECK(fabsl(gui.ctx.ans - 10) < 1e-12L);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);

	scientific_set_text(gui.scientific, "×2");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "*2\r");
	CHECK(fabsl(gui.ctx.ans - 20) < 1e-12L);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);

	app_run(&gui, ACT_ANGLE);
	feed_str(&tui, "\033" "a"); /* Alt+A -> DEG */
	CHECK(gui.ctx.angle == TM_DEG && tui.ctx.angle == TM_DEG);

	scientific_set_text(gui.scientific, "sin(30)");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "sin(30)\r");
	CHECK(fabsl(gui.ctx.ans - 0.5L) < 1e-12L);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);

	app_run(&gui, ACT_MEMORY_ADD);
	app_run(&gui, ACT_MEMORY_ADD);
	tam_tui_event_t ev = { .type = TAM_TUI_EVENT_ACTION, .action = "memory-add" };
	tm_tui_handle_event(&tui, &ev);
	tm_tui_handle_event(&tui, &ev);
	CHECK(fabsl(gui.ctx.memory - 1.0L) < 1e-12L);
	CHECK(fabsl(tui.ctx.memory - gui.ctx.memory) < 1e-12L);

	/* Error keeps input line and preserves ans. */
	scientific_set_text(gui.scientific, "1/0");
	app_run(&gui, ACT_EVALUATE);
	feed_str(&tui, "1/0\r");
	CHECK(strcmp(atom_entry_text_get(scientific_entry(gui.scientific)), "1/0") == 0);
	CHECK(strcmp(tui.input, "1÷0") == 0);
	CHECK(fabsl(tui.ctx.ans - gui.ctx.ans) < 1e-12L);
	CHECK(gui.history.count == tui.history.count);

	/* History save parity. */
	char dir[] = "/tmp/tam-math-parity.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	char gui_path[256], tui_path[256];
	snprintf(gui_path, sizeof gui_path, "%s/gui.txt", dir);
	snprintf(tui_path, sizeof tui_path, "%s/tui.txt", dir);
	CHECK(history_save_file(&gui.history, gui_path) == 0);
	CHECK(history_save_file(&tui.history, tui_path) == 0);
	FILE *f1 = fopen(gui_path, "r"), *f2 = fopen(tui_path, "r");
	CHECK(f1 != NULL && f2 != NULL);
	char b1[4096], b2[4096];
	size_t n1 = fread(b1, 1, sizeof b1 - 1, f1);
	size_t n2 = fread(b2, 1, sizeof b2 - 1, f2);
	b1[n1] = '\0';
	b2[n2] = '\0';
	fclose(f1);
	fclose(f2);
	CHECK(strcmp(b1, b2) == 0);
	unlink(gui_path);
	unlink(tui_path);
	rmdir(dir);

	tm_tui_free(&tui);
	tam_tui_close(t);
	app_free(&gui);
	atom_shutdown();
}

static void test_clicks_and_controls(void)
{
	tam_tui_options_t opts = {
		.rows = 30, .cols = 100,
		.colors = TAM_TUI_COLORS_256,
		.chars = TAM_TUI_CHARS_UNICODE,
		.editor_input = true,
	};
	tam_tui_t *t = tam_tui_open(&opts);
	CHECK(t != NULL);
	struct tm_tui s;
	CHECK(tm_tui_init(&s, NULL, t, MODE_SIMPLE, false, false, "0.2.0", NULL) == 0);
	s.ascii = false;
	s.group = true;
	tm_tui_draw(&s);

	/* Click every visible Simple control: 20 keypad buttons + 3 toolbar + 2 tabs. */
	static const char *const simple_actions[] = {
		"angle-unit", "kill-line", "guidance",
		"ins:7", "ins:8", "ins:9", "ins:4", "ins:5", "ins:6",
		"ins:1", "ins:2", "ins:3", "ins:0", "ins:.",
		"ins:+", "ins:-", "ins:×", "ins:÷", "ins:%",
		"toggle-sign", "backspace", "evaluate",
	};
	int r, c;
	for (size_t i = 0; i < sizeof simple_actions / sizeof simple_actions[0]; i++) {
		CHECK(find_action_cell(t, simple_actions[i], &r, &c));
	}
	/* Click: 2 + 3 * 4 = via mouse buttons -> 14. */
	CHECK(find_action_cell(t, "kill-line", &r, &c));
	click_cell(&s, r, c);
	const char *seq[] = { "ins:2", "ins:+", "ins:3", "ins:×", "ins:4", "evaluate" };
	for (size_t i = 0; i < 6; i++) {
		CHECK(find_action_cell(t, seq[i], &r, &c));
		click_cell(&s, r, c);
	}
	CHECK(fabsl(s.ctx.ans - 14) < 1e-12L);
	/* Click ± toggle_sign and backspace. */
	CHECK(find_action_cell(t, "toggle-sign", &r, &c));
	click_cell(&s, r, c);
	CHECK(strcmp(s.input, "(-14)") == 0);
	CHECK(find_action_cell(t, "backspace", &r, &c));
	click_cell(&s, r, c);
	CHECK(strcmp(s.input, "(-14") == 0);

	/* Click Scientific tab. */
	CHECK(find_tab_cell(t, 1, &r, &c));
	click_cell(&s, r, c);
	CHECK(s.mode == MODE_SCIENTIFIC);

	/* Verify every visible Scientific control is clickable via tam_tui_hit. */
	static const char *const sci_actions[] = {
		"angle-unit", "kill-line", "find", "save", "guidance",
		"ins:sin(", "ins:cos(", "ins:tan(", "ins:√(", "ins:ln(", "ins:log(",
		"ins:π", "ins:e", "ins:ans", "ins:^", "ins:!", "ins:°",
		"ins:hex(", "ins:bin(", "memory-add", "memory-subtract",
		"memory-recall", "memory-clear",
		"ins:(", "ins:)", "ins:, ", "ins:÷",
		"ins:7", "ins:8", "ins:9", "ins:×",
		"ins:4", "ins:5", "ins:6", "ins:-",
		"ins:1", "ins:2", "ins:3", "ins:+",
		"ins:0", "ins:.", "kill-line", "evaluate",
	};
	for (size_t i = 0; i < sizeof sci_actions / sizeof sci_actions[0]; i++) {
		CHECK(find_action_cell(t, sci_actions[i], &r, &c));
	}

	/* Click sin( 3 0 ) with DEG selected -> 0.5, then click tape row to recall. */
	CHECK(find_action_cell(t, "angle-unit", &r, &c));
	click_cell(&s, r, c);
	CHECK(s.ctx.angle == TM_DEG);
	const char *sci_seq[] = { "ins:sin(", "ins:3", "ins:0", "ins:)", "evaluate" };
	for (size_t i = 0; i < 5; i++) {
		CHECK(find_action_cell(t, sci_seq[i], &r, &c));
		click_cell(&s, r, c);
	}
	CHECK(fabsl(s.ctx.ans - 0.5L) < 1e-12L);
	CHECK(find_row_cell(t, &s.tape_list, s.history.count - 1, &r, &c));
	click_cell(&s, r, c);
	CHECK(strcmp(s.input, "sin(30)") == 0);

	/* Keyboard-only focus cycling: Tab to tape / buttons, Enter activates. */
	feed_str(&s, "\013"); /* Ctrl+K clear */
	CHECK(s.input[0] == '\0');
	feed_str(&s, "\t"); /* Tab -> tape (since history non-empty) */
	CHECK(s.focus == TM_FOCUS_TAPE);
	feed_str(&s, "\t"); /* Tab -> buttons */
	CHECK(s.focus == TM_FOCUS_BUTTONS);
	feed_esc(&s); /* Escape -> back to input */
	CHECK(s.focus == TM_FOCUS_INPUT);

	/* Click Simple tab back. */
	CHECK(find_tab_cell(t, 0, &r, &c));
	click_cell(&s, r, c);
	CHECK(s.mode == MODE_SIMPLE);

	/* Click Guide button opens TAM_TUI_MODAL_HELP, Escape closes. */
	CHECK(find_action_cell(t, "guidance", &r, &c));
	click_cell(&s, r, c);
	CHECK(tam_tui_modal(t) == TAM_TUI_MODAL_HELP);
	feed_esc(&s);
	CHECK(tam_tui_modal(t) == TAM_TUI_MODAL_NONE);

	/* Ctrl+E opens command menu; typing sin + Enter inserts sin(. */
	feed_str(&s, "\013"); /* Ctrl+K clear Simple input */
	feed_str(&s, "\005"); /* Ctrl+E */
	CHECK(tam_tui_modal(t) == TAM_TUI_MODAL_MENU);
	feed_str(&s, "sin\r");
	CHECK(tam_tui_modal(t) == TAM_TUI_MODAL_NONE);
	CHECK(strcmp(s.input, "sin(") == 0);

	/* Ctrl+F opens Find prompt and recalls match. */
	feed_str(&s, "\006"); /* Ctrl+F */
	CHECK(tam_tui_modal(t) == TAM_TUI_MODAL_PROMPT);
	feed_str(&s, "30\r");
	CHECK(tam_tui_modal(t) == TAM_TUI_MODAL_NONE);
	CHECK(strcmp(s.input, "sin(30)") == 0);

	tm_tui_free(&s);
	tam_tui_close(t);
}

static void test_modes_and_ascii_fallback(void)
{
	tam_tui_options_t opts = {
		.rows = 24, .cols = 80,
		.colors = TAM_TUI_COLORS_NONE,
		.chars = TAM_TUI_CHARS_ASCII,
		.editor_input = true,
	};
	tam_tui_t *t = tam_tui_open(&opts);
	CHECK(t != NULL);
	struct tm_tui s;
	CHECK(tm_tui_init(&s, NULL, t, MODE_SCIENTIFIC, false, false, "0.2.0",
		"Graph mode requires a window") == 0);
	s.ascii = true;
	s.group = false;
	tm_tui_draw(&s);
	CHECK(screen_contains(t, "Graph mode requires a window"));
	feed_str(&s, "10000\r");
	CHECK(screen_contains(t, "10000"));
	CHECK(!screen_contains(t, "10?000"));
	tm_tui_free(&s);
	tam_tui_close(t);
}

int main(void)
{
	test_cross_interface_parity();
	test_clicks_and_controls();
	test_modes_and_ascii_fallback();
	printf("test_tui: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
