#!/bin/sh
# A quick tour of tam-math: sh playpen/tour.sh [MODE]
#   simple | scientific | 2d | 3d | 1d   (default: 3d)
here=$(cd "$(dirname "$0")/.." && pwd)
bin="$here/build/tam-math"
[ -x "$bin" ] || bin=tam-math
case ${1:-3d} in
simple)
	exec "$bin" --simple --formula '2+3×4' ;;
scientific)
	exec "$bin" --scientific --formula 'a = 3' --formula 'f(x) = x^2 + 1' \
		--formula 'f(a)' --formula 'sin(30°) + √2' --formula 'hex(255)' ;;
2d)
	exec "$bin" --graph --formula 'y = sin x' --formula 'x^2 + y^2 = 9' \
		--formula 'r = 1 + cos θ' --formula 'y > x^3' \
		--formula '(2cos t, sin 2t)' ;;
1d)
	exec "$bin" --graph --formula 'x^2 < 4' --formula 'x^3 = 2x' \
		--formula 'pi' ;;
3d)
	exec "$bin" --graph --formula 'z = sin(x) cos(y)' \
		--formula '(3cos t, 3sin t, t/2 - 1)' ;;
*)
	echo "usage: sh playpen/tour.sh [simple | scientific | 2d | 3d | 1d]" >&2
	exit 2 ;;
esac
