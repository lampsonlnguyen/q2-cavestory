#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/game/data/Stage"
cat > "$tmp/engine" <<'EOF'
#!/bin/sh
printf '%s\n' "$PWD" "$@" > launch.log
printf save > profile.dat
EOF
chmod +x "$tmp/engine"
if bash "$root/tools/run-game.sh" "$tmp/engine" "$tmp/game"; then exit 1; fi
printf data > "$tmp/game/data/npc.tbl"
if bash "$root/tools/run-game.sh" "$tmp/engine" "$tmp/game"; then exit 1; fi
printf exe > "$tmp/game/Doukutsu.exe"
bash "$root/tools/run-game.sh" "$tmp/engine" "$tmp/game" test
grep -Fx test "$tmp/game/launch.log"
grep -Fx save "$tmp/game/profile.dat"
test -d "$tmp/game/replay"
rm "$tmp/game/Doukutsu.exe"
printf settings > "$tmp/game/settings.dat"
printf wave > "$tmp/game/wavetable.dat"
mkdir "$tmp/game/org"
bash "$root/tools/run-game.sh" "$tmp/engine" "$tmp/game"
test -s "$tmp/game/profile.dat"
