/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tokenizer. It accepts what people type and what they paste from
 * other calculators: × · ÷ − ≤ ≥ ≠ √ ∛ ² ³ ° π θ, ** for powers, and
 * 0x, 0b and 0o numbers. Greek letters are names of one letter, so
 * 2πr is 2 × π × r. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <tam_uni.h>

#include "engine.h"

static bool greek(uint32_t cp)
{
	return cp >= 0x391 && cp <= 0x3c9;
}

static int digit_value(char ch)
{
	if (ch >= '0' && ch <= '9')
		return ch - '0';
	if (ch >= 'a' && ch <= 'f')
		return ch - 'a' + 10;
	if (ch >= 'A' && ch <= 'F')
		return ch - 'A' + 10;
	return 99;
}

/* 0x, 0b and 0o integers, with optional '_' between digits. */
static size_t lex_based(const char *s, size_t p, unsigned base,
	struct tm_token *t)
{
	size_t start = p;
	tm_num v = 0;
	int count = 0;
	for (;; p++) {
		if (s[p] == '_' && count > 0)
			continue;
		int d = digit_value(s[p]);
		if (d >= (int)base)
			break;
		v = v * base + d;
		count++;
	}
	if (count == 0) {
		t->type = TK_BAD;
		return start;
	}
	t->type = TK_NUM;
	t->num = v;
	t->base = base;
	return p;
}

static size_t lex_decimal(const char *s, size_t p, struct tm_token *t)
{
	char buf[128];
	size_t n = 0;
	bool dot = false, digits = false;
	for (; n + 1 < sizeof buf; p++) {
		if (isdigit((unsigned char)s[p])) {
			buf[n++] = s[p];
			digits = true;
		} else if (s[p] == '.' && !dot) {
			buf[n++] = '.';
			dot = true;
		} else if (s[p] == '_' && digits && isdigit((unsigned char)s[p + 1])) {
			continue;
		} else {
			break;
		}
	}
	/* An exponent only when e or E is followed by digits, so 2e is
	 * 2 × e and 2e3 is 2000. */
	if ((s[p] == 'e' || s[p] == 'E') && digits) {
		size_t q = p + 1;
		if (s[q] == '+' || s[q] == '-')
			q++;
		if (isdigit((unsigned char)s[q]) && n + 3 < sizeof buf) {
			size_t r = p + 1;
			buf[n++] = 'e';
			if (s[r] == '+' || s[r] == '-')
				buf[n++] = s[r++];
			while (isdigit((unsigned char)s[r]) && n + 1 < sizeof buf)
				buf[n++] = s[r++];
			p = r;
		}
	}
	buf[n] = '\0';
	if (!digits) {
		t->type = TK_BAD;
		return p;
	}
	t->type = TK_NUM;
	t->num = strtold(buf, NULL);
	t->base = 10;
	return p;
}

void tm_lex(const char *s, size_t *pos, struct tm_token *t)
{
	size_t p = *pos;
	for (;;) {
		if (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r') {
			p++;
			continue;
		}
		/* No-break and thin spaces from pasted numbers. */
		if ((unsigned char)s[p] == 0xc2 && (unsigned char)s[p + 1] == 0xa0) {
			p += 2;
			continue;
		}
		if ((unsigned char)s[p] == 0xe2 && (unsigned char)s[p + 1] == 0x80 &&
		    ((unsigned char)s[p + 2] == 0x89 || (unsigned char)s[p + 2] == 0xaf)) {
			p += 3;
			continue;
		}
		break;
	}
	memset(t, 0, sizeof *t);
	t->pos = p;
	char c = s[p];
	if (c == '\0') {
		t->type = TK_END;
		t->len = 0;
		*pos = p;
		return;
	}
	if (c == '0' && (s[p + 1] == 'x' || s[p + 1] == 'X')) {
		p = lex_based(s, p + 2, 16, t);
	} else if (c == '0' && (s[p + 1] == 'b' || s[p + 1] == 'B') &&
		   (s[p + 2] == '0' || s[p + 2] == '1')) {
		p = lex_based(s, p + 2, 2, t);
	} else if (c == '0' && (s[p + 1] == 'o' || s[p + 1] == 'O')) {
		p = lex_based(s, p + 2, 8, t);
	} else if (isdigit((unsigned char)c) ||
		   (c == '.' && isdigit((unsigned char)s[p + 1]))) {
		p = lex_decimal(s, p, t);
	} else if (isalpha((unsigned char)c) || c == '_') {
		size_t n = 0;
		while (isalnum((unsigned char)s[p]) || s[p] == '_') {
			if (n + 1 < sizeof t->text)
				t->text[n++] = s[p];
			p++;
		}
		t->text[n] = '\0';
		t->type = TK_IDENT;
	} else if ((unsigned char)c < 0x80) {
		p++;
		switch (c) {
		case '+': t->type = TK_PLUS; break;
		case '-': t->type = TK_MINUS; break;
		case '*':
			if (s[p] == '*') {
				p++;
				t->type = TK_CARET;
			} else {
				t->type = TK_STAR;
			}
			break;
		case '/': t->type = TK_SLASH; break;
		case '^': t->type = TK_CARET; break;
		case '!':
			if (s[p] == '=') {
				p++;
				t->type = TK_NE;
			} else {
				t->type = TK_BANG;
			}
			break;
		case '%': t->type = TK_PERCENT; break;
		case '(': case '[': case '{': t->type = TK_LPAREN; break;
		case ')': case ']': case '}': t->type = TK_RPAREN; break;
		case ',': case ';': t->type = TK_COMMA; break;
		case '|': t->type = TK_BAR; break;
		case '&': t->type = TK_AMP; break;
		case '~': t->type = TK_TILDE; break;
		case '=':
			if (s[p] == '=')
				p++;
			t->type = TK_EQ;
			break;
		case '<':
			if (s[p] == '<') {
				p++;
				t->type = TK_SHL;
			} else if (s[p] == '=') {
				p++;
				t->type = TK_LE;
			} else if (s[p] == '>') {
				p++;
				t->type = TK_NE;
			} else {
				t->type = TK_LT;
			}
			break;
		case '>':
			if (s[p] == '>') {
				p++;
				t->type = TK_SHR;
			} else if (s[p] == '=') {
				p++;
				t->type = TK_GE;
			} else {
				t->type = TK_GT;
			}
			break;
		default: t->type = TK_BAD; break;
		}
	} else {
		uint32_t cp = 0;
		size_t n = tam_utf8_decode(s + p, strlen(s + p), &cp);
		if (n == 0)
			n = 1;
		switch (cp) {
		case 0xd7: case 0xb7: case 0x22c5: case 0x2219: t->type = TK_STAR; break;
		case 0xf7: case 0x2215: t->type = TK_SLASH; break;
		case 0x2212: case 0x2013: t->type = TK_MINUS; break;
		case 0x2264: t->type = TK_LE; break;
		case 0x2265: t->type = TK_GE; break;
		case 0x2260: t->type = TK_NE; break;
		case 0x221a: t->type = TK_SQRT; break;
		case 0x221b: t->type = TK_CBRT; break;
		case 0xb2: t->type = TK_SQUARE; break;
		case 0xb3: t->type = TK_CUBE; break;
		case 0xb0: t->type = TK_DEGREE; break;
		default:
			if (greek(cp) && n < sizeof t->text) {
				memcpy(t->text, s + p, n);
				t->text[n] = '\0';
				t->type = TK_IDENT;
			} else {
				t->type = TK_BAD;
			}
			break;
		}
		p += n;
	}
	t->len = p - t->pos;
	*pos = p;
}
