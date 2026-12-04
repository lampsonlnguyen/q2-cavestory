# v0.1.0-alpha — release candidate

Native NXEngine port for Shanling Q2 / Q2 Pod. Includes native 320x240 game rendering, themed touchscreen controls, Q2 physical inputs and Bluetooth pad support, original user-supplied icons, and local standalone ZIP assembly.

## Build and install

On Ubuntu/WSL install Python 3, g++, git and libsdl1.2-dev. Obtain the diagnostic MIPS executable from a successful CI run (or build it using tools/build-q2.sh and the documented sysroot). Unzip the diagnostic artifact, then run:

    bash tools/build-alpha-package.sh /absolute/path/to/nx

The script acquires the pinned English freeware archive automatically, verifies SHA-256, extracts on the host, and creates dist/q2-cavestory-v0.1.0-alpha.zip. Extract .cavestory to the SD card root. No ROM or network is needed on the Q2 after installation.

## Release gates

The latest controller host tests and MIPS compile passed; asset retrieval failed on run 47410510972. New mirror/retry handling needs CI verification. Real hardware launch, audible output, save/load and cleanup are unverified. Original game artwork/data redistribution permission is unverified; no asset-containing public ZIP is published by this workflow. This is a release candidate, not a released tag.

## Emulator feedback / pause fix

User-reported 1.9.8 emulator validation at a8316da confirmed local build, standalone ZIP, movement, jump, projectile, inventory and themed overlay. Pause was unreachable because upstream desktop NXEngine requires F1 to resume and interprets Escape as quit. The Q2-only pause screen now accepts Centre, Return, touch Jump/Fire/Pause and Bluetooth A/B/Menu to resume. Hold Return remains the global SDL_QUIT path. Desktop reset/options shortcuts are removed from this Q2 pause screen rather than risk accidental reset. Movement remains touch D-pad or Bluetooth; physical side buttons retain weapon selection. Retest pause and long-hold exit before publishing.
