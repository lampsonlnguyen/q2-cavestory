#!/usr/bin/env bash
# Extract on the build host, never on the Q2.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
dest=${1:?Usage: bash tools/extract-assets.sh NEW_DIRECTORY [original ZIP]}
[[ ! -e "$dest" ]] || { echo "Destination already exists" >&2; exit 1; }
mkdir -p "$(dirname "$dest")"
dest=$(realpath -m "$dest")
tmp=$(mktemp -d "$(dirname "$dest")/.extract.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
bash tools/fetch-engine.sh
args=()
if [[ $# -gt 1 ]]; then args=(--archive "$2"); fi
python3 tools/prepare-assets.py "$tmp/game" "${args[@]}"
engine="$root/build/nxengine"
g++ -std=gnu++98 -O2 -I"$engine" $(sdl-config --cflags) \
 "$root/tools/extract-host.cpp" "$engine/extract/extractpxt.cpp" \
 "$engine/extract/extractfiles.cpp" "$engine/extract/extractstages.cpp" \
 "$engine/extract/crc.cpp" "$engine/stagedata.cpp" -o "$tmp/extract"
(cd "$tmp/game" && "$tmp/extract")
# Synthesise the sound-effect and drum caches here rather than on first launch.
g++ -std=gnu++98 -O2 -I"$engine" $(sdl-config --cflags) \
 "$root/tools/sound-cache-host.cpp" "$engine/sound/pxt.cpp" "$engine/sound/org.cpp" \
 "$engine/sound/sslib.cpp" "$engine/common/misc_comm.cpp" "$engine/common/stat.cpp" \
 $(sdl-config --libs) -o "$tmp/sound-cache"
(cd "$tmp/game" && "$tmp/sound-cache" >/dev/null && rm -f debug.txt)
for name in stage.dat wavetable.dat org/theme.org pxt/fx01.pxt endpic/credit01.bmp sndcache.pcm drum.pcm; do
 test -s "$tmp/game/$name"
done
for name in sprites.sif tilekey.dat smalfont.bmp DroidSansMono.ttf font.ttf LICENSE DroidSM_Font_License.txt; do
 cp "$engine/$name" "$tmp/game/$name"
done
# Preserve original distribution notices. No Windows executable is needed at runtime.
rm "$tmp/game/Doukutsu.exe"
mv "$tmp/game" "$dest"
echo "Prepared runtime assets: $dest"
