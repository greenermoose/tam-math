/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Built-in functions and constants. Each function has one row in the
 * table below: its name, how many arguments it takes, a signature and a
 * summary for the palette. Aliases share an id. */
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

#define PI_L 3.141592653589793238462643383279502884L
#define E_L 2.718281828459045235360287471352662498L
#define PHI_L 1.618033988749894848204586834365638118L

enum {
	F_SIN, F_COS, F_TAN, F_COT, F_SEC, F_CSC,
	F_ASIN, F_ACOS, F_ATAN, F_ACOT, F_ATAN2,
	F_SINH, F_COSH, F_TANH, F_ASINH, F_ACOSH, F_ATANH,
	F_SQRT, F_CBRT, F_ROOT, F_EXP, F_LN, F_LOG, F_LOG2, F_LOG10,
	F_ABS, F_SIGN, F_FLOOR, F_CEIL, F_ROUND, F_TRUNC, F_FRAC,
	F_MOD, F_GCD, F_LCM, F_FACT, F_GAMMA, F_LGAMMA, F_NCR, F_NPR,
	F_MIN, F_MAX, F_HYPOT, F_SUM, F_PROD, F_MEAN, F_MEDIAN, F_VAR,
	F_STDEV, F_RAND, F_RANDINT, F_DEG, F_RAD, F_ERF, F_ERFC,
	F_HEX, F_BIN, F_OCT, F_DEC, F_SCI, F_ENG
};

static const struct tm_builtin table[] = {
	{ "sin", 1, 1, F_SIN }, { "cos", 1, 1, F_COS }, { "tan", 1, 1, F_TAN },
	{ "cot", 1, 1, F_COT }, { "sec", 1, 1, F_SEC }, { "csc", 1, 1, F_CSC },
	{ "asin", 1, 1, F_ASIN }, { "arcsin", 1, 1, F_ASIN },
	{ "acos", 1, 1, F_ACOS }, { "arccos", 1, 1, F_ACOS },
	{ "atan", 1, 1, F_ATAN }, { "arctan", 1, 1, F_ATAN },
	{ "acot", 1, 1, F_ACOT }, { "atan2", 2, 2, F_ATAN2 },
	{ "sinh", 1, 1, F_SINH }, { "cosh", 1, 1, F_COSH }, { "tanh", 1, 1, F_TANH },
	{ "asinh", 1, 1, F_ASINH }, { "arsinh", 1, 1, F_ASINH },
	{ "acosh", 1, 1, F_ACOSH }, { "arcosh", 1, 1, F_ACOSH },
	{ "atanh", 1, 1, F_ATANH }, { "artanh", 1, 1, F_ATANH },
	{ "sqrt", 1, 1, F_SQRT }, { "cbrt", 1, 1, F_CBRT }, { "root", 2, 2, F_ROOT },
	{ "exp", 1, 1, F_EXP }, { "ln", 1, 1, F_LN }, { "log", 1, 2, F_LOG },
	{ "log2", 1, 1, F_LOG2 }, { "log10", 1, 1, F_LOG10 },
	{ "abs", 1, 1, F_ABS }, { "sign", 1, 1, F_SIGN }, { "sgn", 1, 1, F_SIGN },
	{ "floor", 1, 1, F_FLOOR }, { "ceil", 1, 1, F_CEIL },
	{ "round", 1, 2, F_ROUND }, { "trunc", 1, 1, F_TRUNC }, { "int", 1, 1, F_TRUNC },
	{ "frac", 1, 1, F_FRAC }, { "mod", 2, 2, F_MOD },
	{ "gcd", 2, -1, F_GCD }, { "lcm", 2, -1, F_LCM },
	{ "fact", 1, 1, F_FACT }, { "gamma", 1, 1, F_GAMMA }, { "lgamma", 1, 1, F_LGAMMA },
	{ "ncr", 2, 2, F_NCR }, { "nCr", 2, 2, F_NCR }, { "binom", 2, 2, F_NCR },
	{ "npr", 2, 2, F_NPR }, { "nPr", 2, 2, F_NPR },
	{ "min", 1, -1, F_MIN }, { "max", 1, -1, F_MAX }, { "hypot", 1, -1, F_HYPOT },
	{ "sum", 1, -1, F_SUM }, { "prod", 1, -1, F_PROD },
	{ "mean", 1, -1, F_MEAN }, { "avg", 1, -1, F_MEAN },
	{ "median", 1, -1, F_MEDIAN }, { "var", 2, -1, F_VAR },
	{ "stdev", 2, -1, F_STDEV }, { "rand", 0, 0, F_RAND },
	{ "randint", 2, 2, F_RANDINT },
	{ "deg", 1, 1, F_DEG }, { "rad", 1, 1, F_RAD },
	{ "erf", 1, 1, F_ERF }, { "erfc", 1, 1, F_ERFC },
	{ "hex", 1, 1, F_HEX }, { "bin", 1, 1, F_BIN }, { "oct", 1, 1, F_OCT },
	{ "dec", 1, 1, F_DEC }, { "sci", 1, 1, F_SCI }, { "eng", 1, 1, F_ENG },
};

