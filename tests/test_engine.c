/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Engine tests: parsing, precedence, functions in every angle unit,
 * errors, formatting, variables and user functions. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tmath.h"

static int checks, failures;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
	} \
} while (0)

static struct tm_ctx ctx;

/* Evaluate line and compare its formatted value. */
static void value_is(const char *line, const char *want)
{
	struct tm_result r;
	checks++;
	if (!tm_run(&ctx, line, &r)) {
		failures++;
		fprintf(stderr, "'%s': error '%s', wanted %s\n", line, r.err.msg, want);
		return;
	}
	char got[96];
	tm_format_num(r.value, 15, r.base, r.format, false, got, sizeof got);
	if (strcmp(got, want) != 0) {
		failures++;
		fprintf(stderr, "'%s' = %s, wanted %s\n", line, got, want);
	}
}

static void error_is(const char *line, enum tm_err want)
{
	struct tm_result r;
	checks++;
	bool ok = tm_run(&ctx, line, &r);
	if (ok || r.err.code != want) {
		failures++;
		fprintf(stderr, "'%s': got %s (%s), wanted error %s\n", line,
			ok ? "success" : tm_err_text(r.err.code), r.err.msg,
			tm_err_text(want));
	}
}

static void test_arithmetic(void)
{
	value_is("1+2", "3");
	value_is("2+3*4", "14");
	value_is("(2+3)*4", "20");
	value_is("2^3^2", "512");
	value_is("-2^2", "-4");
	value_is("2^-1", "0.5");
	value_is("10/4", "2.5");
	value_is("7 mod 3", "1");
	value_is("-7 mod 3", "2");
	value_is("0.1+0.2", "0.3");
	value_is("1/3", "0.333333333333333");
	value_is("2+3=", "5");
	value_is("5!", "120");
	value_is("3!!", "720");
	value_is("20!", "2432902008176640000");
	value_is("50%", "0.5");
	value_is("200+10%", "220");
	value_is("200-10%", "180");
	value_is("3²", "9");
	value_is("2³", "8");
	value_is("12 × 3 ÷ 4 − 1", "8");
	value_is("2**10", "1024");
	value_is("1e3", "1000");
	value_is("2.5e-3", "0.0025");
	value_is("1_000_000", "1000000");
	value_is(".5", "0.5");
	value_is("(-8)^(1/3)", "-2");
	value_is("|-3|+|2-5|", "6");
	value_is("√16", "4");
	value_is("∛27", "3");
	value_is("√(9)+√4", "5");
	value_is("1e300*1e300", "1e600");
}

static void test_implicit(void)
{
	value_is("2pi", "6.28318530717959");
	value_is("2π", "6.28318530717959");
	value_is("3(4+1)", "15");
	value_is("(1+1)(2+2)", "8");
	value_is("2e", "5.43656365691809");
	value_is("sin pi", "0");
	value_is("2 sin(pi/2)", "2");
	value_is("ln e", "1");
	value_is("sqrt 2 sqrt 2", "2");
	value_is("1/2 4", "2");
	error_is("2 3", TM_ERR_SYNTAX);
}

static void test_functions(void)
{
	ctx.angle = TM_RAD;
	value_is("sin(pi/6)", "0.5");
	value_is("cos(pi)", "-1");
	value_is("cos(pi/2)", "0");
	value_is("tan(pi/4)", "1");
	value_is("atan(1)*4", "3.14159265358979");
	ctx.angle = TM_DEG;
	value_is("sin(30)", "0.5");
	value_is("sin(180)", "0");
	value_is("cos(90)", "0");
	value_is("cos(60)", "0.5");
	value_is("tan(45)", "1");
	value_is("asin(1)", "90");
	value_is("sin(30°)", "0.5");
	error_is("tan(90)", TM_ERR_DOMAIN);
	ctx.angle = TM_GRAD;
	value_is("sin(100)", "1");
	value_is("acos(0)", "100");
	ctx.angle = TM_RAD;
	value_is("sin(90°)", "1");
	value_is("ln(e^2)", "2");
	value_is("log(1000)", "3");
	value_is("log(2, 8)", "3");
	value_is("log2(1024)", "10");
	value_is("exp(0)", "1");
	value_is("root(3, 64)", "4");
	value_is("root(3, -8)", "-2");
	value_is("abs(-4.5)", "4.5");
	value_is("floor(-2.5)", "-3");
	value_is("ceil(2.1)", "3");
	value_is("round(2.567, 2)", "2.57");
	value_is("gcd(12, 18)", "6");
	value_is("lcm(4, 6, 10)", "60");
	value_is("ncr(5, 2)", "10");
	value_is("nPr(5, 2)", "20");
	value_is("max(3, 9, 2)", "9");
	value_is("mean(1, 2, 3, 4)", "2.5");
	value_is("median(5, 1, 3)", "3");
	value_is("stdev(2, 4, 4, 4, 5, 5, 7, 9)", "2.1380899352994");
	value_is("hypot(3, 4)", "5");
	value_is("atan2(1, 1)*4", "3.14159265358979");
	value_is("deg(pi)", "180");
	value_is("gamma(5)", "24");
	value_is("0.5!", "0.886226925452758");
}

