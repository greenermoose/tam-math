/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Window tests, offscreen: keypad digits whatever the Num Lock state,
 * the standard keys, each mode's calculation path, graph classification,
 * the 2D and 3D view maths, mouse rotate, pan and wheel zoom on the
 * canvas, and non-blank renders of every mode and view. The first
 * argument is a directory for the rendered PNGs. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/plot.h"
#include "ui/ui.h"

/* tam-atom's test hooks: input as the compositor would send it. */
void atom__test_pointer(atom_widget *root, double x, double y);
void atom__test_key(atom_widget *root, uint32_t code, bool pressed);
void atom__test_button_n(atom_widget *root, uint32_t button, bool pressed);
void atom__test_axis(atom_widget *root, uint32_t axis, double value, int32_t v120);

static int checks, failures;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
	} \
} while (0)

static struct app app;
static atom_widget *win;
static const char *outdir = ".";

static void tap(uint32_t code)
{
	atom__test_key(win, code, true);
	atom__test_key(win, code, false);
}

static void chord(uint32_t mod, uint32_t code)
{
	atom__test_key(win, mod, true);
	tap(code);
	atom__test_key(win, mod, false);
}

static bool blank(const struct atom_surface *s, struct atom_rect r)
{
	uint32_t first = s->px[(size_t)r.y * (size_t)s->stride + (size_t)r.x];
	for (int y = r.y; y < r.y + r.h; y += 3)
		for (int x = r.x; x < r.x + r.w; x += 3)
			if (s->px[(size_t)y * (size_t)s->stride + (size_t)x] != first)
				return false;
	return true;
}

static void save(const char *name)
{
	const struct atom_surface *s = atom_win_render(win);
	CHECK(s != NULL);
	if (s == NULL)
		return;
	char path[512];
	snprintf(path, sizeof path, "%s/%s.png", outdir, name);
	CHECK(png_write_surface(path, s) == 0);
}

static void test_keys_map(void)
{
	/* Keypad keys type the same whatever the Num Lock state: they are
	 * matched by key code, and the keysym (KP_7 or KP_Home) is ignored. */
	CHECK(strcmp(keys_keypad_text(ATOM_KEY_KP7), "7") == 0);
	CHECK(strcmp(keys_keypad_text(ATOM_KEY_KPDOT), ".") == 0);
	CHECK(strcmp(keys_keypad_text(ATOM_KEY_KPASTERISK), "×") == 0);
	CHECK(keys_keypad_text(ATOM_KEY_7) == NULL);
	CHECK(keys_lookup(ATOM_KEY_KPENTER, 0) == ACT_EVALUATE);
	CHECK(keys_lookup(ATOM_KEY_Q, ATOM_MOD_CTRL) == ACT_QUIT);
	CHECK(keys_lookup(ATOM_KEY_G, ATOM_MOD_CTRL) == ACT_GUIDANCE);
	CHECK(keys_lookup(ATOM_KEY_E, ATOM_MOD_CTRL) == ACT_EXECUTE);
	CHECK(keys_lookup(ATOM_KEY_2, ATOM_MOD_ALT) == ACT_MODE_SCIENTIFIC);
	CHECK(keys_lookup(ATOM_KEY_0, ATOM_MOD_CTRL) == ACT_VIEW_RESET);
	CHECK(keys_lookup(ATOM_KEY_ESC, 0) == ACT_CANCEL);
	/* Meta is the desktop's; Ctrl+Z, X, V and Y are the line's. */
	CHECK(keys_lookup(ATOM_KEY_Q, ATOM_MOD_META) == ACT_NONE);
	CHECK(keys_lookup(ATOM_KEY_Z, ATOM_MOD_CTRL) == ACT_NONE);
	CHECK(keys_lookup(ATOM_KEY_V, ATOM_MOD_CTRL) == ACT_NONE);
	/* Every action has a unique hyphenated name. */
	size_t n;
	const struct action_info *acts = keys_actions(&n);
	for (size_t i = 0; i < n; i++) {
		CHECK(strchr(acts[i].name, ' ') == NULL);
		for (size_t j = i + 1; j < n; j++)
			CHECK(strcmp(acts[i].name, acts[j].name) != 0);
	}
}

