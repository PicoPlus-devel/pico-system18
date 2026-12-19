#!/usr/bin/env bash
# Makes the screenshots of the README (docs/screenshots/*.png) from your own
# ROM sets with the host harness:
#
#   hosttest/build.sh
#   tools/screenshots.sh <romroot>      # the folder with MWALK, SHDANCER, ...
#
# From each game's attract mode, or from a game played with scripted input (a
# coin, start, and a button held). The 320x224 picture (upright 224x320 for
# the vertical games) is cut from the canvas and doubled.
#
# From pico-system16's tools/screenshots.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
ROMROOT=${1:?usage: tools/screenshots.sh <romroot>}
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
mkdir -p docs/screenshots
shot() { # <name> <set> <frame> [harness options]: that frame as docs/screenshots/<name>.png
  local name=$1 set=$2 frame=$3
  shift 3
  ./hosttest/s18_host "$ROMROOT" "$set" "$((frame + 1))" "$frame" "$OUT/$name" "$@" > /dev/null 2>&1
  local f
  f=$(printf '%s/%s/frame_%05d' "$OUT" "$name" "$frame")
  python3 - "$f.ppm" <<'PY'
import sys
p = sys.argv[1]
d = open(p, 'rb').read()
parts = d.split(b'\n', 3)
w, h = map(int, parts[1].split())
px = parts[3][:w * h * 3]
x0, y0 = (0, (h - 224) // 2) if w > h else ((w - 224) // 2, 0)
rows = [px[(y * w + x0) * 3:((y + 1) * w - x0) * 3] for y in range(y0, h - y0)]
open(p, 'wb').write(b'P6\n%d %d\n255\n' % (w - 2 * x0, h - 2 * y0) + b''.join(rows))
PY
  python3 hosttest/ppm2png.py --x2 "$f.ppm" > /dev/null
  mv "$f.png" "docs/screenshots/$name.png"
}
shot mwalk-cavern mwalk 2460 &
shot mwalk-dance mwalk 1448 --coin 600 --start 660 --hold 20 1400 1412 &
shot shdancer-airport shdancer 1800 &
shot astorm-ship astorm 2280 --coin 600 --start 700 --hold 40 2240 2248 &
shot astorm-shop astorm 6600 &
shot bloxeed-versus bloxeed 4500 &
wait
shot cltchitr-bat cltchitr 1800 &
shot ddcrew-carousel ddcrew 2400 &
shot desertbr-tank desertbr 4200 --upright &
shot hamaway-missiles hamaway 2336 --upright --coin 600 --start 700 --hold 10 2300 2308 &
shot lghost-street lghost 2700 &
shot wwallyj-carpets wwallyj 3600 &
wait
ls -l docs/screenshots
