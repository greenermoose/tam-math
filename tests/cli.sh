#!/bin/sh
# Command-line tests: tests/cli.sh BINARY VERSION
set -u
bin=$1
version=$2
fails=0
checks=0

check() {
	checks=$((checks + 1))
	want=$1
	shift
	got=$("$bin" "$@" 2>&1)
	if [ "$got" != "$want" ]; then
		fails=$((fails + 1))
		printf 'FAIL: tam-math %s\n  got:  %s\n  want: %s\n' "$*" "$got" "$want"
	fi
}

check "tam-math $version" --version
check "14" -e '2+3*4'
check "a = 3
9" -e 'a = 3' 'a^2'
check "f defined
10" -e 'f(x) = x^2 + 1' 'f(3)'
check "0xFF" -e 'hex(255)'
check "0.5" -e 'sin(30°)'
check "1" -e 'sin(pi/2'
check "true" -e '0.1 + 0.2 = 0.3'
check "tam-math: 1/0: division by zero" -e '1/0'

checks=$((checks + 1))
if "$bin" -e '1/0' >/dev/null 2>&1; then
	fails=$((fails + 1))
	echo "FAIL: an error must exit non-zero"
fi
checks=$((checks + 1))
if "$bin" --no-such-flag >/dev/null 2>&1; then
	fails=$((fails + 1))
	echo "FAIL: an unknown flag must exit non-zero"
fi

echo "cli.sh: $checks checks, $fails failed"
[ "$fails" -eq 0 ]