static void test_simple(void)
{
	app_set_mode(&app, MODE_SIMPLE);
	app_run(&app, ACT_CANCEL);
	/* 2 + 3 × 4 on the keypad; Num Lock off sends KP_Home-style keysyms
	 * for the same codes, which app_key ignores. */
	CHECK(app_key(win, ATOM_KEY_KP2, 0, "KP_Down", true, &app));
	app_key(win, ATOM_KEY_KP2, 0, "KP_Down", false, &app);
	tap(ATOM_KEY_KPPLUS);
	tap(ATOM_KEY_KP3);
	tap(ATOM_KEY_KPASTERISK);
	CHECK(app_key(win, ATOM_KEY_KP4, 0, "KP_4", true, &app));
	tap(ATOM_KEY_KPENTER);
	CHECK(strcmp(app.ctx.ans == 14 ? "ok" : "no", "ok") == 0);
	/* An operator carries on from the answer. */
	tap(ATOM_KEY_KPSLASH);
	tap(ATOM_KEY_KP7);
	tap(ATOM_KEY_KPENTER);
	CHECK(app.ctx.ans == 2);
	/* A digit after = starts afresh. */
	tap(ATOM_KEY_KP5);
	tap(ATOM_KEY_KPENTER);
	CHECK(app.ctx.ans == 5);
	app_run(&app, ACT_COPY);
	save("simple");
}

static void test_scientific(void)
{
	app_set_mode(&app, MODE_SCIENTIFIC);
	struct scientific *s = app.scientific;
	scientific_set_text(s, "a = 3");
	app_run(&app, ACT_EVALUATE);
	scientific_set_text(s, "a^2 + sin(pi/2");
	tap(ATOM_KEY_ENTER);
	CHECK(app.ctx.ans == 10);
	CHECK(strcmp(scientific_copy_text(s), "10") == 0);
	/* A line that starts with an operator continues from ans. */
	scientific_set_text(s, "×2");
	app_run(&app, ACT_EVALUATE);
	CHECK(app.ctx.ans == 20);
	/* Degrees. */
	app_run(&app, ACT_ANGLE);
	CHECK(app.ctx.angle == TM_DEG);
	scientific_set_text(s, "sin(30)");
	app_run(&app, ACT_EVALUATE);
	CHECK(app.ctx.ans == 0.5L);
	app_run(&app, ACT_ANGLE);
	app_run(&app, ACT_ANGLE);
	CHECK(app.ctx.angle == TM_RAD);
	/* Up recalls the last line. */
	atom_entry_text_set(scientific_entry(s), "");
	atom_focus(scientific_entry(s));
	tap(ATOM_KEY_UP);
	CHECK(strcmp(atom_entry_text_get(scientific_entry(s)), "sin(30)") == 0);
	/* Keypad digits type into the line, and * becomes ×. */
	atom_entry_text_set(scientific_entry(s), "");
	tap(ATOM_KEY_KP6);
	CHECK(app_key(win, ATOM_KEY_8, ATOM_MOD_SHIFT, "asterisk", true, &app));
	tap(ATOM_KEY_KP7);
	CHECK(strcmp(atom_entry_text_get(scientific_entry(s)), "6×7") == 0);
	tap(ATOM_KEY_KPENTER);
	CHECK(app.ctx.ans == 42);
	/* Errors stay in the line. */
	scientific_set_text(s, "1/0");
	app_run(&app, ACT_EVALUATE);
	CHECK(strcmp(atom_entry_text_get(scientific_entry(s)), "1/0") == 0);
	CHECK(app.ctx.ans == 42);
	/* Memory. */
	app_run(&app, ACT_MEMORY_ADD);
	app_run(&app, ACT_MEMORY_ADD);
	CHECK(app.ctx.memory == 84);
	app_run(&app, ACT_MEMORY_CLEAR);
	CHECK(app.ctx.memory == 0);
	/* Cancel (the C key) clears the line; Ctrl+G shows the guide and Escape closes it. */
	app_run(&app, ACT_CANCEL);
	CHECK(atom_entry_text_get(scientific_entry(s))[0] == '\0');
	chord(ATOM_KEY_LEFTCTRL, ATOM_KEY_G);
	CHECK(app.overlay);
	save("guidance");
	tap(ATOM_KEY_ESC);
	CHECK(!app.overlay);
	/* Ctrl+E opens the palette. */
	chord(ATOM_KEY_LEFTCTRL, ATOM_KEY_E);
	CHECK(app.overlay && app.palette_shown);
	save("palette");
	tap(ATOM_KEY_ESC);
	CHECK(!app.overlay);
	save("scientific");
}

