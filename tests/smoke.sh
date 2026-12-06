#!/usr/bin/env bash
# Smoke test: run the engine under a virtual X server, both embedded
# (xscreensaver style) and standalone, and check that it draws something.
#
#   tests/smoke.sh <datadir>
#
# Needs: xvfb-run, xdotool, imagemagick, libx11-dev, gcc.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ENGINE="$HERE/../engine/jc_reborn"
DATADIR="${1:?usage: smoke.sh <datadir with RESOURCE.MAP>}"
OUT="${SMOKE_OUT:-$(mktemp -d)}"
mkdir -p "$OUT"
SECONDS_TO_RUN="${SMOKE_SECONDS:-8}"

for tool in xvfb-run import identify gcc xdotool; do
    command -v "$tool" >/dev/null || { echo "missing tool: $tool" >&2; exit 2; }
done
[ -x "$ENGINE" ] || { echo "engine not built: $ENGINE" >&2; exit 2; }

gcc -O2 -o "$OUT/embed_host" "$HERE/embed_host.c" -lX11

# A frame "has content" if it is not a single flat colour.
assert_has_content() {
    local png="$1" colors
    colors="$(identify -format '%k' "$png")"
    echo "  $png: $colors distinct colours"
    [ "$colors" -gt 4 ] || { echo "FAIL: $png looks blank" >&2; exit 1; }
}

run_case() {
    local name="$1"; shift
    echo "== $name"
    rm -f "$OUT/$name.png"
    xvfb-run -a -s "-screen 0 1280x720x24" bash -c "
        set -e
        ( $* ) &
        pid=\$!
        sleep $SECONDS_TO_RUN
        import -window root '$OUT/$name.png'
        kill \$pid 2>/dev/null || true
        wait \$pid 2>/dev/null || true
    "
    assert_has_content "$OUT/$name.png"
}

# Is the pixel at x,y of the screenshot something other than black?
assert_pixel_lit() {
    local png="$1" x="$2" y="$3" rgb
    rgb="$(convert "$png" -format '%[fx:int(255*r)],%[fx:int(255*g)],%[fx:int(255*b)]' -crop "1x1+$x+$y" info:)"
    echo "  $png @($x,$y) = $rgb"
    [ "$rgb" != "0,0,0" ] || { echo "FAIL: $png is black at ($x,$y)" >&2; exit 1; }
}

# Full-screen window, as the daemon hands over on a monitor
run_case embedded   "'$OUT/embed_host' 1280 720 $((SECONDS_TO_RUN + 5)) '$ENGINE' -root -nosound -datadir '$DATADIR'"
# The small preview widget of the preferences dialog
run_case preview    "'$OUT/embed_host' 300 225 $((SECONDS_TO_RUN + 5)) '$ENGINE' -root -nosound -datadir '$DATADIR'"
run_case standalone "'$ENGINE' nosound -datadir '$DATADIR'"
run_case windowed   "'$ENGINE' window nosound -datadir '$DATADIR'"

# The host window grows while the engine runs: the picture must follow.
# 640x480 -> 1280x720 puts the 4:3 picture at x 160..1120, so (1000,360)
# is only lit if the engine noticed the new size.
echo "== resize"
rm -f "$OUT/resize.png"
xvfb-run -a -s "-screen 0 1280x720x24" bash -c "
    set -e
    '$OUT/embed_host' 640 480 $((SECONDS_TO_RUN + 5)) '$ENGINE' -root -nosound -datadir '$DATADIR' &
    pid=\$!
    sleep 3
    wid=\$(xdotool search --name embed_host | head -1)
    xdotool windowsize \$wid 1280 720
    sleep $SECONDS_TO_RUN
    import -window root '$OUT/resize.png'
    kill \$pid 2>/dev/null || true
    wait \$pid 2>/dev/null || true
"
assert_has_content "$OUT/resize.png"
assert_pixel_lit "$OUT/resize.png" 1000 360

echo "PASS: screenshots in $OUT"
