/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tam-math engine: parse an expression to a tree, evaluate it in
 * long double, and format the result. It knows nothing of windows, so
 * the -e command line and the tests use it directly (arch/engine.md). */
#ifndef TMATH_H
#define TMATH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef long double tm_num;

enum tm_angle { TM_RAD, TM_DEG, TM_GRAD };

enum tm_err {
	TM_OK = 0,
	TM_ERR_SYNTAX,   /* the text is not an expression */
	TM_ERR_UNKNOWN,  /* a name with no value or function */
	TM_ERR_ARGS,     /* the wrong number of arguments */
	TM_ERR_DOMAIN,   /* not a real number: sqrt(-1), ln(0) */
	TM_ERR_DIV0,     /* division by zero */
	TM_ERR_RANGE,    /* too large: 1000!, 2^99999 */
	TM_ERR_DEPTH,    /* nested too deeply or recursive */
	TM_ERR_INTEGER,  /* an integer was needed: 2.5!, 0b1 & 1.5 */
	TM_ERR_TYPE,     /* a point or relation where a number was needed */
	TM_ERR_LIMIT     /* too many variables or functions */
};

/* Node kinds. */
enum tm_kind {
	TM_NUM, TM_VAR, TM_CALL, TM_NEG, TM_NOT,
	TM_ADD, TM_SUB, TM_MUL, TM_DIV, TM_POW, TM_MOD,
	TM_FACT, TM_PERCENT, TM_DEGREES,
	TM_AND, TM_OR, TM_XOR, TM_SHL, TM_SHR,
	TM_EQ, TM_NE, TM_LT, TM_LE, TM_GT, TM_GE,
	TM_TUPLE
};

struct tm_node {
	enum tm_kind kind;
	tm_num num;              /* TM_NUM */
	const char *name;        /* TM_VAR, TM_CALL */
	struct tm_node **args;   /* operands or call arguments */
	size_t nargs;
	unsigned base;           /* TM_NUM: 2, 8, 10 or 16 as typed */
	size_t pos;              /* byte offset in the source, for errors */
};

/* A parsed line. The tree lives in its own arena. */
struct tm_expr {
	struct tm_node *root;
	void *arena;
	char *source;
};

struct tm_error {
	enum tm_err code;
	size_t pos;          /* byte offset where it was found */
	char msg[96];
};

/* Parse src. Returns NULL and fills err on failure. A trailing '=' is
 * dropped, so "2+3=" works as on a desk calculator. */
struct tm_expr *tm_parse(const char *src, struct tm_error *err);
void tm_expr_free(struct tm_expr *e);

/* Names the evaluator binds itself while graphing: x, y, z, t, θ. */
struct tm_bind {
	const char *name;
	tm_num value;
};

#define TM_MAX_VARS 128
#define TM_MAX_FUNCS 64
#define TM_MAX_PARAMS 4

struct tm_func {
	char name[32];
	char params[TM_MAX_PARAMS][16];
	size_t nparams;
	struct tm_expr *body; /* owns the parsed definition line */
	const struct tm_node *expr;
};

enum tm_format { TM_FMT_AUTO, TM_FMT_SCI, TM_FMT_ENG };

struct tm_ctx {
	enum tm_angle angle;
	tm_num ans;
	tm_num memory;
	struct { char name[32]; tm_num value; } vars[TM_MAX_VARS];
	size_t nvars;
	struct tm_func funcs[TM_MAX_FUNCS];
	size_t nfuncs;
	uint64_t rng;
	/* Set by hex(), bin(), oct(), sci() and eng() during an
	 * evaluation; tm_eval clears them first. */
	unsigned show_base;
	enum tm_format show_format;
	int depth;
};

void tm_ctx_init(struct tm_ctx *c);
void tm_ctx_clear(struct tm_ctx *c);

/* Evaluate n with extra bindings (which hide variables of the same
 * name). Returns NaN with *err set on failure. */
tm_num tm_eval_node(const struct tm_node *n, struct tm_ctx *c,
	const struct tm_bind *binds, size_t nbinds, struct tm_error *err);

/* What a line does when you press Enter in scientific mode. */
enum tm_action {
	TM_ACT_VALUE,      /* a number: shown, and stored in ans */
	TM_ACT_ASSIGN,     /* name = expr */
	TM_ACT_DEFINE,     /* f(x) = expr */
	TM_ACT_BOOL        /* a comparison: true or false */
};

struct tm_result {
	enum tm_action action;
	tm_num value;
	char name[32];       /* ASSIGN and DEFINE */
	unsigned base;       /* 10, or the base hex()/bin()/oct() asked for */
	enum tm_format format;
	struct tm_error err;
};

/* Run one line: evaluate, assign or define. On success ans is updated
 * for values. Returns false with r->err set on failure. */
bool tm_run(struct tm_ctx *c, const char *line, struct tm_result *r);

/* Format v with up to digits significant digits (1..18). base is 2, 8,
 * 10 or 16; other bases print integers only. group puts thin spaces
 * (U+2009) between groups of three decimal digits. The result is plain
 * ASCII apart from those spaces and the minus sign, which is '-'. */
void tm_format_num(tm_num v, int digits, unsigned base, enum tm_format fmt,
	bool group, char *out, size_t size);

/* A user-readable message for err. */
const char *tm_err_text(enum tm_err e);

/* Built-in functions, for the palette and completion. */
struct tm_builtin_info {
	const char *name;
	const char *signature; /* "sin(x)" */
	const char *summary;   /* "sine" */
};
size_t tm_builtins(const struct tm_builtin_info **out);

/* True when name is a built-in function or constant. */
bool tm_is_builtin(const char *name);

/* The free variable names used in n (not bound by binds, not defined
 * in c, not constants), written to names, which holds max entries.
 * Returns how many there are. */
size_t tm_free_vars(const struct tm_node *n, const struct tm_ctx *c,
	const char **names, size_t max);

/* A deep copy of n into the arena of e (for user functions). */
#endif