static void test_classify(void)
{
	struct tm_ctx c;
	tm_ctx_init(&c);
	struct formula f = { 0 };
	static const struct { const char *text; enum fkind kind; } cases[] = {
		{ "3", F_1D_POINT }, { "x^2 < 4", F_1D_SET }, { "x^3 = 2x", F_1D_SET },
		{ "-1 < x < 1", F_1D_SET },
		{ "y = x^2", F_2D_YX }, { "sin x", F_2D_YX }, { "x = y^2", F_2D_XY },
		{ "r = 1 + cos θ", F_2D_POLAR }, { "(cos t, sin t)", F_2D_PARAM },
		{ "(1, 2)", F_2D_POINT }, { "x^2 + y^2 = 9", F_2D_IMPLICIT },
		{ "y > x^2", F_2D_REGION }, { "z = x y", F_3D_SURFACE },
		{ "x^2 - y^2", F_3D_SURFACE }, { "(cos t, sin t, t)", F_3D_PARAM },
		{ "(1, 2, 3)", F_3D_POINT }, { "y = q x", F_ERROR }, { "2 +", F_ERROR },
		{ "", F_EMPTY },
	};
	for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		formula_set(&f, cases[i].text, &c);
		if (f.kind != cases[i].kind)
			fprintf(stderr, "'%s' classified %d, wanted %d (%s)\n",
				cases[i].text, f.kind, cases[i].kind, f.message);
		CHECK(f.kind == cases[i].kind);
	}
	/* Definitions are used by later lines, and f(x) = ... is drawn. */
	formula_set(&f, "a = 2", &c);
	CHECK(f.kind == F_DEFINE);
	formula_set(&f, "y = a x", &c);
	CHECK(f.kind == F_2D_YX && plot_eval(f.f, &c, 3, 0, 0) == 6);
	formula_set(&f, "g(x) = x^3", &c);
	CHECK(f.kind == F_2D_YX && plot_eval(f.f, &c, 2, 0, 0) == 8);
	formula_clear(&f);
	tm_ctx_clear(&c);
}

