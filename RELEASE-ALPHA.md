# v0.1.0-alpha — release candidate

Native NXEngine port for Shanling Q2 / Q2 Pod. Includes native 320x240 game rendering, themed touchscreen controls, Q2 physical inputs and Bluetooth pad support, original user-supplied icons, and local standalone ZIP assembly.

## Build and install

On Ubuntu/WSL install Python 3, g++, git and libsdl1.2-dev. Obtain the diagnostic MIPS executable from a successful CI run (or build it using tools/build-q2.sh and the documented sysroot). Unzip the diagnostic artifact, then run:

    bash tools/build-alpha-package.sh /absolute/path/to/nx

The script acquires the pinned English freeware archive automatically, verifies SHA-256, extracts on the host, and creates dist/q2-cavestory-v0.1.0-alpha.zip. Extract .cavestory to the SD card root. No ROM or network is needed on the Q2 after installation.

## Release gates

The latest controller host tests and MIPS compile passed; asset retrieval failed on run 47410510972. New mirror/retry handling needs CI verification. Real hardware launch, audible output, save/load and cleanup are unverified. Original game artwork/data redistribution permission is unverified; no asset-containing public ZIP is published by this workflow. This is a release candidate, not a released tag.
