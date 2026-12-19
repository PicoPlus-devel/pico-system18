#!/usr/bin/env bash
# Takes the pictures tools/mkartwork.py lays out from your own ROM sets (the
# sets are not part of this project, so neither are pictures of the games):
#
#   tools/capture_footage.sh <romroot> <outdir>
#
# <romroot> holds the folders MWALK, SHDANCER, ASTORM, DDCREW, LGHOST,
# CLTCHITR and WWALLYJ as on the SD card. Each picture is a 320x240 PPM, the
# canvas, with the 320x224 picture in its middle: title-<game>.ppm, a title
# screen, and play-<game>.ppm, a moment of play, from the attract mode or from
# a game played with scripted input (a coin, START and a button held). The
# frames were chosen with the first version of each game in s18/s18_sets.c;
# another version may show something else at the same frame. To change a part
# of the artwork, copy another frame over its name.
#
# From pico-system16's tools/capture_footage.sh.
set -euo pipefail
cd "$(dirname "$0")/.."

[ $# -eq 2 ] || { sed -n 2,17p "$0"; exit 1; }
roms=$1
out=$2
mkdir -p "$out/frames"

[ -x hosttest/s18_host ] || hosttest/build.sh

# grab <name> <game> <frame> [harness options]
grab() {
    local name=$1 game=$2 frame=$3
    shift 3
    ./hosttest/s18_host "$roms" "$game" "$((frame + 1))" "$frame" "$out/frames/$name" "$@" > /dev/null 2>&1
    cp "$out/frames/$name/frame_$(printf %05d "$frame").ppm" "$out/$name.ppm"
    echo "$game frame $frame -> $out/$name.ppm"
}
grab title-mwalk mwalk 1620 &
grab title-shdancer shdancer 600 &
grab title-astorm astorm 6000 &
grab title-ddcrew ddcrew 1560 &
grab title-lghost lghost 240 &
grab title-cltchitr cltchitr 960 &
wait
grab play-mwalk mwalk 1448 --coin 600 --start 660 --hold 20 1400 1412 &     # Dance Magic
grab play-shdancer shdancer 1800 &                                          # the airport
grab play-astorm astorm 2280 --coin 600 --start 700 --hold 40 2240 2248 &   # Gordon's special weapon
grab play-ddcrew ddcrew 2400 &                                              # the merry-go-round
grab play-lghost lghost 2700 &                                              # the street
grab play-wwallyj wwallyj 3600 &                                            # the flying carpets
wait
