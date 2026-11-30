/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Numbers to text. Whole numbers below 2^64 print every digit; other
 * values print the requested significant digits, switching to an
 * exponent outside 10^-5 .. 10^digits, as %g does. Exponents print as
 * e20, not e+20. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

static void strip_zeros(char *mant)
{
	char *dot = strchr(mant, '.');
	if (dot == NULL)
		return;
	char *end = mant + strlen(mant);
	while (end > dot + 1 && end[-1] == '0')
		*--end = '\0';
	if (end == dot + 1)
		*dot = '\0';
}

/* "1.50000e+05" -> "1.5e5" */
static void tidy_exponent(char *s)
{
	char *e = strchr(s, 'e');
	char exp[16] = "";
	if (e != NULL) {
		int n = atoi(e + 1);
		snprintf(exp, sizeof exp, "e%d", n);
		*e = '\0';
	}
	strip_zeros(s);
	strcat(s, exp);
}

static void group_digits(const char *in, char *out, size_t size)
{
	/* Thin spaces between groups of three in the whole part. */
	size_t start = in[0] == '-' ? 1 : 0;
	size_t whole = start;
	while (in[whole] >= '0' && in[whole] <= '9')
		whole++;
	size_t ndigits = whole - start, o = 0;
	for (size_t i = 0; in[i] != '\0' && o + 4 < size; i++) {
		out[o++] = in[i];
		if (i >= start && i + 1 < whole) {
			size_t left = whole - i - 1;
			if (left % 3 == 0 && ndigits > 4) {
				memcpy(out + o, "\xe2\x80\x89", 3);
				o += 3;
			}
		}
	}
	out[o] = '\0';
}

static void format_base(int64_t v, unsigned base, char *out, size_t size)
{
	char digits[72];
	size_t n = 0;
	uint64_t u = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
	do {
		digits[n++] = "0123456789ABCDEF"[u % base];
		u /= base;
	} while (u != 0);
	const char *prefix = base == 16 ? "0x" : base == 8 ? "0o" : "0b";
	size_t o = 0;
	if (v < 0 && o + 1 < size)
		out[o++] = '-';
	for (const char *p = prefix; *p != '\0' && o + 1 < size; p++)
		out[o++] = *p;
	while (n > 0 && o + 1 < size)
		out[o++] = digits[--n];
	out[o] = '\0';
}

void tm_format_num(tm_num v, int digits, unsigned base, enum tm_format fmt,
	bool group, char *out, size_t size)
{
	if (size == 0)
		return;
	if (digits < 1)
		digits = 1;
	if (digits > 18)
		digits = 18;
	if (isnan(v)) {
		snprintf(out, size, "undefined");
		return;
	}
	if (isinf(v)) {
		snprintf(out, size, v > 0 ? "infinity" : "-infinity");
		return;
	}
	if (v == 0)
		v = 0; /* no "-0" */
	if (base != 10 && v == truncl(v) && fabsl(v) < 9.2e18L) {
		format_base((int64_t)v, base, out, size);
		return;
	}
	char buf[96];
	tm_num a = fabsl(v);
	if (fmt == TM_FMT_SCI || fmt == TM_FMT_ENG) {
		if (v == 0) {
			snprintf(out, size, "0");
			return;
		}
		int e = (int)floorl(log10l(a));
		if (fmt == TM_FMT_ENG)
			e = (int)(floorl(e / 3.0L) * 3);
		tm_num m = v / powl(10, e);
		/* Rounding can carry the mantissa to 10 or 1000. */
		snprintf(buf, sizeof buf, "%.*Lf", digits - 1 - (fmt == TM_FMT_ENG ?
			(int)floorl(log10l(fabsl(m))) : 0), m);
		strip_zeros(buf);
		size_t len = strlen(buf);
		snprintf(buf + len, sizeof buf - len, "e%d", e);
	} else if (v == truncl(v) && a < 18446744073709551616.0L) {
		snprintf(buf, sizeof buf, "%.0Lf", v);
	} else {
		snprintf(buf, sizeof buf, "%.*Lg", digits, v);
		tidy_exponent(buf);
	}
	if (group && strchr(buf, 'e') == NULL)
		group_digits(buf, out, size);
	else
		snprintf(out, size, "%s", buf);
}
