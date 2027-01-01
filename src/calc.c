/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared calculation, formatting, and expression-editing helpers
 * for both the graphical window and the terminal interface. */
#include <stdio.h>
#include <string.h>

#include "calc.h"

static const struct calc_constant constants[] = {
	{ "π", "pi, 3.14159…" },
	{ "e", "Euler's number, 2.71828…" },
	{ "φ", "golden ratio, 1.61803…" },
	{ "τ", "tau, 2π" },
	{ "ans", "the last answer" },
	{ "299792458", "speed of light in m/s" },
	{ "9.80665", "standard gravity in m/s²" },
	{ "6.02214076e23", "Avogadro constant in 1/mol" },
	{ "1.380649e-23", "Boltzmann constant in J/K" },
	{ "6.62607015e-34", "Planck constant in J s" },
	{ "1.602176634e-19", "elementary charge in C" },
	{ "6.6743e-11", "gravitational constant in m³/(kg s²)" },
	{ "8.314462618", "molar gas constant in J/(mol K)" },
};

const struct calc_constant *calc_constants(size_t *count)
{
	if (count != NULL)
		*count = sizeof constants / sizeof constants[0];
	return constants;
}

void calc_format_num(tm_num v, unsigned base, enum tm_format fmt,
	bool group, bool ascii, char *out, size_t size)
{
	tm_format_num(v, 15, base, fmt, group && !ascii, out, size);
}

void format_display(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size)
{
	calc_format_num(v, base, fmt, true, false, out, size);
}

