:
# ====================================================================================
# pico-system18 build all script
# Builds picoSystem18 for every supported hardware configuration, in Release.
# Binaries are copied to the releases folder.
#
# RP2350 boards with HSTX video output and PSRAM (the board runs at 384 MHz; the game needs PSRAM):
# configurations 2, 5, 8, 13, 14, 15, 17, 18 and 19. 19 is the Fruit Jam with the Touch Deck LCD.
# ====================================================================================
cd `dirname $0` || exit 1
[ -d releases ] && rm -rf releases
mkdir releases || exit 1
# check picotool exists in path
if ! command -v picotool &> /dev/null
then
	echo "picotool could not be found"
	echo "Please install picotool from https://github.com/raspberrypi/picotool.git"
	exit 1
fi
HWCONFIGS="2 5 8 13 14 15 17 18 19"
for HWCONFIG in $HWCONFIGS
do
	./bld.sh -c $HWCONFIG -2 || exit 1
done
if [ -z "$(ls -A releases)" ]; then
	echo "No UF2 files found in releases folder"
	exit 1
fi
for UF2 in releases/*.uf2
do
	ls -l $UF2
	picotool info $UF2
	echo " "
done