static const struct tm_builtin_info infos[] = {
	{ "sin", "sin(x)", "sine (in the angle unit)" },
	{ "cos", "cos(x)", "cosine" },
	{ "tan", "tan(x)", "tangent" },
	{ "cot", "cot(x)", "cotangent, 1/tan" },
	{ "sec", "sec(x)", "secant, 1/cos" },
	{ "csc", "csc(x)", "cosecant, 1/sin" },
	{ "asin", "asin(x)", "inverse sine (also arcsin)" },
	{ "acos", "acos(x)", "inverse cosine (also arccos)" },
	{ "atan", "atan(x)", "inverse tangent (also arctan)" },
	{ "acot", "acot(x)", "inverse cotangent" },
	{ "atan2", "atan2(y, x)", "angle of the point (x, y)" },
	{ "sinh", "sinh(x)", "hyperbolic sine" },
	{ "cosh", "cosh(x)", "hyperbolic cosine" },
	{ "tanh", "tanh(x)", "hyperbolic tangent" },
	{ "asinh", "asinh(x)", "inverse hyperbolic sine" },
	{ "acosh", "acosh(x)", "inverse hyperbolic cosine" },
	{ "atanh", "atanh(x)", "inverse hyperbolic tangent" },
	{ "sqrt", "sqrt(x)", "square root, also √x" },
	{ "cbrt", "cbrt(x)", "cube root, also ∛x" },
	{ "root", "root(n, x)", "n-th root of x" },
	{ "exp", "exp(x)", "e to the power x" },
	{ "ln", "ln(x)", "natural logarithm" },
	{ "log", "log(x) or log(b, x)", "logarithm base 10, or base b" },
	{ "log2", "log2(x)", "logarithm base 2" },
	{ "log10", "log10(x)", "logarithm base 10" },
	{ "abs", "abs(x)", "absolute value, also |x|" },
	{ "sign", "sign(x)", "-1, 0 or 1" },
	{ "floor", "floor(x)", "round down" },
	{ "ceil", "ceil(x)", "round up" },
	{ "round", "round(x) or round(x, n)", "round, to n decimals" },
	{ "trunc", "trunc(x)", "drop the fraction (also int)" },
	{ "frac", "frac(x)", "the fraction part" },
	{ "mod", "mod(a, b)", "remainder, with b's sign; also a mod b" },
	{ "gcd", "gcd(a, b, ...)", "greatest common divisor" },
	{ "lcm", "lcm(a, b, ...)", "least common multiple" },
	{ "fact", "fact(n)", "factorial, also n!" },
	{ "gamma", "gamma(x)", "gamma function" },
	{ "lgamma", "lgamma(x)", "log of the gamma function" },
	{ "ncr", "ncr(n, k)", "combinations, n choose k (also nCr)" },
	{ "npr", "npr(n, k)", "permutations (also nPr)" },
	{ "min", "min(a, b, ...)", "smallest" },
	{ "max", "max(a, b, ...)", "largest" },
	{ "hypot", "hypot(a, b, ...)", "length: square root of the sum of squares" },
	{ "sum", "sum(a, b, ...)", "total" },
	{ "prod", "prod(a, b, ...)", "product" },
	{ "mean", "mean(a, b, ...)", "average (also avg)" },
	{ "median", "median(a, b, ...)", "middle value" },
	{ "var", "var(a, b, ...)", "sample variance" },
	{ "stdev", "stdev(a, b, ...)", "sample standard deviation" },
	{ "rand", "rand()", "random number from 0 to 1" },
	{ "randint", "randint(a, b)", "random whole number from a to b" },
	{ "deg", "deg(x)", "radians to degrees" },
	{ "rad", "rad(x)", "degrees to radians" },
	{ "erf", "erf(x)", "error function" },
	{ "erfc", "erfc(x)", "complementary error function" },
	{ "hex", "hex(x)", "show this result in hexadecimal" },
	{ "bin", "bin(x)", "show this result in binary" },
	{ "oct", "oct(x)", "show this result in octal" },
	{ "dec", "dec(x)", "show this result in decimal" },
	{ "sci", "sci(x)", "show this result in scientific notation" },
	{ "eng", "eng(x)", "show this result in engineering notation" },
};

