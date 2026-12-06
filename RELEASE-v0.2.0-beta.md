# Cave Story v0.2.0-beta

Performance and sound release for Shanling Q2 / Q2 Pod. Download `q2-cavestory-v0.2.0-beta.zip` and extract its hidden `.cavestory` folder to the SD card root (back up existing saves first; save files are not in the ZIP).

## Changes since v0.1.0-beta

- **Sound fixed.** The engine's mixer was silent: SDL's mixer needs an opened SDL audio device, which the Q2 build never opens. Music and effects are now mixed directly as 16-bit stereo and written to ALSA paced by the DAC clock (no drift, underruns or dropped blocks).
- **No more music hitches.** Organya music was synthesised two seconds at a time inside a single game tick, stalling the game every couple of seconds and at every music change. Music is now rendered a few beats per tick, with 600 ms buffers.
- **Faster frame output.** The 16-bit game picture is rotated and colour-expanded in one pass straight from the engine surface, rows are composed in cached memory, the touch overlay is pre-rendered and only re-drawn when a button changes, and the framebuffer is never read back. Black borders are written only when needed.
- **Steady 50 Hz.** The extra frame-pacing sleep is gone, and ticks follow a fixed deadline with bounded catch-up.
- **Faster first launch.** Sound-effect and drum caches are generated at package time instead of on the Q2.
- `launch.log` now prints a line every 10 s: ticks per second (target 50), average and worst tick time, and ticks over 20 ms. Please include it when reporting performance.

## Not yet verified on hardware

Real Q2 frame rate, audio through jack/Bluetooth/USB, save/load and long sessions. Host benchmarks and the QEMU title-screen test pass; QEMU does not measure speed. Original game data redistribution terms are not independently verified.

Hold Return to exit.
