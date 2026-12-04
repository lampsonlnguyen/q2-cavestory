# Cave Story v0.1.0-beta

Early testing prerelease for Shanling Q2 / Q2 Pod. Native MIPS NXEngine; compact Cave Story-themed touch controls, physical Q2 controls, Bluetooth pad, title wordmark pane and Q2 pause/resume screen.

## Installation (Ubuntu / WSL)

Download the release binary q2-cavestory-mips. Obtain the matching repository source:

    git clone --branch v0.1.0-beta https://github.com/lampsonlnguyen/q2-cavestory.git
    cd q2-cavestory
    sudo apt-get install -y python3 g++ git libsdl1.2-dev binutils
    bash tools/build-alpha-package.sh /absolute/path/to/q2-cavestory-mips dist/q2-cavestory-v0.1.0-beta.zip

The helper automatically downloads and verifies the pinned freeware archive, extracts game assets, and creates the complete offline card ZIP. Extract .cavestory to the SD card root. No manual ROM or game data selection is required. Original game data redistribution terms are not verified, so the release itself distributes the engine binary rather than the asset-containing ZIP.

## Validation and limitations

Prior emulator validation confirmed title, movement, jump, fire, inventory, and overlay. CI compiles the pause fix and checks native MIPS title rendering and complete local ZIP assembly. Actual pause/resume after the fix, real Q2 audio, save/load and long-session stability are not yet verified. Touch or Bluetooth is required for directional movement; physical side buttons select weapons. Hold Return exits.

Report issues with firmware version and launch.log. This is not a stable release.
