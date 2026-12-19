#!/usr/bin/env bash
# Build the host harnesses:
#   hosttest/s18_storetest - the flash store (pico_shared's flashstore_core.c) against s18_load, for every set
#   hosttest/s18_host    - the System 18 core (CPUs, sound board, video, ROM loader)
#
# The core in s18/ has no Pico dependencies; this compiles it for Linux
# with ASan. Drop -fsanitize=address (and use -O2) for timing measurements:
#   OPT="-O2" hosttest/build.sh
# With SDL2 installed (libsdl2-dev), s18_host also gets live mode (--live,
# hosttest/host_sdl.c): a window, sound and the keyboard.
set -euo pipefail
cd "$(dirname "$0")/.."

SDL=()
if pkg-config --exists sdl2 2>/dev/null; then
  SDL=(-DHOST_SDL=1 $(pkg-config --cflags sdl2))
  SDL_LIBS=$(pkg-config --libs sdl2)
  echo "SDL2 $(pkg-config --modversion sdl2) found: s18_host with live mode (--live)"
else
  SDL_LIBS=
  echo "SDL2 not found: s18_host without live mode (install libsdl2-dev for --live)"
fi

OPT=${OPT:--O1 -g -fsanitize=address -fno-omit-frame-pointer}
COMMON=(
  $OPT -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare
  -D_DEFAULT_SOURCE -DS18_M68K_PROFILE=1 ${DEFS:-}
  -I s18 -I s18/musashi -I third_party/miniz -I pico_shared
  -DMINIZ_NO_STDIO -DMINIZ_NO_TIME -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_DEFLATE_APIS
  -DMINIZ_NO_ZLIB_APIS -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES
)
CFLAGS=("${COMMON[@]}" -std=c11)
# Musashi's generated code is not warning-free
MUSASHI_FLAGS=(-Wno-unused-variable -Wno-unused-function -Wno-unused-but-set-variable -Wno-implicit-fallthrough)

C_SRC=(
  s18/z80.c
  s18/s18.c
  s18/s18_mcu.c
  s18/s18_controls.c
  s18/s18_guard.c
  s18/mcs51.c
  s18/s18_sets.c
  s18/s18_load.c
  s18/s18_video.c
  s18/s18_vdp.c
  s18/s18_sound.c
  s18/s18_input.c
  s18/ym3438.c
  s18/rf5c68.c
  s18/romload.c
  third_party/miniz/miniz.c
)
MUSASHI=(
  s18/musashi/m68kcpu.c
  s18/musashi/m68kops.c
)

mkdir -p hosttest/obj
OBJS=()
for f in "${C_SRC[@]}"; do
  o="hosttest/obj/$(basename "$f" .c).o"
  gcc "${CFLAGS[@]}" -c "$f" -o "$o"
  OBJS+=("$o")
done
for f in "${MUSASHI[@]}"; do
  o="hosttest/obj/$(basename "$f" .c).o"
  gcc "${CFLAGS[@]}" "${MUSASHI_FLAGS[@]}" -c "$f" -o "$o"
  OBJS+=("$o")
done
gcc "${CFLAGS[@]}" "${SDL[@]}" -c hosttest/s18_host.c -o hosttest/obj/s18_host.o
HOSTOBJ=(hosttest/obj/s18_host.o)
if [ ${#SDL[@]} -gt 0 ]; then
  gcc "${CFLAGS[@]}" "${SDL[@]}" -c hosttest/host_sdl.c -o hosttest/obj/host_sdl.o
  HOSTOBJ+=(hosttest/obj/host_sdl.o)
fi
gcc "${CFLAGS[@]}" "${HOSTOBJ[@]}" "${OBJS[@]}" $SDL_LIBS -lm -o hosttest/s18_host
echo "built hosttest/s18_host"
