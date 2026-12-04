#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
binary=$(realpath "${1:-build/q2/nx}")
output=$(realpath -m "${2:-dist/q2-cavestory-v0.1.0-alpha.zip}")
test -f "$binary"
mkdir -p build
tmp=$(mktemp -d build/.alpha.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
bash tools/extract-assets.sh "$tmp/assets"
python3 tools/package-card.py --binary "$binary" --assets "$tmp/assets" --output "$output"
python3 -m zipfile -t "$output"
echo "Install by extracting .cavestory to the Q2 SD card root."
