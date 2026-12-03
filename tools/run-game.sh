#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run from a persistent, user-populated game directory; never execute Doukutsu.exe.
set -euo pipefail
if (( $# < 2 )); then
  echo "Usage: $0 ENGINE GAME_DIRECTORY [engine arguments...]" >&2
  exit 2
fi
engine=$(realpath "$1")
game=$(realpath "$2")
shift 2
[[ -f "$engine" && -x "$engine" ]] || { echo "Missing executable: $engine" >&2; exit 1; }
cd "$game"
[[ -s data/npc.tbl && -d data/Stage ]] || { echo "Copy the original Cave Story data directory here." >&2; exit 1; }
# The original extractor needs the English 1.0.0.6 executable on first run.
[[ -s Doukutsu.exe || ( -s settings.dat && -s wavetable.dat && -d org ) ]] || {
  echo "First launch requires Doukutsu.exe (English 1.0.0.6) for asset extraction." >&2; exit 1;
}
[[ -w . && -w data ]] || { echo "Game directory and data must be writable." >&2; exit 1; }
mkdir -p replay
exec "$engine" "$@"