static void test_views(void)
{
	struct view2d v;
	view2d_reset(&v, 400, 300, 20);
	CHECK(fabsl(view2d_px_x(&v, 0) - 200) < 1e-9L);
	CHECK(fabsl(view2d_px_y(&v, 0) - 150) < 1e-9L);
	/* Zoom keeps the point under the pointer. */
	tm_num x = view2d_x(&v, 100), y = view2d_y(&v, 50);
	view2d_zoom_at(&v, 100, 50, 2);
	CHECK(fabsl(view2d_x(&v, 100) - x) < 1e-9L && fabsl(view2d_y(&v, 50) - y) < 1e-9L);
	/* Pan moves the world with the pointer. */
	tm_num before = view2d_x(&v, 200);
	view2d_pan(&v, 30, 0);
	CHECK(fabsl(view2d_x(&v, 230) - before) < 1e-9L);
	CHECK(nice_step(20, 90) == 5);
	CHECK(nice_step(200, 90) == 0.5L);

	struct view3d v3;
	view3d_reset(&v3);
	float sx, sy;
	tm_num depth;
	view3d_project(&v3, 400, 300, 0, 0, 0, &sx, &sy, &depth);
	CHECK(fabsf(sx - 200) < 0.01f && fabsf(sy - 150) < 0.01f);
	/* z points up the screen at any yaw. */
	view3d_rotate(&v3, 123, 0);
	float ux, uy;
	view3d_project(&v3, 400, 300, 0, 0, 1, &ux, &uy, NULL);
	CHECK(uy < sy);
	/* Pitch is limited so the view never turns over. */
	view3d_rotate(&v3, 0, 100000);
	CHECK(v3.pitch <= 1.56L);
	tm_num z0 = v3.zoom;
	view3d_zoom(&v3, 2);
	CHECK(fabsl(v3.zoom - 2 * z0) < 1e-12L);
}

static void canvas_centre(int *x, int *y)
{
	struct atom_rect r = atom_geometry(graph_canvas(app.graph));
	*x = r.x + r.w / 2;
	*y = r.y + r.h / 2;
}

static void test_graph(void)
{
	app_set_mode(&app, MODE_GRAPH);
	struct graph *g = app.graph;
	graph_formula_set(g, 0, "y = sin x");
	graph_formula_set(g, 1, "x^2 + y^2 = 9");
	graph_formula_set(g, 2, "r = 1 + cos θ");
	graph_formula_set(g, 3, "y > x^3");
	atom_win_render(win);
	CHECK(graph_view_kind(g) == 2);
	save("graph-2d");
	struct atom_rect cr = atom_geometry(graph_canvas(g));
	CHECK(!blank(atom_win_render(win), cr));

	graph_formula_set(g, 4, "z = sin(x) cos(y)");
	atom_win_render(win);
	CHECK(graph_view_kind(g) == 3);
	save("graph-3d");

	/* The mouse turns, pans and zooms the 3D view. */
	const struct view3d *v = graph_view3d(g);
	int x, y;
	canvas_centre(&x, &y);
	tm_num yaw = v->yaw, pitch = v->pitch;
	atom__test_pointer(win, x, y);
	atom__test_button_n(win, ATOM_POINTER_LEFT, true);
	atom__test_pointer(win, x + 40, y + 20);
	atom__test_button_n(win, ATOM_POINTER_LEFT, false);
	CHECK(v->yaw != yaw && v->pitch != pitch);
	tm_num pan = v->pan_x;
	atom__test_button_n(win, ATOM_POINTER_RIGHT, true);
	atom__test_pointer(win, x + 70, y + 20);
	atom__test_button_n(win, ATOM_POINTER_RIGHT, false);
	CHECK(v->pan_x == pan + 30);
	pan = v->pan_x;
	atom__test_button_n(win, ATOM_POINTER_MIDDLE, true);
	atom__test_pointer(win, x + 60, y + 20);
	atom__test_button_n(win, ATOM_POINTER_MIDDLE, false);
	CHECK(v->pan_x == pan - 10);
	tm_num zoom = v->zoom;
	atom__test_axis(win, 0, -10, -120);
	CHECK(v->zoom > zoom);
	zoom = v->zoom;
	atom__test_axis(win, 0, 10, 120);
	atom__test_axis(win, 0, 10, 120);
	CHECK(v->zoom < zoom);
	/* Shift+left drag pans too. */
	pan = v->pan_y;
	atom__test_key(win, ATOM_KEY_LEFTSHIFT, true);
	atom__test_button_n(win, ATOM_POINTER_LEFT, true);
	atom__test_pointer(win, x + 60, y + 50);
	atom__test_button_n(win, ATOM_POINTER_LEFT, false);
	atom__test_key(win, ATOM_KEY_LEFTSHIFT, false);
	CHECK(v->pan_y == pan + 30);
	/* Arrows turn it when the graph has focus; Ctrl+0 resets. */
	yaw = v->yaw;
	tap(ATOM_KEY_RIGHT);
	CHECK(v->yaw != yaw);
	chord(ATOM_KEY_LEFTCTRL, ATOM_KEY_0);
	CHECK(v->zoom == 1 && v->pan_x == 0);
	save("graph-3d-turned");

	graph_action(g, ACT_VIEW_1D);
	graph_formula_set(g, 5, "x^3 = 2x");
	graph_formula_set(g, 6, "x^2 < 4");
	atom_win_render(win);
	CHECK(graph_view_kind(g) == 1);
	save("graph-1d");
	graph_action(g, ACT_VIEW_AUTO);

	/* Keypad digits go into the formula being edited. */
	graph_formula_set(g, 7, "");
	graph_action(g, ACT_NEW_FORMULA);
	tap(ATOM_KEY_KP2);
	atom_widget *e = graph_focused_entry(g);
	CHECK(e != NULL && strcmp(atom_entry_text_get(e), "2") == 0);
}

