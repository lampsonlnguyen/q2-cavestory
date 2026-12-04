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
extern "C" int q2_engine_title(void){return game.mode==GM_TITLE;}
extern "C" int q2_engine_menu(void){
 return game.paused || game.mode != GM_NORMAL;
}
EOF
# Dummy SDL video has no real window focus; Q2 Pod owns app lifecycle.
sed -i 's/if ((SDL_GetAppState() \& VISFLAGS) != VISFLAGS)/if (false)/' "$tmp/main.cpp"
# Fatal startup errors must return to the firmware, not wait for input forever.
sed -i 's/safemode::run_until_key();/\/\* Q2: return from fatal startup error \*\//g' "$tmp/main.cpp"
# Clock the silent fallback on the same thread as the game mixer.
sed -i '/static inline void run_tick()/i extern "C" void q2_audio_tick();' "$tmp/main.cpp"
sed -i 's/org_run();/org_run(); q2_audio_tick();/' "$tmp/main.cpp"
rm -rf build/nxengine-target
mv "$tmp" build/nxengine-target