static void test_errors(void)
{
	error_is("1/0", TM_ERR_DIV0);
	error_is("sqrt(-1)", TM_ERR_DOMAIN);
	error_is("ln(0)", TM_ERR_DOMAIN);
	error_is("asin(2)", TM_ERR_DOMAIN);
	error_is("(-2)^0.5", TM_ERR_DOMAIN);
	error_is("2+", TM_ERR_SYNTAX);
	error_is("(1+2", TM_ERR_SYNTAX);
	error_is("1+2)", TM_ERR_SYNTAX);
	error_is("", TM_ERR_SYNTAX);
	error_is("foo", TM_ERR_UNKNOWN);
	error_is("foo(2)", TM_ERR_UNKNOWN);
	error_is("sin(1, 2)", TM_ERR_ARGS);
	error_is("2000!", TM_ERR_RANGE);
	error_is("(-3)!", TM_ERR_DOMAIN);
	error_is("1.5 & 1", TM_ERR_INTEGER);
	error_is("(1, 2)", TM_ERR_TYPE);
	error_is("pi = 3", TM_ERR_TYPE);
	error_is("$", TM_ERR_SYNTAX);
	struct tm_result r;
	CHECK(!tm_run(&ctx, "2 + * 3", &r) && r.err.pos == 4);
	/* Deep nesting is refused, not a stack overflow. */
	char deep[2048];
	memset(deep, '(', 1000);
	strcpy(deep + 1000, "1");
	CHECK(!tm_run(&ctx, deep, &r) && r.err.code == TM_ERR_DEPTH);
}

static void test_bases(void)
{
	value_is("0xff", "255");
	value_is("0b1010", "10");
	value_is("0o17", "15");
	value_is("hex(255)", "0xFF");
	value_is("bin(10)", "0b1010");
	value_is("oct(8)", "0o10");
	value_is("hex(-1)", "-0x1");
	value_is("0xf0 & 0x3c", "48");
	value_is("0xf0 or 0x0f", "255");
	value_is("5 xor 3", "6");
	value_is("1 << 10", "1024");
	value_is("256 >> 4", "16");
	value_is("~0", "-1");
	value_is("sci(123456)", "1.23456e5");
	value_is("eng(12345)", "12.345e3");
	value_is("eng(0.000123)", "123e-6");
}

static void test_vars(void)
{
	struct tm_result r;
	CHECK(tm_run(&ctx, "a = 3", &r) && r.action == TM_ACT_ASSIGN);
	value_is("a^2", "9");
	value_is("2a", "6");
	value_is("a(4)", "12");
	value_is("7*6", "42");
	value_is("ans+1", "43");
	CHECK(tm_run(&ctx, "f(x) = x^2 + 1", &r) && r.action == TM_ACT_DEFINE);
	value_is("f(3)", "10");
	value_is("f(a)", "10");
	CHECK(tm_run(&ctx, "g(x, y) = x*y + a", &r));
	value_is("g(2, 5)", "13");
	CHECK(tm_run(&ctx, "f(x) = 2x", &r));
	value_is("f(3)", "6");
	error_is("h(x) = x + q", TM_ERR_UNKNOWN);
	error_is("g(1)", TM_ERR_ARGS);
	CHECK(tm_run(&ctx, "rec(n) = rec(n)", &r));
	error_is("rec(1)", TM_ERR_DEPTH);
	CHECK(tm_run(&ctx, "1 < 2", &r) && r.action == TM_ACT_BOOL && r.value == 1);
	CHECK(tm_run(&ctx, "0 < 5 < 3", &r) && r.value == 0);
	CHECK(tm_run(&ctx, "0.1 + 0.2 = 0.3", &r) && r.action == TM_ACT_BOOL &&
		r.value == 1);
	error_is("sin = 2", TM_ERR_SYNTAX);
	error_is("x = 2", TM_ERR_TYPE);
	CHECK(tm_run(&ctx, "rand()", &r) && r.value >= 0 && r.value < 1);
	CHECK(tm_run(&ctx, "randint(1, 6)", &r) && r.value >= 1 && r.value <= 6);
}

static void test_format(void)
{
	char s[96];
	tm_format_num(1234567.5L, 15, 10, TM_FMT_AUTO, true, s, sizeof s);
	CHECK(strcmp(s, "1\xe2\x80\x89" "234\xe2\x80\x89" "567.5") == 0);
	tm_format_num(1234, 15, 10, TM_FMT_AUTO, true, s, sizeof s);
	CHECK(strcmp(s, "1234") == 0);
	tm_format_num(-0.0L, 15, 10, TM_FMT_AUTO, false, s, sizeof s);
	CHECK(strcmp(s, "0") == 0);
	tm_format_num(1e-7L, 15, 10, TM_FMT_AUTO, false, s, sizeof s);
	CHECK(strcmp(s, "1e-7") == 0);
	tm_format_num(123456789012345678.0L, 15, 10, TM_FMT_AUTO, false, s, sizeof s);
	CHECK(strcmp(s, "123456789012345678") == 0);
	tm_format_num(2.0L / 3, 6, 10, TM_FMT_AUTO, false, s, sizeof s);
	CHECK(strcmp(s, "0.666667") == 0);
	tm_format_num(NAN, 15, 10, TM_FMT_AUTO, false, s, sizeof s);
	CHECK(strcmp(s, "undefined") == 0);
	tm_format_num(999999.9999999L, 3, 10, TM_FMT_SCI, false, s, sizeof s);
	CHECK(strstr(s, "e") != NULL);
}

static void test_free_vars(void)
{
	struct tm_error err;
	struct tm_expr *e = tm_parse("y = x^2 + a + sin(t) + b(2)", &err);
	CHECK(e != NULL);
	const char *names[8];
	size_t n = tm_free_vars(e->root, &ctx, names, 8);
	/* a is defined above; y, x, t and b are free. */
	CHECK(n == 4);
	tm_expr_free(e);
}

int main(void)
{
	tm_ctx_init(&ctx);
	test_arithmetic();
	test_implicit();
	test_functions();
	test_errors();
	test_bases();
	test_vars();
	test_format();
	test_free_vars();
	tm_ctx_clear(&ctx);
	printf("test_engine: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
