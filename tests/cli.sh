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

# --binds prints terminal action bindings cleanly.
checks=$((checks + 1))
if ! "$bin" --binds | grep -q "Ctrl+G	guidance"; then
	fails=$((fails + 1))
	echo "FAIL: --binds must list guidance on Ctrl+G"
fi

# Redirected stdin/stdout evaluates plain expressions without opening a window.
checks=$((checks + 1))
got_pipe=$(printf '2+3*4\na = 5\na^2\n' | WAYLAND_DISPLAY=broken DISPLAY=broken "$bin")
if [ "$got_pipe" != "14
a = 5
25" ]; then
	fails=$((fails + 1))
	printf 'FAIL: piped stdin evaluation\n  got: %s\n' "$got_pipe"
fi

# --tui without a terminal exits non-zero cleanly without opening a window.
checks=$((checks + 1))
if "$bin" --tui </dev/null >/dev/null 2>&1; then
	fails=$((fails + 1))
	echo "FAIL: --tui without a terminal must fail cleanly"
fi

# With no mode flag the window opens in simple mode.
shots=$(mktemp -d) || exit 1
checks=$((checks + 1))
if ! { "$bin" --screenshot "$shots/default.png" &&
	"$bin" --screenshot "$shots/simple.png" --simple &&
	cmp -s "$shots/default.png" "$shots/simple.png"; }; then
	fails=$((fails + 1))
	echo "FAIL: the window must open in simple mode"
fi
rm -rf "$shots"

echo "cli.sh: $checks checks, $fails failed"
[ "$fails" -eq 0 ]