void format_plain(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size)
{
	calc_format_num(v, base, fmt, false, true, out, size);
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

void calc_with_ans(const char *text, char *out, size_t size)
{
	const char *p = text;
	while (*p == ' ')
		p++;
	static const char *const ops[] = { "+", "*", "/", "^", "×", "÷", "²", "³",
		"!", "%", "mod " };
	for (size_t i = 0; i < sizeof ops / sizeof ops[0]; i++) {
		if (strncmp(p, ops[i], strlen(ops[i])) == 0) {
			snprintf(out, size, "ans%s", p);
			return;
		}
	}
	snprintf(out, size, "%s", text);
}

const char *calc_angle_name(enum tm_angle a)
{
	return a == TM_DEG ? "DEG" : a == TM_GRAD ? "GRAD" : "RAD";
}

const char *calc_angle_full(enum tm_angle a)
{
	return a == TM_DEG ? "degrees" : a == TM_GRAD ? "grads" : "radians";
}

void calc_backspace(char *buf)
{
	size_t n = strlen(buf);
	if (n == 0)
		return;
	do
		n--;
	while (n > 0 && ((unsigned char)buf[n] & 0xc0) == 0x80);
	buf[n] = '\0';
}

bool calc_toggle_sign(char *buf, size_t size)
{
	size_t n = strlen(buf);
	if (n == 0)
		return false;
	if (n >= 3 && buf[n - 1] == ')') {
		size_t open = n - 1;
		while (open > 0 && buf[open] != '(')
			open--;
		if (buf[open] == '(' && buf[open + 1] == '-') {
			memmove(buf + open, buf + open + 2, n - open - 2);
			buf[n - 3] = '\0';
			return true;
		}
	}
	size_t start = n;
	while (start > 0 && ((buf[start - 1] >= '0' && buf[start - 1] <= '9') ||
	    buf[start - 1] == '.'))
		start--;
	if (start == n || n + 4 >= size)
		return false;
	char tail[520];
	snprintf(tail, sizeof tail, "(-%s)", buf + start);
	if (start + strlen(tail) >= size)
		return false;
	snprintf(buf + start, size - start, "%s", tail);
	return true;
}

bool calc_simple_preview(struct tm_ctx *ctx, const char *text,
	bool group, bool ascii, char *out, size_t size)
{
	if (out == NULL || size == 0)
		return false;
	out[0] = '\0';
	if (text == NULL || text[0] == '\0') {
		snprintf(out, size, "0");
		return true;
	}
	char closed[512];
	autoclose(text, closed, sizeof closed);
	struct tm_error err = { 0 };
	struct tm_expr *e = tm_parse(closed, &err);
	if (e == NULL)
		return false;
	tm_num v = tm_eval_node(e->root, ctx, NULL, 0, &err);
	tm_expr_free(e);
	if (err.code != TM_OK)
		return false;
	calc_format_num(v, 10, TM_FMT_AUTO, group, ascii, out, size);
	return true;
}

bool calc_simple_eval(struct tm_ctx *ctx, struct history *h, const char *text,
	bool group, bool ascii, char *shown, size_t shown_size,
	char *plain, size_t plain_size, char *err_msg, size_t err_size)
{
	if (shown && shown_size > 0) shown[0] = '\0';
	if (plain && plain_size > 0) plain[0] = '\0';
	if (err_msg && err_size > 0) err_msg[0] = '\0';
	if (text == NULL || text[0] == '\0')
		return false;
	char closed[512];
	autoclose(text, closed, sizeof closed);
	struct tm_result r;
	if (!tm_run(ctx, closed, &r) || r.action != TM_ACT_VALUE) {
		if (err_msg && err_size > 0)
			snprintf(err_msg, err_size, "%s",
				r.err.code != TM_OK ? r.err.msg : "Not a calculation");
		return false;
	}
	char sbuf[96], pbuf[96];
	calc_format_num(r.value, 10, TM_FMT_AUTO, group, ascii, sbuf, sizeof sbuf);
	format_plain(r.value, 10, TM_FMT_AUTO, pbuf, sizeof pbuf);
	if (h != NULL)
		history_add(h, closed, pbuf, r.value, false);
	if (shown && shown_size > 0)
		snprintf(shown, shown_size, "%s", sbuf);
	if (plain && plain_size > 0)
		snprintf(plain, plain_size, "%s", pbuf);
	return true;
}

bool calc_scientific_preview(struct tm_ctx *ctx, const char *text,
	bool group, bool ascii, char *out, size_t size)
{
	if (out == NULL || size == 0)
		return false;
	out[0] = '\0';
	if (text == NULL || text[0] == '\0')
		return false;
	char closed[1024], full[1100];
	autoclose(text, closed, sizeof closed);
	calc_with_ans(closed, full, sizeof full);
	struct tm_error err = { 0 };
	struct tm_expr *e = tm_parse(full, &err);
	if (e == NULL)
		return false;
	const struct tm_node *n = e->root;
	if (n->kind == TM_EQ && n->args[0]->kind == TM_CALL) {
		snprintf(out, size, "defines %s", n->args[0]->name);
	} else {
		const struct tm_node *value = n;
		if (n->kind == TM_EQ && n->args[0]->kind == TM_VAR)
			value = n->args[1];
		unsigned saved_base = ctx->show_base;
		enum tm_format saved_fmt = ctx->show_format;
		ctx->show_base = 0;
		ctx->show_format = TM_FMT_AUTO;
		tm_num v = tm_eval_node(value, ctx, NULL, 0, &err);
		if (err.code == TM_OK) {
			char num[96];
			bool rel = value->kind >= TM_EQ && value->kind <= TM_GE;
			if (rel)
				snprintf(num, sizeof num, "%s", v != 0 ? "true" : "false");
			else
				calc_format_num(v, ctx->show_base ? ctx->show_base : 10,
					ctx->show_format, group, ascii, num, sizeof num);
			snprintf(out, size, "= %s", num);
		}
		ctx->show_base = saved_base;
		ctx->show_format = saved_fmt;
	}
	tm_expr_free(e);
	return out[0] != '\0';
}

bool calc_scientific_eval(struct tm_ctx *ctx, struct history *h, const char *text,
	bool group, bool ascii, char *shown, size_t shown_size,
	char *plain, size_t plain_size, enum tm_action *act_out,
	char *err_msg, size_t err_size)
{
	if (shown && shown_size > 0) shown[0] = '\0';
	if (plain && plain_size > 0) plain[0] = '\0';
	if (err_msg && err_size > 0) err_msg[0] = '\0';
	if (text == NULL || text[0] == '\0')
		return false;
	char closed[1024], full[1100];
	autoclose(text, closed, sizeof closed);
	calc_with_ans(closed, full, sizeof full);
	struct tm_result r;
	if (!tm_run(ctx, full, &r)) {
		if (err_msg && err_size > 0)
			snprintf(err_msg, err_size, "%s", r.err.msg);
		return false;
	}
	if (act_out != NULL)
		*act_out = r.action;
	char sbuf[128], pbuf[128];
	switch (r.action) {
	case TM_ACT_DEFINE:
		snprintf(sbuf, sizeof sbuf, "%s is defined", r.name);
		pbuf[0] = '\0';
		break;
	case TM_ACT_BOOL:
		snprintf(sbuf, sizeof sbuf, "%s", r.value != 0 ? "true" : "false");
		snprintf(pbuf, sizeof pbuf, "%s", sbuf);
		break;
	case TM_ACT_ASSIGN: {
		char num[80];
		calc_format_num(r.value, 10, TM_FMT_AUTO, group, ascii, num, sizeof num);
		snprintf(sbuf, sizeof sbuf, "%s = %s", r.name, num);
		format_plain(r.value, 10, TM_FMT_AUTO, pbuf, sizeof pbuf);
		break;
	}
	default:
		calc_format_num(r.value, r.base, r.format, group, ascii, sbuf, sizeof sbuf);
		format_plain(r.value, r.base, r.format, pbuf, sizeof pbuf);
		break;
	}
	if (h != NULL)
		history_add(h, full, sbuf, r.value, false);
	if (shown && shown_size > 0)
		snprintf(shown, shown_size, "%s", sbuf);
	if (plain && plain_size > 0)
		snprintf(plain, plain_size, "%s", pbuf);
	return true;
}
