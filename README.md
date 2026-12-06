# Q2 Cave Story

Native port of the original 2004 Cave Story (Doukutsu Monogatari) for Shanling Q2 running Q2 Pod.

**Status: v0.2.0-beta — native MIPS build, framebuffer, Q2/Bluetooth controls, ALSA audio and offline card ZIP implemented; hardware performance and audio validation pending.**

## Goals

- Preserve original gameplay, maps, dialogue, sprites, soundtrack, sound effects and endings.
- Run natively on little-endian MIPS Linux, without emulation or a dedicated GPU.
- Prioritize responsive controls, low memory usage and battery efficiency.
- Support built-in controls and Bluetooth gamepads.

## Architecture

Start by evaluating the [EXL NXEngine port](https://github.com/EXL/NXEngine), which targets older handhelds including MIPS-based Dingoo devices. Pin the selected upstream revision and retain its license and attribution. Compare with [NXEngine-evo](https://github.com/nxengine/nxengine-evo) if needed. Keep engine changes minimal and isolate Q2-specific platform code.

Original freeware game data → NXEngine C++ gameplay → Q2 graphics, input, audio and storage adapters → standalone Q2 Pod card app.

Use the established Q2 MIPS toolchain and matching stock firmware sysroot. Verify ABI, C++ runtime and available SDL dependencies before choosing between a minimal SDL compatibility layer and direct platform adapters. Do not assume an SDL installation or GPU is available.

## Development roadmap

### M1 — Foundation (0.1.0)
- [x] Identify upstream engine license (GPLv3), SDL dependencies and pin revision.
- [ ] Finish dependency license audit before distributing binaries.
- [ ] Establish desktop baseline and MIPS cross-build.
- [ ] Verify executable architecture, ABI and dynamic dependencies.
- [ ] Add reproducible build instructions and GitHub Actions.
- [ ] Launch a proof of concept on actual Q2 hardware.

### M2 — Graphics (0.2.0)
- [ ] Adapt software rendering to Q2 framebuffer, verifying pixel format, stride and rotation.
- [ ] Preserve original 320 × 240 aspect ratio; letterbox or offer optional scaling.
- [ ] Verify title screen, sprites, tiles, HUD, dialogue and transitions.
- [ ] Minimize allocations and unnecessary framebuffer copies.

### M3 — Controls (0.2.0)
- [ ] Map built-in buttons and wheel using existing Q2 app input conventions.
- [ ] Support held buttons, simultaneous movement/jump/fire and up/down aiming.
- [ ] Investigate absolute wheel position if exposed; avoid requiring it.
- [ ] Prioritize Bluetooth gamepad support using Q2-Controller as reference.
- [ ] Add configurable mappings, pause and safe exit; release held inputs on disconnect.

### M4 — Audio (0.3.0)
- [ ] Preserve Organya music and original sound effects.
- [ ] Integrate ALSA or compatible lightweight audio backend.
- [ ] Verify sample rate, buffering, underruns and music timing.
- [ ] Add music/effects volume and mute options; release audio cleanly on exit.

### M5 — Gameplay and persistence (0.4.0)
- [ ] Verify original maps, weapons, bosses, cutscenes, dialogue and endings.
- [ ] Preserve upstream gameplay timing and behavior.
- [x] Add persistent working-directory launcher for native saves and settings (SD path supplied by caller).
- [ ] Test save/load, restart, missing/corrupt data and interrupted writes.

### M6 — Q2 Pod integration (0.5.0)
- [ ] Add native card launcher and manifest following current Q2 Pod conventions.
- [ ] Add native-looking menus and icons (52px icon.png, 40px icon-40.png, transparent white pane.png up to 96px for Q2 Pod 1.9.6).
- [ ] Ensure clean launch/exit, resource ownership and return to the system UI.
- [ ] Document installation, game data placement and controls.

### M7 — Optimization and validation (0.9.0)
- [ ] Measure frame timing, peak RSS, CPU usage, input latency and audio underruns on device.
- [ ] Test demanding rooms, boss fights and long sessions.
- [ ] Profile rendering and audio before optimizing.
- [ ] Check battery consumption, suspend/resume, controller reconnect and low-memory behavior.
- [ ] Complete playthroughs and regression checks against desktop baseline.

### M8 — Public release (1.0.0)
- [ ] Automate MIPS build, tests, tagged release and installable ZIP packaging.
- [ ] Verify App Store compatibility and clean installation.
- [ ] Publish documentation, licenses, known limitations and hardware test results.
- [ ] Distribute game assets only if redistribution terms explicitly permit it; otherwise provide user-supplied freeware data setup.

## Initial engineering targets (not measured)

| Metric | Target |
| --- | --- |
| Gameplay timing | Original 50 Hz logic; aim for 50 FPS |
| Working memory | Prefer peak RSS <= 32 MiB within Q2's 128 MB physical RAM |
| Input latency | Aim for <= 40 ms |
| Graphics | Software rendering, no dedicated GPU |
| Audio | Original music and effects without audible underruns |

If targets cannot be met, preserve gameplay timing and responsiveness before visual enhancements. Confirm actual available memory and display geometry on hardware.

## References

- [EXL/NXEngine](https://github.com/EXL/NXEngine)
- [NXEngine-evo](https://github.com/nxengine/nxengine-evo)
- [Original Cave Story freeware downloads](https://www.cavestory.one/download/cave-story.php)
- [Q2 Pod](https://github.com/DiamondBond/q2-pod)
- [Q2 Bluetooth Controller](https://github.com/Carbon-66/Q2-Controller)

Cave Story was created by Daisuke Amaya (Pixel). Engine and original game assets have separate licensing considerations. This is an unofficial port. Freeware availability does not automatically grant redistribution rights.

## Immediate next step

M1: establish the pinned engine baseline, cross-compile for Q2, and verify a native executable on physical hardware before investing in platform integration. The largest expected usability risk is simultaneous actions with built-in controls; Bluetooth support is a priority. No implementation, compatibility or performance claims are made until tested.

## M1 build instructions

Engine revision: see `upstream.lock`. The upstream Linux makefile uses SDL 1.2 and SDL_ttf; SDL_mixer is optional and omitted to retain realtime Organya synthesis. On Ubuntu install build-essential, libsdl1.2-dev and libsdl-ttf2.0-dev, then run:

```sh
bash tools/build-host.sh
```

Experimental Q2 link probe (not yet playable):

```sh
Q2_SYSROOT="$HOME/.cache/q2/sysroot" \
Q2_CC=mipsel-linux-gnu-gcc Q2_CXX=mipsel-linux-gnu-g++ \
Q2_SDL_PREFIX=/path/to/target-sdl bash tools/build-q2.sh
```

Use a compiler and target SDL libraries compatible with the firmware's glibc 2.28 and NaN2008 ABI. The Q2 PICO-8 port documents incompatible modern C++ runtimes and global constructor startup issues; do not assume the stock distro cross compiler is sufficient. The ELF check rejects incorrect architecture, loader, NaN mode and newer glibc symbol requirements; it does not certify dependency ABI or startup. No game assets are downloaded or packaged. Next: run the desktop build, produce compatible SDL dependencies or implement a minimal SDL adapter, then run the Q2 link probe and device startup test.

## M2 framebuffer prototype

The Q2 landscape canvas is 375 × 320 with rotated 320 × 375 physical framebuffer storage, following q2-pico8. The 320 × 240 game is centered at (27, 40), unscaled, with black borders. `src/q2_video.c` validates geometry, color fields, pitch and visible page bounds before mapping `/dev/fb0`. `src/q2_sdl_video.cpp` wraps NXEngine SDL_Flip and converts the SDL surface to RGB888 for presentation. Use a target SDL build with a working software video driver (try `SDL_VIDEODRIVER=dummy` for the prototype). SDL and SDL_ttf are still required. The prototype writes the visible page directly; page flipping, input, audio and device lifecycle are not yet integrated. CI exercises rotation, borders, stride and buffer bounds; no device compatibility or performance is claimed yet.

Run the standalone mapping test: `cc -std=gnu11 -Wall -Wextra -Werror src/q2_video.c tests/video_test.c -o /tmp/video-test && /tmp/video-test`.

## M3 controls prototype

Native Q2 key messages and optional Devices controller snapshots are translated into the original NXEngine SDL keyboard actions. Previous/Next move left/right, Return/Play aim up/down, Centre jumps, and wheel travel switches weapons. Bottom touch zones (left/middle/right) select inventory/map/fire; top-right pauses. These zones are not yet drawn on screen. Bluetooth maps D-pad/left stick to movement, A to jump, B/X to fire, Y to inventory, shoulder buttons to weapons, View to map and Menu to pause. Hold Return 700 ms to exit. Controller and native input combine, and neutral reports release controller keys. The bridge uses `/tmp/q2-cavestory.input.sock` and `/tmp/q2-devices.pad`; launcher manifest/protocol validation and stale socket recovery are pending. The controller service must send a neutral report on disconnect; abrupt service termination is not handled yet. Default engine keyboard mappings are assumed. No physical input test has been performed.

Run the standalone input regression test: `cc -std=c11 -Wall -Wextra -Werror src/q2_controls.c tests/controls_test.c -o /tmp/controls-test && /tmp/controls-test`.

## M4 audio prototype

Keep the original NXEngine Organya/PXT mixer and SDL callback timing (16-bit stereo, 22,050 Hz). The Q2 adapter selects the SDL ALSA driver, accepts the launcher jack/BlueALSA routes via AUDIODEV, applies software volume unless hardware volume is indicated, and reads mono and channel-swap flags at startup. It retries the device open and attempts the SDL dummy driver on failure so the mixer clock can continue without sound. Requires target SDL built with ALSA and dummy drivers; exact sample format/rate required. USB routing, DAC mute/unmute, actual driver routing behavior, startup failure before SDL_OpenAudio, and hardware audio testing remain unresolved. No direct ALSA backend or verified sound output is claimed. The unit test covers PCM transformations, not the original game's soundtrack playback. No release is published.

## M5 gameplay and persistence foundation

Use `bash tools/run-game.sh /path/to/nx /path/to/writable/game-directory`. The pinned engine uses relative paths for data, profile.dat, numbered profiles, settings.dat, replay files and debug.txt. The launcher sets the working directory explicitly, checks basic asset presence and creates the replay directory. Copy the original English Aeon Genesis 1.0.0.6 Doukutsu.exe and data directory into that directory; NXEngine extracts its required resources itself. Include the upstream engine runtime resources (fonts and metadata) as required by the pinned build. No original game files are bundled. The preflight checks are not full asset integrity validation. Native save serialization remains unchanged; interrupted-write protection, corrupt profile validation, full gameplay and target testing are still pending. The launcher regression test uses a stub executable and does not establish real gameplay compatibility.

## Standalone installation asset preparation

Goal: a single card-app ZIP with the original freeware assets ready to play, with no separate ROM installation. The original English 1.0.0.6 archive is pinned to the SHA-256 and length recorded by [FreeBSD ports](https://github.com/freebsd/freebsd-ports/blob/main/games/nxengine/distinfo). FreeBSD's packaging recipe records freeware package mirroring permissions, but review the actual bundled Readme.txt and translation notices before publishing our modified package.

```sh
python3 tools/prepare-assets.py build/game-assets
# Or use an already downloaded original archive:
python3 tools/prepare-assets.py build/game-assets --archive /path/to/cavestoryen.zip
```

This stages the complete original archive, including notices, maps and Doukutsu.exe, without executing Windows code. It refuses checksum mismatches and existing output directories. The embedded Organya, PXT, stage and ending-picture resources still need extraction using the pinned NXEngine extractor; this is not yet a pre-extracted or playable release. Next: implement host-side noninteractive extraction, validate every generated resource, preserve notices, and include the prepared assets in the card ZIP while leaving existing saves untouched. Do not publish until the redistribution terms, target build and hardware startup are verified.

## ClassiCube-style card integration

Reference: [Carbon-66/Q2-ClassiCube](https://github.com/Carbon-66/Q2-ClassiCube). Like that game, use a native card binary, a game manifest, bundled assets and Devices support. The prototype now changes directory to the executable folder before engine startup (firmware does not set the game working directory), selects SDL dummy video, and uses Centre to jump, Play to fire, Return to pause (hold to quit), Previous/Next and wheel to switch weapons, and a bottom-left touch movement/aim region. Top touch areas select inventory/map/pause. Bluetooth mappings are retained. These touch regions are not yet drawn; menu-specific navigation and touch-release recovery require further integration. The manifest requests gameview for all five physical buttons and dedicated audio (audio=1). Asset preparation tries the new cavestory.one domain and a FreeBSD mirror, requiring the same pinned SHA-256 on every attempt. An independent CI job retries the asset download; no game data is uploaded by that job. Full extraction, package assembly, MIPS SDL dependencies and hardware validation remain pending.

## Build-time resource extraction

The prior asset and host jobs passed in [run 47024308064](https://github.com/lampsonlnguyen/q2-cavestory/actions/runs/47024308064). Run `bash tools/extract-assets.sh build/game-assets` to download the pinned original archive, invoke the upstream extraction routines using a small host-only adapter (CRC errors abort), and stage music, effects, stage table, ending images, original data, fonts and engine metadata. The Windows executable is removed after successful extraction. The new CI asset job exercises the full extraction; results for this change are not yet known. The target engine must be built with its interactive extractor disabled before the staged assets are usable without an initial prompt. No release or asset archive is published by this workflow.

## Local diagnostic card packaging

Full extraction and host tests passed in [run 47213226249](https://github.com/lampsonlnguyen/q2-cavestory/actions/runs/47213226249). The Q2 build now uses a clean separate copy of the pinned engine with the interactive extractor disabled. After successfully building the MIPS binary and extracting assets, run `python3 tools/package-card.py` to assemble `dist/q2-cavestory-diagnostic.zip` with the native binary and pre-extracted resources in .cavestory. The packager rejects missing required assets and an incompatible ELF, omits save/settings/replay files and Windows executables, and refuses to overwrite an existing ZIP. Extract over the SD card root without deleting the existing .cavestory directory to preserve saves. This is a local diagnostic package recipe, not a verified playable release: runtime SDL dependencies must still be supplied and checked, icons and hardware testing remain pending, and redistribution notices must be reviewed before publishing. No asset ZIP is uploaded by CI.

## Automated MIPS build experiment

The device job now follows q2-pico8's verified V1.36 firmware/sysroot procedure and Buster GCC8 C++ headers/static runtime, and builds a pinned SDL 1.2.15 revision with software video and ALSA/dummy audio. Target configuration uses bitmap fonts to eliminate SDL_ttf and FreeType dependencies. This is an experimental cross-build, not a verified device runtime; CI must pass and QEMU/device startup must be checked before packaging. No game assets or releases are uploaded by the device job. Unlike q2-pico8, the ELF checker does not force the NaN2008 flag on a mixed-ABI binary; a mismatch fails the build pending investigation.

## MIPS link and startup validation

[Run 47217138249](https://github.com/lampsonlnguyen/q2-cavestory/actions/runs/47217138249) successfully built the firmware sysroot, SDL and all engine objects, but failed at final link on unresolved atexit. A target-only runtime shim now registers cleanup with glibc's __cxa_atexit. The device job also attempts a 100-frame QEMU smoke test with the extracted assets and dummy audio/video; the framebuffer adapter bypasses physical hardware only with Q2_CAVESTORY_SMOKE=1. This proves neither physical display nor audio output. The new link and startup results are pending; loader ABI and C++ initialization may still need changes. No release is published.

## MIPS ELF compatibility follow-up

[Run 47218615236](https://github.com/lampsonlnguyen/q2-cavestory/actions/runs/47218615236) linked the complete engine successfully after the atexit fix. The ABI gate rejected ELF flags 0x70001007 (missing NaN2008). Following q2-pico8, the build now restores the NaN2008 header bit and runs guarded executable C++ constructors before engine startup. This flag correction does not convert legacy library floating-point behavior; mixed-ABI correctness is still a risk. The existing ELF gate and real-engine QEMU smoke test remain mandatory. No physical compatibility or release is claimed.

## Visible controls and menu navigation

The target now draws thin directional and fire outlines plus inventory/map/pause targets in the same coordinates as touch hit testing. Wheel and Previous/Next navigate up/down outside normal gameplay, and change weapons during gameplay. Centre retains the engine's jump/confirm mapping. Mode transitions clear old directional/weapon pulses. The overlay is always visible for now; Bluetooth mappings are unchanged. Tests cover overlay coordinates and menu transition clearing. Touch-release recovery, controller-specific overlay hiding, and physical validation remain outstanding. No playable release is claimed.

## Touch release recovery and controller presentation

The input adapter now observes the kernel hyn_ts touchscreen (or Q2_TOUCHDEV override), without grabbing it, and clears missed touch releases after 300 ms. It falls back to the firmware socket if the event device cannot be opened. A non-neutral Bluetooth packet hides the overlay until the next local touch/button/wheel action. This is last-input-mode detection, not Bluetooth connection detection. Host tests exercise cancellation and mode switching; hardware permissions and event delivery remain unverified. QEMU startup remains a separate required gate.

## Black-screen launch prevention

Compared with Carbon-66/Q2-ClassiCube q2/Window_Q2.c and q2/Platform_Q2.c: Cave Story now opens the framebuffer before engine startup, detects the stock two-page 320x375 layout, draws to the hidden page and pans at a paced interval, restoring the original page on exit. If panning fails it attempts a visible-page fallback. Startup writes launch.log (and preserves launch-previous.log), checks mandatory game data, and disables desktop focus suspension in the Q2 target. The QEMU gate now requires ten consecutive visibly non-black title-screen frames rather than counting arbitrary frames; timeout diagnostics print engine and launch logs. This is not a physical framebuffer test and the new CI result is unverified. The previous QEMU job was still in progress and its logs could not be fetched.

## Audio-thread startup blocker

Run 47234424695 reached graphics, sprites and fonts, then failed SDL audio thread creation even with the dummy driver. The new QEMU path runs the actual NXEngine mixer synchronously in bounded blocks, without a device or thread. The normal ALSA path is retained; if both SDL audio drivers fail, the same silent mixer keeps the game responsive rather than hanging at startup. Fatal startup screens no longer wait indefinitely for input. This fallback is silent, not proof of working hardware audio, and the physical SDL/ALSA thread issue remains to be tested. Startup logs are uploaded even when CI fails. The visible-title gate remains mandatory.

## ClassiCube control consistency

Compared Q2_KeyFor in Carbon-66/Q2-ClassiCube/q2/Window_Q2.c: Centre and Play confirm in menus, Previous backs out, Return pauses/backs out, wheel scrolls, and side buttons switch weapons in gameplay. Next remains down in menus as a convenience. SIGTERM/SIGINT/SIGHUP now request normal engine exit through SDL_QUIT, allowing framebuffer and socket cleanup; stale socket recovery only removes an endpoint after a connection-refused probe. Tests cover menu mapping. Packaging excludes runtime logs and generated sound cache. Physical shutdown and remapped NXEngine keys still need testing; icons and asset redistribution permission are not yet verified.

## Packaging validation and physical-button overlap

Run 47250908890 passed the target startup job but failed the host input regression: releasing Play erroneously cleared Centre's held jump. Each physical button now owns its own held action; shared actions are combined rather than cleared by another button's release. The user-supplied title wordmark replaces only pane.png. CI builds and checks the complete standalone ZIP locally after startup, without publishing the unverified game assets. The package is not a public release.

## Touch controller appearance

The overlay now follows q2-pico8's cross-shaped, translucent slate D-pad, white arrows, round O (jump) and X (shoot) buttons, blue pressed feedback, and compact inventory/map/menu pills. Shared geometry keeps artwork and hit areas aligned. The physical clickwheel/button mapping is unchanged, and Bluetooth still hides the overlay. The game retains its native 320x240 picture centered in the 375x320 landscape view. Touch layout and blended drawing have regression tests. Reference: lampsonlnguyen/q2-pico8 src/q2_input.c and src/q2_platform.c.

### Cave Story overlay refinement

The PICO8-inspired overlay is replaced by a smaller 66 px pixel cross, stepped action buttons with jump/fire pictograms, and compact inventory/map/pause icons. Muted charcoal and warm ivory keep the game visible; held actions use amber. Physical and Bluetooth mappings are unchanged. Geometry and hit-target tests were updated; physical display review is pending.

## Performance pass 1

Physical beta feedback reported slow startup and gameplay. Removed redundant framebuffer sleep (engine already owns the tick clock), made the engine deadline advance at fixed intervals with bounded catch-up, reused the SDL conversion surface and bypassed conversion for matching 32-bit RGB surfaces, and shortened failed audio-open retry delays from 2 seconds to 160 ms. These are source-confirmed inefficiencies, not measured speedups. First-run sound synthesis (sndcache.pcm and drum.pcm) remains a likely startup bottleneck; collect launch.log and debug.txt on first and second launch. No gameplay timing constants or controller mappings changed. Hardware testing required.

## Native audio repair

Physical beta reported no sound. SDL audio thread failures previously fell back to silent mixing; the Q2 DAC also needs explicit PCM mode and unmute. Native ALSA now uses the existing NXEngine mixer with nonblocking writes, retrying device open during gameplay, honors jack/Bluetooth/USB routes, reads actual mono/swap integers, and mutes the DAC on close. Reference: Carbon-66/Q2-ClassiCube/q2/Audio_Q2.c. QEMU smoke intentionally remains silent. Hardware audio, underrun behavior and route compatibility remain unverified.

## Performance pass 2 and silent-audio fix (v0.2.0-beta)

Profiled on a host build of the exact target engine (same patches, SDL dummy video, scripted input; `q2 perf` lines below come from the same code on the Q2).

- **Silent audio root cause:** SDL_MixAudio takes its format from an opened SDL audio device; the Q2 path never calls the real SDL_OpenAudio, so every sslib channel mixed to silence. `SDL_MixAudio` is now wrapped with a direct S16 mixer. With a PCM open, mixing is paced by `snd_pcm_avail_update` (DAC clock) instead of SDL_GetTicks, so the mixer cannot drift and nonblocking writes no longer drop blocks.
- **Music hitches:** Organya synthesised 2 s of 16-channel audio in one tick (worst host tick 9.8 ms, roughly ten times that on the Q2) and two buffers at every music change. Generation is now incremental (a few beats per tick, at least twice real time) with 600 ms buffers; output samples are unchanged. Worst host org step: 0.3 ms.
- **Frame output:** the RGB565 engine surface is rotated and expanded through two 256-entry tables in one pass, composed per row in cached memory and copied to the framebuffer once; the touch overlay is a premultiplied layer rebuilt only when its state changes; the framebuffer is never read; static borders are rewritten only when a page's overlay geometry changes. Host present cost fell from 0.285 to 0.18 ms; the bigger Q2 gain is removing the uncached framebuffer reads.
- **First launch:** `sndcache.pcm` and `drum.pcm` are generated at package time (`tools/sound-cache-host.cpp`); they are byte-identical to the engine's own output.
- **Measurement:** `launch.log` gets a `q2 perf:` line every 10 s (ticks/s, average and worst tick, ticks over 20 ms). Host: 50.0 ticks/s, average 0.4 ms.

Hardware frame timing and audio routes still need confirmation on a Q2.
