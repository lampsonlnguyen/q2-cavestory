#!/usr/bin/env bash
# M1 experimental link probe, not an installable card application.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${Q2_SYSROOT:?Set Q2_SYSROOT to the firmware-derived sysroot}"
: "${Q2_CC:?Set Q2_CC to a Q2-compatible C compiler}"
: "${Q2_CXX:?Set Q2_CXX to a Q2-compatible C++ compiler}"
: "${Q2_SDL_PREFIX:?Set Q2_SDL_PREFIX to target SDL 1.2 and SDL_ttf development prefix}"
sysroot=$(realpath "$Q2_SYSROOT")
sdl=$(realpath "$Q2_SDL_PREFIX")
test -f "$sysroot/lib/ld-linux-mipsn8.so.1"
test -f "$sdl/include/SDL/SDL.h"
test -f "$sdl/include/SDL/SDL_ttf.h"
flags="--sysroot=$sysroot -march=mips32r2 -mabi=32 -mfp64 -mnan=2008 -mabs=2008 -O2 -D_320X240"
mkdir -p build/q2
"$Q2_CC" $flags -c src/q2_video.c -o "$PWD/build/q2/video.o"
"$Q2_CXX" $flags -std=gnu++98 -I"$sdl/include" -c src/q2_sdl_video.cpp -o "$PWD/build/q2/sdl-video.o"
"$Q2_CC" $flags -c src/q2_controls.c -o "$PWD/build/q2/controls.o"
"$Q2_CXX" $flags -std=gnu++98 -I"$sdl/include" -c src/q2_sdl_controls.cpp -o "$PWD/build/q2/sdl-controls.o"
"$Q2_CC" $flags -c src/q2_audio.c -o "$PWD/build/q2/audio.o"
"$Q2_CXX" $flags -std=gnu++98 -I"$sdl/include" -c src/q2_sdl_audio.cpp -o "$PWD/build/q2/sdl-audio.o"
bash tools/prepare-target.sh
make -C build/nxengine-target -f Makefile.linux clean
make -C build/nxengine-target -f Makefile.linux -j"${JOBS:-2}" BUILD=shared \
  CC="$Q2_CC" CXX="$Q2_CXX" LINK="$Q2_CXX" STRIP=true \
  "CFLAGS=$flags" "CXXFLAGS=$flags -std=gnu++98" \
  "INCPATH=-I$sdl/include/SDL -I$sdl/include -I." \
  "LFLAGS=$flags -L$sdl/lib -Wl,-rpath-link,$sdl/lib" \
  "OBJCOMP=$PWD/build/q2/video.o $PWD/build/q2/sdl-video.o $PWD/build/q2/controls.o $PWD/build/q2/sdl-controls.o $PWD/build/q2/audio.o $PWD/build/q2/sdl-audio.o" \
  "LIBS_SHARED=-Wl,--wrap=SDL_Flip -Wl,--wrap=SDL_PollEvent -Wl,--wrap=SDL_OpenAudio -Wl,--wrap=main -lSDL -lSDL_ttf"
mkdir -p build/q2
cp build/nxengine-target/nx build/q2/nx
bash tools/check-elf.sh build/q2/nx