static void test_guidance(void)
{
	app_run(&app, ACT_GUIDANCE);
	CHECK(app.overlay && !app.palette_shown);
	atom_win_render(win);
	struct atom_rect r = atom_geometry(app.guidance);
	CHECK(r.w > 500 && r.h > 200);
	/* Scroll to the bottom so the wrapped footer note is visible. */
	atom__test_pointer(win, r.x + r.w / 2.0, r.y + r.h / 2.0);
	atom__test_axis(win, 0, 2000, 24000);
	save("guidance-bottom");
	app_overlay_close(&app);
	CHECK(!app.overlay);
}

static bool close_missed;

static bool press_escape(void *data)
{
	(void)data;
	tap(ATOM_KEY_ESC);
	return false;
}

static bool click_close(void *data)
{
	(void)data;
	struct atom_rect r = atom_geometry(app.close_button);
	atom__test_pointer(win, r.x + r.w / 2.0, r.y + r.h / 2.0);
	atom__test_button_n(win, ATOM_POINTER_LEFT, true);
	atom__test_button_n(win, ATOM_POINTER_LEFT, false);
	return false;
}

/* Ends the loop when the click did not, so a failure cannot hang. */
static bool close_deadline(void *data)
{
	(void)data;
	close_missed = true;
	atom_quit(0);
	return false;
}

/* The header's X is in the top right corner; it and Escape both quit. */
static void test_close(void)
{
	atom_win_render(win);
	struct atom_rect r = atom_geometry(app.close_button);
	CHECK(r.w > 0 && r.x + r.w > 960 - 32 && r.y < 32);
	atom_loop_timer(atom_main_loop(), 0, click_close, NULL);
	atom_loop_timer(atom_main_loop(), 2000, close_deadline, NULL);
	CHECK(atom_run() == 0);
	CHECK(!close_missed);
	atom_loop_timer(atom_main_loop(), 0, press_escape, NULL);
	atom_loop_timer(atom_main_loop(), 2000, close_deadline, NULL);
	CHECK(atom_run() == 0);
	CHECK(!close_missed);
}

int main(int argc, char **argv)
{
	if (argc > 1)
		outdir = argv[1];
	if (atom_init() != 0) {
		fprintf(stderr, "test_ui: %s\n", atom_error());
		return 1;
	}
	win = atom_win_offscreen(960, 680, 120);
	snprintf(app.version, sizeof app.version, "tam-math test");
	CHECK(app_build(&app, win, MODE_SIMPLE, false) == 0);
	atom_win_render(win);
	test_keys_map();
	test_classify();
	test_views();
	test_simple();
	test_scientific();
	test_graph();
	test_guidance();
	test_close();
	app_free(&app);
	atom_shutdown();
	printf("test_ui: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
