/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tam-math: a calculator with simple, scientific and graphing modes.
 *
 *   tam-math                    open the window (or terminal when away from the desktop)
 *   tam-math --tui              open in the terminal (simple or scientific)
 *   tam-math --gui              open the window
 *   tam-math --scientific       ... in scientific mode (also --graph)
 *   tam-math -e EXPR [EXPR ...] print each result and exit
 *   tam-math --binds            print terminal keybindings and exit
 *   tam-math --graph --formula TEXT ... [--view 1d|2d|3d]
 *                               start with these formulas (or lines)
 *   tam-math --screenshot F.png [--size WxH] [--scale 120..960]
 *                               draw offscreen into a PNG and exit
 *   tam-math --exit-after MS    quit after MS milliseconds (smoke tests)
 *   tam-math --version */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <tam.h>
#include <tam_ui.h>
#include <tam_uni.h>

#include "binds.h"
#include "tui.h"
#include "ui/plot.h"
#include "ui/ui.h"

#ifndef TAM_MATH_VERSION
#define TAM_MATH_VERSION "0.0.0"
#endif

static void usage(FILE *f)
{
	fprintf(f,
		"usage: tam-math [--tui | --gui] [--simple | --scientific | --graph]\n"
		"       tam-math -e EXPRESSION ...\n"
		"       tam-math --binds\n"
		"       tam-math --screenshot FILE.png [--size WxH] [--scale N]\n"
		"                [--formula TEXT ...] [--view 1d|2d|3d] [mode]\n"
		"       tam-math --version | --help\n"
		"Keys: Ctrl+G shows them all.\n");
}

static int eval_line(struct tm_ctx *ctx, const char *expr)
{
	struct tm_result r;
	char closed[2048];
	autoclose(expr, closed, sizeof closed);
	if (!tm_run(ctx, closed, &r)) {
		fprintf(stderr, "tam-math: %s: %s\n", expr, r.err.msg);
		return 1;
	}
	char buf[128];
	switch (r.action) {
	case TM_ACT_DEFINE:
		printf("%s defined\n", r.name);
		break;
	case TM_ACT_BOOL:
		printf("%s\n", r.value != 0 ? "true" : "false");
		break;
	case TM_ACT_ASSIGN:
		format_plain(r.value, 10, TM_FMT_AUTO, buf, sizeof buf);
		printf("%s = %s\n", r.name, buf);
		break;
	default:
		format_plain(r.value, r.base, r.format, buf, sizeof buf);
		printf("%s\n", buf);
		break;
	}
	return 0;
}

/* -e: one result per expression, as qalc and gcalccmd do. Lines run in
 * one context, so "a = 3" then "a^2" works. Exit 1 on any error. */
static int evaluate_args(int argc, char **argv, int first)
{
	struct tm_ctx ctx;
	tm_ctx_init(&ctx);
	int status = 0;
	for (int i = first; i < argc; i++)
		if (eval_line(&ctx, argv[i]) != 0)
			status = 1;
	tm_ctx_clear(&ctx);
	return status;
}

static int evaluate_stdin(void)
{
	struct tm_ctx ctx;
	tm_ctx_init(&ctx);
	int status = 0;
	char line[2048];
	while (fgets(line, sizeof line, stdin) != NULL) {
		line[strcspn(line, "\r\n")] = '\0';
		const char *p = line;
		while (*p == ' ' || *p == '\t')
			p++;
		if (*p == '\0')
			continue;
		if (eval_line(&ctx, p) != 0)
			status = 1;
	}
	tm_ctx_clear(&ctx);
	return status;
}

static void apply(struct app *a, enum mode mode, const char **formulas,
	int nformulas, const char *view)
{
	for (int i = 0; i < nformulas; i++) {
		if (mode == MODE_GRAPH)
			graph_formula_set(a->graph, (size_t)i, formulas[i]);
		else if (mode == MODE_SCIENTIFIC) {
			scientific_set_text(a->scientific, formulas[i]);
			app_run(a, ACT_EVALUATE);
		} else {
			app_insert(a, formulas[i]);
		}
	}
	if (view != NULL) {
		enum action act = strcmp(view, "1d") == 0 ? ACT_VIEW_1D :
			strcmp(view, "3d") == 0 ? ACT_VIEW_3D : ACT_VIEW_2D;
		graph_action(a->graph, act);
	}
}

static int screenshot(const char *path, int w, int h, unsigned scale,
	enum mode mode, const char **formulas, int nformulas, const char *view)
{
	atom_widget *win = atom_win_offscreen(w, h, scale);
	if (win == NULL) {
		fprintf(stderr, "tam-math: cannot make an offscreen window\n");
		return 1;
	}
	static struct app a;
	snprintf(a.version, sizeof a.version, "%s", TAM_MATH_VERSION);
	if (app_build(&a, win, mode, false) != 0) {
		fprintf(stderr, "tam-math: cannot build the window\n");
		return 1;
	}
	apply(&a, mode, formulas, nformulas, view);
	atom_win_render(win);
	const struct atom_surface *s = atom_win_render(win);
	int rc = s != NULL ? png_write_surface(path, s) : -1;
	if (rc != 0)
		fprintf(stderr, "tam-math: cannot write %s\n", path);
	app_free(&a);
	atom_shutdown();
	return rc != 0;
}

static bool quit_timer(void *data)
{
	(void)data;
	atom_quit(0);
	return false;
}

