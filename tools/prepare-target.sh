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
# Replace the desktop F-key pause screen with Q2 resume controls.
python3 - "$tmp/pause/pause.cpp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
start=s.index("void pause_tick()")
s=s[:start]+'''void pause_tick()
{
    ClearScreen(BLACK);
    const char *title = "PAUSED";
    const char *resume = "Centre / Return: Resume";
    const char *touch = "Tap Jump, Fire or Pause to resume";
    const char *exit = "Hold Return: Exit to Q2 Pod";
    font_draw((SCREEN_WIDTH-GetFontWidth(title,0))/2,72,title,0,&bluefont);
    font_draw((SCREEN_WIDTH-GetFontWidth(resume,0))/2,100,resume,0);
    font_draw((SCREEN_WIDTH-GetFontWidth(touch,0))/2,120,touch,0);
    font_draw((SCREEN_WIDTH-GetFontWidth(exit,0))/2,144,exit,0);
    if (justpushed(JUMPKEY) || justpushed(FIREKEY) ||
        justpushed(ESCKEY) || justpushed(F1KEY))
    {
        lastinputs[JUMPKEY] = lastinputs[FIREKEY] = lastinputs[ESCKEY] = lastinputs[F1KEY] = true;
        game.pause(false);
    }
}
'''
p.write_text(s)
PY
# Correct upstream mapping bounds on the Q2 target.
sed -i 's/for(i=0;i<=SDLK_LAST;i++)/for(i=0;i<SDLK_LAST;i++)/' "$tmp/input.cpp"
# Use a fixed-step deadline rather than accumulating every scheduling delay.
# Limit catch-up to two ticks; never change gameplay tick duration.
python3 - "$tmp/main.cpp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
old="nexttick = curtime + GAME_WAIT;"
assert s.count(old)==1
s=s.replace(old,"nexttick = (nexttick && !game.ffwdtime && curtime-nexttick <= 2*GAME_WAIT) ? nexttick + GAME_WAIT : curtime + GAME_WAIT;")
p.write_text(s)
PY
rm -rf build/nxengine-target
mv "$tmp" build/nxengine-target
