#!/usr/bin/env bash
# Makes carousel_art.c and carousel_art.h, the pictures of the set menu (the
# game carousel), from your own ROM sets (the sets are not part of this
# project, so neither are pictures of the games):
#
#   tools/carousel_frames.sh <romroot> <outdir>
#
# <romroot> holds the games' folders (MWALK, SHDANCER, ...) as on the SD card.
# The host harness runs each game to its title screen, the frame
# tools/carousel.txt names, into <outdir>/<game>/; then
# pico_shared/tools/mkcarousel.py scales them to the carousel's pictures.
set -euo pipefail
cd "$(dirname "$0")/.."

[ $# -eq 2 ] || { sed -n 2,12p "$0"; exit 1; }
roms=$1
out=$2

[ -x hosttest/s18_host ] || hosttest/build.sh

# shot <game> <frame> [option]: that frame into $out/<game> (--opts 2: without
# the flashing guard, which would mix the frames before into it)
shot() {
    mkdir -p "$out/$1"
    ./hosttest/s18_host "$roms" "$1" "$(($2 + 1))" "$2" "$out/$1" ${3:-} > /dev/null 2>&1
    echo "$1 frame $2"
}
shot mwalk 1620 & # the title screens
shot shdancer 600 &
for f in "astorm 6000" "bloxeed 720" "cltchitr 960" "ddcrew 1560" "desertbr 840 --upright" "hamaway 600 --upright" \
    "lghost 240" "wwallyj 1200"; do
    set -- $f
    shot "$1" "$2" "--opts 2 ${3:-}" &
done
wait

python3 pico_shared/tools/mkcarousel.py tools/carousel.txt "$out" .
