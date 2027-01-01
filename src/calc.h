/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared calculation, formatting, editing, and history core used by
 * both the tam-atom window and the libtam-tui terminal interface. */
#ifndef TM_CALC_H
#define TM_CALC_H
#include <stdbool.h>
#include <stddef.h>

#include "tmath.h"

enum mode { MODE_SIMPLE, MODE_SCIENTIFIC, MODE_GRAPH, MODE_COUNT };

/* History of calculations: expression and result per line,
 * kept in $XDG_STATE_HOME/tam-math/history. */
#define HISTORY_MAX 500
struct history_item {
	char *expr;
	char *result;   /* as shown, or the error message */
	tm_num value;
	bool error;
};
struct history {
	struct history_item items[HISTORY_MAX];
	size_t count;
	char path[512];
	bool persist;
};

void history_init(struct history *h, bool persist);
void history_free(struct history *h);
void history_add(struct history *h, const char *expr, const char *result,
	tm_num value, bool error);
void history_clear(struct history *h);
int history_save_file(const struct history *h, const char *path);

struct calc_constant {
	const char *name;
	const char *what;
};
const struct calc_constant *calc_constants(size_t *count);

/* Format a result for display (digit groups when not ascii) or plain. */
void calc_format_num(tm_num v, unsigned base, enum tm_format fmt,
	bool group, bool ascii, char *out, size_t size);
void format_display(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size);
void format_plain(tm_num v, unsigned base, enum tm_format fmt, char *out,
	size_t size);

/* Close unclosed brackets, as desk calculators do: "sin(30" works. */
void autoclose(const char *in, char *out, size_t size);
/* An expression starting with an operator continues from ans. */
void calc_with_ans(const char *text, char *out, size_t size);

const char *calc_angle_name(enum tm_angle a);
const char *calc_angle_full(enum tm_angle a);

/* UTF-8 aware single-character backspace and trailing-number sign toggle. */
void calc_backspace(char *buf);
bool calc_toggle_sign(char *buf, size_t size);

/* Simple mode preview and evaluation. */
bool calc_simple_preview(struct tm_ctx *ctx, const char *text,
	bool group, bool ascii, char *out, size_t size);
bool calc_simple_eval(struct tm_ctx *ctx, struct history *h, const char *text,
	bool group, bool ascii, char *shown, size_t shown_size,
	char *plain, size_t plain_size, char *err_msg, size_t err_size);

/* Scientific mode preview and evaluation. */
bool calc_scientific_preview(struct tm_ctx *ctx, const char *text,
	bool group, bool ascii, char *out, size_t size);
bool calc_scientific_eval(struct tm_ctx *ctx, struct history *h, const char *text,
	bool group, bool ascii, char *shown, size_t shown_size,
	char *plain, size_t plain_size, enum tm_action *act_out,
	char *err_msg, size_t err_size);

#endif
