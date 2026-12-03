#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${Q2_SYSROOT:?}" "${Q2_CC:?}" "${Q2_SDL_PREFIX:?}"
sysroot=$(realpath "$Q2_SYSROOT")
prefix=$(realpath -m "$Q2_SDL_PREFIX")
cc=$(command -v "$Q2_CC")
inc=$("$cc" -print-file-name=include)
mkdir -p build
src="$PWD/build/sdl12"
if [[ ! -d "$src/.git" ]]; then git init -q "$src"; fi
git -C "$src" fetch --depth=1 https://github.com/libsdl-org/SDL-1.2.git 457d4e55ffe1b6ad4c4fa4559dbda8360bf8253d
git -C "$src" checkout --detach FETCH_HEAD
cd "$src"
test -x configure || bash autogen.sh
export CC="$cc"
export CFLAGS="--sysroot=$sysroot -march=mips32r2 -mabi=32 -mfp64 -mnan=2008 -mabs=2008 -O2 -nostdinc -isystem $inc -isystem $sysroot/usr/include -isystem $sysroot/usr/include/mipsel-linux-gnu"
export LDFLAGS="--sysroot=$sysroot -L$sysroot/lib -Wl,--dynamic-linker,/lib/ld-linux-mipsn8.so.1 -Wl,--no-warn-mismatch"
./configure --host=mipsel-linux-gnu --prefix="$prefix" --disable-shared --enable-static --disable-video-x11 --disable-video-fbcon --disable-video-directfb --disable-video-opengl --disable-video-dga --disable-video-svga --enable-video-dummy --disable-joystick --disable-cdrom --disable-esd --disable-arts --disable-pulseaudio --enable-alsa --enable-alsa-shared
make -j"${JOBS:-2}"
make install
test -f "$prefix/lib/libSDL.a"