static int run_tui_mode(enum mode mode)
{
	const char *notice = NULL;
	if (mode == MODE_GRAPH) {
		mode = MODE_SCIENTIFIC;
		notice = "Graph mode requires a window";
	}
	return tm_math_tui(mode, true, TAM_MATH_VERSION, notice);
}

int main(int argc, char **argv)
{
	long exit_after = -1;
	enum mode mode = MODE_SIMPLE;
	tam_ui_t ui_ask = TAM_UI_AUTO;
	const char *shot = NULL, *view = NULL;
	const char *formulas[16];
	int nformulas = 0, w = 900, h = 640;
	unsigned scale = 120;
	for (int i = 1; i < argc; i++) {
		const char *arg = argv[i];
		if (strcmp(arg, "--version") == 0 || strcmp(arg, "-v") == 0) {
			printf("tam-math %s\n", TAM_MATH_VERSION);
			return 0;
		} else if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
			usage(stdout);
			return 0;
		} else if (strcmp(arg, "--binds") == 0) {
			return tm_binds_print(stdout) == 0 ? 0 : 1;
		} else if (strcmp(arg, "-e") == 0) {
			if (i + 1 >= argc) {
				usage(stderr);
				return 2;
			}
			return evaluate_args(argc, argv, i + 1);
		} else if (tam_ui_option(arg, &ui_ask)) {
			/* --tui or --gui stored in ui_ask */
		} else if (strcmp(arg, "--simple") == 0) {
			mode = MODE_SIMPLE;
		} else if (strcmp(arg, "--scientific") == 0) {
			mode = MODE_SCIENTIFIC;
		} else if (strcmp(arg, "--graph") == 0) {
			mode = MODE_GRAPH;
		} else if (strcmp(arg, "--screenshot") == 0 && i + 1 < argc) {
			shot = argv[++i];
		} else if (strcmp(arg, "--size") == 0 && i + 1 < argc) {
			if (sscanf(argv[++i], "%dx%d", &w, &h) != 2 || w < 200 || h < 200) {
				usage(stderr);
				return 2;
			}
		} else if (strcmp(arg, "--scale") == 0 && i + 1 < argc) {
			scale = (unsigned)strtoul(argv[++i], NULL, 10);
		} else if (strcmp(arg, "--formula") == 0 && i + 1 < argc) {
			if (nformulas < 16)
				formulas[nformulas++] = argv[++i];
			else
				i++;
		} else if (strcmp(arg, "--exit-after") == 0 && i + 1 < argc) {
			exit_after = strtol(argv[++i], NULL, 10);
		} else if (strcmp(arg, "--view") == 0 && i + 1 < argc) {
			view = argv[++i];
		} else {
			usage(stderr);
			return 2;
		}
	}

	(void)tam_locale_init();

	if (shot != NULL) {
		if (atom_init() != 0) {
			fprintf(stderr, "tam-math: %s\n", atom_error());
			return 1;
		}
		return screenshot(shot, w, h, scale, mode, formulas, nformulas, view);
	}

	bool in_tty = isatty(STDIN_FILENO) != 0;
	bool out_tty = isatty(STDOUT_FILENO) != 0;
	char problem[256] = "";
	const tam_ui_where_t where = {
		.program = "tam-math",
		.ask = ui_ask,
		.in_tty = in_tty,
		.out_tty = out_tty,
	};
	tam_ui_t chosen = tam_ui_choose(&where, NULL, problem, sizeof problem);
	if (problem[0] != '\0')
		fprintf(stderr, "tam-math: %s\n", problem);

	if (chosen == TAM_UI_PLAIN) {
		if (ui_ask == TAM_UI_TUI) {
			fprintf(stderr, "tam-math: terminal mode needs an interactive terminal\n");
			return 1;
		}
		if (!in_tty)
			return evaluate_stdin();
		fprintf(stderr, "tam-math: stdout is not a terminal; use -e EXPR or --gui\n");
		return 1;
	}

	if (chosen == TAM_UI_TUI)
		return run_tui_mode(mode);

	if (atom_init() != 0) {
		if (in_tty && out_tty) {
			fprintf(stderr, "tam-math: no window (%s); using terminal mode\n",
				atom_error());
			return run_tui_mode(mode);
		}
		fprintf(stderr, "tam-math: %s\n", atom_error());
		return 1;
	}
	atom_widget *win = atom_win_add("tam-math", "tam-math", w, h);
	if (win == NULL) {
		const char *err = atom_error();
		atom_shutdown();
		if (in_tty && out_tty) {
			fprintf(stderr, "tam-math: no window (%s); using terminal mode\n", err);
			return run_tui_mode(mode);
		}
		fprintf(stderr, "tam-math: %s\n", err);
		return 1;
	}
	(void)tam_ui_pass_on(TAM_UI_GUI);
	static struct app a;
	snprintf(a.version, sizeof a.version, "%s", TAM_MATH_VERSION);
	if (app_build(&a, win, mode, true) != 0) {
		fprintf(stderr, "tam-math: cannot build the window\n");
		atom_shutdown();
		return 1;
	}
	apply(&a, mode, formulas, nformulas, view);
	if (exit_after >= 0)
		atom_loop_timer(atom_main_loop(), (uint64_t)exit_after, quit_timer, NULL);
	int code = atom_run();
	app_free(&a);
	atom_shutdown();
	return code;
}
