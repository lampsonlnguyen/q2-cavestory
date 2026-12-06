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

flags="--sysroot=$sysroot -march=mips32r2 -mabi=32 -mfp64 -mnan=2008 -mabs=2008 -O2 -D_320X240 -DQ2_TARGET"
gcc_include=$("$Q2_CC" -print-file-name=include)
headers="-nostdinc -isystem $gcc_include -isystem $sysroot/usr/include -isystem $sysroot/usr/include/mipsel-linux-gnu"
: "${Q2_GCC8_ROOT:?Set Q2_GCC8_ROOT to extracted Buster libstdc++-8-dev}"
old="$Q2_GCC8_ROOT/usr/lib/gcc/mipsel-linux-gnu/8"
test -f "$old/libstdc++.a"
cxxheaders="-nostdinc++ -isystem $Q2_GCC8_ROOT/usr/include/c++/8 -isystem $Q2_GCC8_ROOT/usr/include/mipsel-linux-gnu/c++/8"
mkdir -p build/q2
"$Q2_CC" $flags $headers -c src/q2_runtime.c -o "$PWD/build/q2/runtime.o"
"$Q2_CC" $flags $headers -c src/q2_video.c -o "$PWD/build/q2/video.o"
"$Q2_CXX" $flags $headers $cxxheaders -std=gnu++98 -I"$sdl/include" -c src/q2_sdl_video.cpp -o "$PWD/build/q2/sdl-video.o"
"$Q2_CC" $flags $headers -c src/q2_controls.c -o "$PWD/build/q2/controls.o"
"$Q2_CXX" $flags $headers $cxxheaders -std=gnu++98 -I"$sdl/include" -c src/q2_sdl_controls.cpp -o "$PWD/build/q2/sdl-controls.o"
"$Q2_CC" $flags $headers -c src/q2_audio.c -o "$PWD/build/q2/audio.o"
"$Q2_CC" $flags $headers -c src/q2_perf.c -o "$PWD/build/q2/perf.o"
"$Q2_CXX" $flags $headers $cxxheaders -std=gnu++98 -I"$sdl/include" -c src/q2_sdl_audio.cpp -o "$PWD/build/q2/sdl-audio.o"
bash tools/prepare-target.sh
make -C build/nxengine-target -f Makefile.linux clean
make -C build/nxengine-target -f Makefile.linux -j"${JOBS:-2}" BUILD=shared \
  CC="$Q2_CC" CXX="$Q2_CXX" LINK="$Q2_CXX" STRIP=true \
  "CFLAGS=$flags $headers" "CXXFLAGS=$flags $headers $cxxheaders -std=gnu++98" \
  "INCPATH=-I$sdl/include/SDL -I$sdl/include -I." \
  "LFLAGS=$flags -L$old -static-libstdc++ -L$sysroot/lib -L$sdl/lib -Wl,-rpath-link,$sdl/lib -Wl,--dynamic-linker,/lib/ld-linux-mipsn8.so.1 -Wl,--no-warn-mismatch" \
  "OBJCOMP=$PWD/build/q2/runtime.o $PWD/build/q2/video.o $PWD/build/q2/sdl-video.o $PWD/build/q2/controls.o $PWD/build/q2/sdl-controls.o $PWD/build/q2/audio.o $PWD/build/q2/sdl-audio.o $PWD/build/q2/perf.o" \
  "LIBS_SHARED=-Wl,--wrap=SDL_Flip -Wl,--wrap=SDL_PollEvent -Wl,--wrap=SDL_OpenAudio -Wl,--wrap=SDL_CloseAudio -Wl,--wrap=SDL_MixAudio -Wl,--wrap=main -lSDL -lm -ldl -lpthread -lrt -Wl,--no-as-needed -l:ld-linux-mipsn8.so.1"
mkdir -p build/q2
cp build/nxengine-target/nx build/q2/nx
patchelf --remove-needed ld-linux-mipsn8.so.1 build/q2/nx
python3 tools/mark-mips-nan2008.py build/q2/nx
bash tools/check-elf.sh build/q2/nx