static const struct {
	const char *name;
	tm_num value;
} constants[] = {
	{ "pi", PI_L }, { "π", PI_L }, { "e", E_L },
	{ "phi", PHI_L }, { "φ", PHI_L }, { "tau", 2 * PI_L }, { "τ", 2 * PI_L },
};

const struct tm_builtin *tm_builtin_find(const char *name)
{
	for (size_t i = 0; i < sizeof table / sizeof table[0]; i++)
		if (strcmp(table[i].name, name) == 0)
			return &table[i];
	return NULL;
}

bool tm_constant_find(const char *name, tm_num *value)
{
	for (size_t i = 0; i < sizeof constants / sizeof constants[0]; i++) {
		if (strcmp(constants[i].name, name) == 0) {
			*value = constants[i].value;
			return true;
		}
	}
	return false;
}

bool tm_is_builtin(const char *name)
{
	tm_num v;
	return tm_builtin_find(name) != NULL || tm_constant_find(name, &v);
}

size_t tm_builtins(const struct tm_builtin_info **out)
{
	*out = infos;
	return sizeof infos / sizeof infos[0];
}

static tm_num to_radians(tm_num x, enum tm_angle a)
{
	switch (a) {
	case TM_DEG: return x * PI_L / 180;
	case TM_GRAD: return x * PI_L / 200;
	default: return x;
	}
}

static tm_num from_radians(tm_num x, enum tm_angle a)
{
	switch (a) {
	case TM_DEG: return x * 180 / PI_L;
	case TM_GRAD: return x * 200 / PI_L;
	default: return x;
	}
}

/* In degree and grad modes, angles that are whole multiples of 30
 * degrees where the sine is 0, ±1/2 or ±1 give those values exactly. In
 * radian mode a result within rounding error of zero is zero, so sin(π)
 * is 0, not 5e-20. */
static bool exact_sin_deg(tm_num deg, tm_num *out)
{
	if (!isfinite(deg) || deg != truncl(deg))
		return false;
	tm_num r = fmodl(deg, 360);
	if (r < 0)
		r += 360;
	if (fmodl(r, 30) != 0)
		return false;
	switch ((int)(r / 30)) {
	case 0: case 6: *out = 0; return true;
	case 1: case 5: *out = 0.5L; return true;
	case 3: *out = 1; return true;
	case 7: case 11: *out = -0.5L; return true;
	case 9: *out = -1; return true;
	default: return false;
	}
}

static tm_num in_degrees(tm_num x, enum tm_angle a)
{
	return a == TM_DEG ? x : x * 9 / 10;
}

static tm_num exact_sin(tm_num x, enum tm_angle a)
{
	tm_num v;
	if (a != TM_RAD && exact_sin_deg(in_degrees(x, a), &v))
		return v;
	tm_num rad = to_radians(x, a);
	v = sinl(rad);
	return fabsl(v) <= 4 * fabsl(rad) * LDBL_EPSILON ? 0 : v;
}

static tm_num exact_cos(tm_num x, enum tm_angle a)
{
	tm_num v;
	if (a != TM_RAD && exact_sin_deg(in_degrees(x, a) + 90, &v))
		return v;
	tm_num rad = to_radians(x, a);
	v = cosl(rad);
	return fabsl(v) <= 4 * fabsl(rad) * LDBL_EPSILON ? 0 : v;
}

static tm_num domain(struct tm_error *err, const char *msg)
{
	tm_set_err(err, TM_ERR_DOMAIN, 0, "%s", msg);
	return NAN;
}

static bool whole(tm_num v)
{
	return isfinite(v) && v == truncl(v);
}

static tm_num gcd2(tm_num a, tm_num b)
{
	a = fabsl(a);
	b = fabsl(b);
	while (b != 0) {
		tm_num t = fmodl(a, b);
		a = b;
		b = t;
	}
	return a;
}

static int cmp_num(const void *a, const void *b)
{
	tm_num x = *(const tm_num *)a, y = *(const tm_num *)b;
	return (x > y) - (x < y);
}

