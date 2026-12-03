#!/usr/bin/env bash
# Use a separate source tree so the pinned checkout stays unchanged.
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/fetch-engine.sh
mkdir -p build
tmp=$(mktemp -d build/.target-src.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
git -C build/nxengine archive HEAD | tar -x -C "$tmp"
sed -i 's/^#define CONFIG_DATA_EXTRACTOR$/\/\/ pre-extracted assets/' "$tmp/config.h"
! grep -q '^#define CONFIG_DATA_EXTRACTOR' "$tmp/config.h"
sed -i 's|^#define CONFIG_ENABLE_TTF$|// bitmap fonts only on Q2|' "$tmp/config.h"
cat >> "$tmp/main.cpp" <<'EOF'
extern "C" int q2_engine_menu(void){
 return game.paused || game.mode != GM_NORMAL;
}
EOF
rm -rf build/nxengine-target
mv "$tmp" build/nxengine-target
