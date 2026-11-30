/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tam-math: a calculator with simple, scientific and graphing modes.
 *
 *   tam-math                    open the window (scientific mode)
 *   tam-math --simple           ... in simple mode (also --graph)
 *   tam-math -e EXPR [EXPR ...] print each result and exit
 *   tam-math --graph --formula TEXT ... [--view 1d|2d|3d]
 *                               start with these formulas (or lines)
 *   tam-math --screenshot F.png [--size WxH] [--scale 120..960]
 *                               draw offscreen into a PNG and exit
 *   tam-math --exit-after MS    quit after MS milliseconds (smoke tests)
 *   tam-math --version */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

#ifndef TAM_MATH_VERSION
#define TAM_MATH_VERSION "0.0.0"
#endif

static void usage(FILE *f)
{
	fprintf(f,
		"usage: tam-math [--simple | --scientific | --graph]\n"
		"       tam-math -e EXPRESSION ...\n"
		"       tam-math --screenshot FILE.png [--size WxH] [--scale N]\n"
		"                [--formula TEXT ...] [--view 1d|2d|3d] [mode]\n"
		"       tam-math --version | --help\n"
		"Keys: Ctrl+G in the window shows them all.\n");
}

/* -e: one result per expression, as qalc and gcalccmd do. Lines run in
 * one context, so "a = 3" then "a^2" works. Exit 1 on any error. */
static int evaluate_args(int argc, char **argv, int first)
{
	struct tm_ctx ctx;
	tm_ctx_init(&ctx);
	int status = 0;
	for (int i = first; i < argc; i++) {
		struct tm_result r;
		char closed[2048];
		autoclose(argv[i], closed, sizeof closed);
		if (!tm_run(&ctx, closed, &r)) {
			fprintf(stderr, "tam-math: %s: %s\n", argv[i], r.err.msg);
			status = 1;
			continue;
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
	snprintf(a.version, sizeof a.version, "tam-math %s", TAM_MATH_VERSION);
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

int main(int argc, char **argv)
{
	long exit_after = -1;
	enum mode mode = MODE_SCIENTIFIC;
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
		} else if (strcmp(arg, "-e") == 0) {
			if (i + 1 >= argc) {
				usage(stderr);
				return 2;
			}
			return evaluate_args(argc, argv, i + 1);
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
	if (atom_init() != 0) {
		fprintf(stderr, "tam-math: %s\n", atom_error());
		return 1;
	}
	if (shot != NULL)
		return screenshot(shot, w, h, scale, mode, formulas, nformulas, view);
	atom_widget *win = atom_win_add("tam-math", "tam-math", w, h);
	if (win == NULL) {
		fprintf(stderr, "tam-math: %s\n", atom_error());
		atom_shutdown();
		return 1;
	}
	static struct app a;
	snprintf(a.version, sizeof a.version, "tam-math %s", TAM_MATH_VERSION);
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