static uint64_t next_random(struct tm_ctx *c)
{
	/* xorshift64* */
	uint64_t x = c->rng;
	x ^= x >> 12;
	x ^= x << 25;
	x ^= x >> 27;
	c->rng = x;
	return x * 0x2545F4914F6CDD1DULL;
}

static tm_num variance(const tm_num *a, size_t n)
{
	tm_num mean = 0;
	for (size_t i = 0; i < n; i++)
		mean += a[i];
	mean /= n;
	tm_num s = 0;
	for (size_t i = 0; i < n; i++)
		s += (a[i] - mean) * (a[i] - mean);
	return s / (n - 1);
}

tm_num tm_call_builtin(int id, const tm_num *a, size_t n, struct tm_ctx *c,
	struct tm_error *err)
{
	tm_num x = n > 0 ? a[0] : 0, s, cs;
	switch (id) {
	case F_SIN: return exact_sin(x, c->angle);
	case F_COS: return exact_cos(x, c->angle);
	case F_TAN:
		s = exact_sin(x, c->angle);
		cs = exact_cos(x, c->angle);
		if (cs == 0)
			return domain(err, "tan is undefined here");
		return s / cs;
	case F_COT:
		s = exact_sin(x, c->angle);
		if (s == 0)
			return domain(err, "cot is undefined here");
		return exact_cos(x, c->angle) / s;
	case F_SEC:
		cs = exact_cos(x, c->angle);
		if (cs == 0)
			return domain(err, "sec is undefined here");
		return 1 / cs;
	case F_CSC:
		s = exact_sin(x, c->angle);
		if (s == 0)
			return domain(err, "csc is undefined here");
		return 1 / s;
	case F_ASIN:
		if (x < -1 || x > 1)
			return domain(err, "asin needs a value from -1 to 1");
		return from_radians(asinl(x), c->angle);
	case F_ACOS:
		if (x < -1 || x > 1)
			return domain(err, "acos needs a value from -1 to 1");
		return from_radians(acosl(x), c->angle);
	case F_ATAN: return from_radians(atanl(x), c->angle);
	case F_ACOT:
		return from_radians(x == 0 ? PI_L / 2 : atanl(1 / x), c->angle);
	case F_ATAN2:
		if (a[0] == 0 && a[1] == 0)
			return domain(err, "atan2(0, 0) has no angle");
		return from_radians(atan2l(a[0], a[1]), c->angle);
	case F_SINH: return sinhl(x);
	case F_COSH: return coshl(x);
	case F_TANH: return tanhl(x);
	case F_ASINH: return asinhl(x);
	case F_ACOSH:
		if (x < 1)
			return domain(err, "acosh needs a value of 1 or more");
		return acoshl(x);
	case F_ATANH:
		if (x <= -1 || x >= 1)
			return domain(err, "atanh needs a value between -1 and 1");
		return atanhl(x);
	case F_SQRT:
		if (x < 0)
			return domain(err, "no real square root of a negative number");
		return sqrtl(x);
	case F_CBRT: return cbrtl(x);
	case F_ROOT: {
		tm_num k = a[0];
		x = a[1];
		if (k == 0)
			return domain(err, "the 0th root is undefined");
		if (x < 0) {
			if (whole(k) && fmodl(fabsl(k), 2) == 1)
				return -powl(-x, 1 / k);
			return domain(err, "no real even root of a negative number");
		}
		return powl(x, 1 / k);
	}
	case F_EXP: return expl(x);
	case F_LN:
		if (x <= 0)
			return domain(err, "ln needs a positive number");
		return logl(x);
	case F_LOG:
		if (n == 2) {
			tm_num b = a[0];
			x = a[1];
			if (b <= 0 || b == 1)
				return domain(err, "the base must be positive and not 1");
			if (x <= 0)
				return domain(err, "log needs a positive number");
			return logl(x) / logl(b);
		}
		/* fall through */
	case F_LOG10:
		if (x <= 0)
			return domain(err, "log needs a positive number");
		return log10l(x);
	case F_LOG2:
		if (x <= 0)
			return domain(err, "log2 needs a positive number");
		return log2l(x);
	case F_ABS: return fabsl(x);
	case F_SIGN: return (x > 0) - (x < 0);
	case F_FLOOR: return floorl(x);
	case F_CEIL: return ceill(x);
	case F_ROUND:
		if (n == 2) {
			if (!whole(a[1]) || fabsl(a[1]) > 30)
				return domain(err, "round needs a whole number of decimals");
			tm_num p = powl(10, a[1]);
			return roundl(x * p) / p;
		}
		return roundl(x);
	case F_TRUNC: return truncl(x);
	case F_FRAC: return x - truncl(x);
	case F_MOD:
		if (a[1] == 0)
			return domain(err, "mod by zero");
		s = fmodl(a[0], a[1]);
		return s != 0 && (s < 0) != (a[1] < 0) ? s + a[1] : s;
	case F_GCD:
	case F_LCM: {
		tm_num r = a[0];
		for (size_t i = 0; i < n; i++)
			if (!whole(a[i]))
				return domain(err, "gcd and lcm need whole numbers");
		r = fabsl(r);
		for (size_t i = 1; i < n; i++) {
			if (id == F_GCD) {
				r = gcd2(r, a[i]);
			} else {
				tm_num g = gcd2(r, a[i]);
				r = g == 0 ? 0 : fabsl(r / g * a[i]);
			}
		}
		return r;
	}
	case F_FACT:
		if (x < 0 && whole(x))
			return domain(err, "no factorial for negative whole numbers");
		return whole(x) && x <= 25 ? roundl(tgammal(x + 1)) : tgammal(x + 1);
	case F_GAMMA:
		if (x <= 0 && whole(x))
			return domain(err, "gamma is undefined at 0 and negative whole numbers");
		return tgammal(x);
	case F_LGAMMA:
		if (x <= 0 && whole(x))
			return domain(err, "lgamma is undefined here");
		return lgammal(x);
	case F_NCR:
	case F_NPR: {
		tm_num nn = a[0], k = a[1];
		if (!whole(nn) || !whole(k) || nn < 0 || k < 0)
			return domain(err, "needs whole numbers 0 or more");
		if (k > nn)
			return 0;
		if (id == F_NCR && k > nn - k)
			k = nn - k;
		tm_num r = 1;
		for (tm_num i = 0; i < k; i++) {
			r *= nn - i;
			if (id == F_NCR)
				r /= i + 1;
			if (!isfinite(r))
				break;
		}
		return id == F_NCR ? roundl(r) : r;
	}
	case F_MIN:
	case F_MAX: {
		tm_num r = a[0];
		for (size_t i = 1; i < n; i++)
			r = id == F_MIN ? fminl(r, a[i]) : fmaxl(r, a[i]);
		return r;
	}
	case F_HYPOT: {
		tm_num r = 0;
		for (size_t i = 0; i < n; i++)
			r = hypotl(r, a[i]);
		return r;
	}
	case F_SUM:
	case F_MEAN: {
		tm_num r = 0;
		for (size_t i = 0; i < n; i++)
			r += a[i];
		return id == F_MEAN ? r / n : r;
	}
	case F_PROD: {
		tm_num r = 1;
		for (size_t i = 0; i < n; i++)
			r *= a[i];
		return r;
	}
	case F_MEDIAN: {
		tm_num sorted[16];
		memcpy(sorted, a, n * sizeof *a);
		qsort(sorted, n, sizeof *sorted, cmp_num);
		return n % 2 == 1 ? sorted[n / 2] : (sorted[n / 2 - 1] + sorted[n / 2]) / 2;
	}
	case F_VAR: return variance(a, n);
	case F_STDEV: return sqrtl(variance(a, n));
	case F_RAND:
		return (tm_num)(next_random(c) >> 11) / 9007199254740992.0L;
	case F_RANDINT: {
		if (!whole(a[0]) || !whole(a[1]) || a[1] < a[0])
			return domain(err, "randint needs whole numbers a ≤ b");
		tm_num span = a[1] - a[0] + 1;
		if (span > 9.0e18L)
			return domain(err, "range too large");
		return a[0] + (tm_num)(next_random(c) % (uint64_t)span);
	}
	case F_DEG: return x * 180 / PI_L;
	case F_RAD: return x * PI_L / 180;
	case F_ERF: return erfl(x);
	case F_ERFC: return erfcl(x);
	case F_HEX: c->show_base = 16; return x;
	case F_BIN: c->show_base = 2; return x;
	case F_OCT: c->show_base = 8; return x;
	case F_DEC: c->show_base = 10; return x;
	case F_SCI: c->show_format = TM_FMT_SCI; return x;
	case F_ENG: c->show_format = TM_FMT_ENG; return x;
	}
	tm_set_err(err, TM_ERR_UNKNOWN, 0, "unknown function");
	return NAN;
}
