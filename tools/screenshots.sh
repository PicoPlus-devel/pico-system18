#!/usr/bin/env bash
# Makes the screenshots of the README (docs/screenshots/*.png) from your own
# ROM sets with the host harness:
#
#   hosttest/build.sh
#   tools/screenshots.sh <romroot>      # the folder with MWALK
#
# The title screen and the attract mode's rounds, and Dance Magic in a game
# played with scripted input (a coin, start, button 2 held at frame 1400).
# The 320x224 picture, cut from the canvas, doubled to 640x448.
#
# From pico-system16's tools/screenshots.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
ROMROOT=${1:?usage: tools/screenshots.sh <romroot>}
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
mkdir -p docs/screenshots
run() { # <dir> <frame> [harness options]: that frame into $OUT/<dir>
  local dir=$1 frame=$2
  shift 2
  ./hosttest/s18_host "$ROMROOT" mwalk "$((frame + 1))" "$frame" "$OUT/$dir" "$@" > /dev/null 2>&1
}
for f in 1620 2460 5400 8460 11080; do run attract $f; done
run play 1448 --coin 600 --start 660 --hold 20 1400 1412
shot() { # <game> <frame> <name>
  local f
  f=$(printf '%s/%s/frame_%05d' "$OUT" "$1" "$2")
  python3 - "$f.ppm" <<'PY'
import sys
p = sys.argv[1]
d = open(p, 'rb').read()
parts = d.split(b'\n', 3)
w, h = map(int, parts[1].split())
px = parts[3][:w * h * 3]
top = (h - 224) // 2
open(p, 'wb').write(b'P6\n%d 224\n255\n' % w + px[top * w * 3:(top + 224) * w * 3])
PY
  python3 hosttest/ppm2png.py --x2 "$f.ppm" > /dev/null
  mv "$f.png" "docs/screenshots/$3.png"
}
shot attract 1620 mwalk-title
shot attract 2460 mwalk-cavern
shot attract 5400 mwalk-amusement
shot attract 8460 mwalk-street
shot attract 11080 mwalk-hostage
shot play 1448 mwalk-dance
ls -l docs/screenshots
