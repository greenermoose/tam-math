#!/bin/sh
# tam-math on a real compositor without touching the desktop: tam-pane
# runs on wlroots' headless backend with a private XDG_RUNTIME_DIR and
# starts the default and each mode, which closes itself after a moment. The log must show
# each window mapped. Modelled on tam-atom's tests/headless.sh.
#
#   tests/headless.sh TAM_MATH TAM_PANE
#
# Skipped (not failed) when the tam-pane build is missing.
set -u
bin=$1
pane=$2
if [ ! -x "$pane" ]; then
	echo "headless: skipped (no tam-pane build at $pane)"
	exit 0
fi
case $bin in /*) ;; *) bin="$(pwd)/$bin" ;; esac
dir=$(mktemp -d "${TMPDIR:-/tmp}/tam-math-headless.XXXXXX") || exit 1
chmod 700 "$dir"
cleanup() { rm -rf "$dir"; }
trap cleanup EXIT

cat >"$dir/run.sh" <<RUN
#!/bin/sh
HOME="$dir" XDG_STATE_HOME="$dir/state" "$bin" --gui --exit-after 700 2>"$dir/err" &&
HOME="$dir" XDG_STATE_HOME="$dir/state" "$bin" --gui --simple --exit-after 700 2>>"$dir/err" &&
HOME="$dir" XDG_STATE_HOME="$dir/state" "$bin" --gui --scientific --exit-after 700 2>>"$dir/err" &&
HOME="$dir" XDG_STATE_HOME="$dir/state" "$bin" --gui --graph --exit-after 900 2>>"$dir/err"
echo \$? > "$dir/status"
RUN
chmod +x "$dir/run.sh"

env -u WAYLAND_DISPLAY -u DISPLAY XDG_RUNTIME_DIR="$dir" \
	WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_HEADLESS_OUTPUTS=1 \
	"$pane" -d -s "$dir/run.sh" >"$dir/log" 2>&1 &
pid=$!
i=0
while [ ! -s "$dir/status" ] && [ "$i" -lt 100 ]; do
	sleep 0.2
	i=$((i + 1))
done
kill -TERM "$pid" 2>/dev/null
wait "$pid"

fail=0
maps=$(grep -c 'window mapped:.*tam-math' "$dir/log" 2>/dev/null)
if [ "${maps:-0}" -ge 4 ]; then
	echo "headless: four tam-math windows mapped: ok"
else
	echo "headless: tam-math windows mapped: ${maps:-0} of 4: FAILED"
	fail=1
fi
if [ "$(cat "$dir/status" 2>/dev/null)" = 0 ]; then
	echo "headless: each mode exited cleanly: ok"
else
	echo "headless: exit status $(cat "$dir/status" 2>/dev/null): FAILED"
	sed 's/^/  /' "$dir/err" 2>/dev/null | head -20
	fail=1
fi
exit "$fail"
