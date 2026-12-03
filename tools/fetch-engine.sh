#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
rev=$(cat upstream.lock)
[[ $rev =~ ^[0-9a-f]{40}$ ]]
mkdir -p build
if [[ ! -d build/nxengine/.git ]]; then
  git init build/nxengine
  git -C build/nxengine remote add origin https://github.com/EXL/NXEngine.git
fi
git -C build/nxengine fetch --depth=1 https://github.com/EXL/NXEngine.git "$rev"
git -C build/nxengine checkout --detach "$rev"
test "$(git -C build/nxengine rev-parse HEAD)" = "$rev"
