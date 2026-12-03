#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/fetch-engine.sh
command -v sdl-config >/dev/null
make -C build/nxengine -f Makefile.linux clean
make -C build/nxengine -f Makefile.linux -j"${JOBS:-2}" BUILD=shared \
  "CFLAGS=-O2 -D_320X240" "CXXFLAGS=-O2 -std=gnu++98 -D_320X240" \
  "INCPATH=$(sdl-config --cflags) -I." LFLAGS= STRIP=true
test -x build/nxengine/nx
file build/nxengine/nx
