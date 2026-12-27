# NEXUS AUDIO

NEXUS AUDIO is a native PS4 digital audio workstation (DAW) project, developed independently from PS4 Game Hub in this directory and on the `nexus-audio` branch.

The product direction is a pattern-based workflow with an original interface inspired by the *workflow and broad panel arrangement* of FL Studio: Channel Rack, Playlist, Piano Roll, Mixer, Browser, transport and floating tool windows. No FL Studio artwork, assets, branding, or proprietary code is used.

## Status — early engineering scaffold

Implemented in this branch:
- isolated project directory and standalone host CMake build;
- fixed-capacity 128-track stereo summing engine;
- per-track gain, balance pan, mute and solo;
- master gain;
- bounded SPSC command queue for runtime parameter handoff at audio-block boundaries;
- deterministic host tests for mixing, parameter clamping, queued updates, bounded command work, all 128 tracks and zero C++ heap allocations in the render call;
- separate GitHub Actions host-test workflow;
- versioned NXA project-container specification;
- minimal native PS4 AudioOut sine probe, successfully compiled with the pinned OpenOrbis v0.5.4 toolchain into ELF/OELF/eboot artifacts.

Not implemented or verified yet:
- a production PS4 audio backend integrated with the DAW engine;
- audible output or physical PS4 launch verification of the probe;
- installable PKG for NEXUS AUDIO;
- audio recording, clip playback, MIDI and project serializer;
- DAW UI, plugin loading, built-in effects and instruments.

A passing host test or PS4 cross-build is not evidence that the audio probe is audible on the console. The next platform gate is physical output verification before expanding the engine.

## Build and test on a desktop host

Requirements: CMake 3.16+ and a C++17 compiler.

```sh
cmake -S nexus_audio -B nexus_audio/build -DCMAKE_BUILD_TYPE=Debug
cmake --build nexus_audio/build --parallel 2
ctest --test-dir nexus_audio/build --output-on-failure
```

Debug is used so the current assertion-based tests remain active.

## Build the PS4 AudioOut probe

With the pinned OpenOrbis toolchain configured in `OO_PS4_TOOLCHAIN`:

```sh
make -C nexus_audio/ps4
```

The CI artifact includes `audio_probe.elf`, `audio_probe.oelf` and `eboot.bin`. It is not a PKG installer. See [PS4 AudioOut probe notes](docs/PS4_AUDIO_PROBE.md).

## Directory map

- `include/nexus/`: public engine interfaces.
- `src/`: engine implementation.
- `tests/`: host-side deterministic tests.
- `ps4/`: minimal native console audio probe.
- `docs/`: product, UX, architecture and platform research.
- `CMakeLists.txt`: standalone build; it does not alter the Game Hub build.

## Product constraints

- Target console: PS4 Slim CUH-2208B, firmware 14.05 with GoldHEN.
- Initial console output target: 48 kHz; public PS4 AudioOut research indicates this is the supported path to validate first.
- Internal sample format: float32.
- 128 audio tracks are an architectural target, not a promise that 128 tracks with arbitrary heavy effects will run in real time.
- Audio callback code must not allocate, lock, perform file I/O, or wait on UI/plugin work.
- WAV streaming and project loading belong on worker threads with bounded handoff to the audio thread.
- Native NXA plugins are a future project-specific ABI; Windows VST2/VST3 binaries are not directly loadable on PS4.

See [product scope](docs/PRODUCT_SCOPE.md), [FL-inspired UX specification](docs/UX_SPEC.md), [audio architecture](docs/AUDIO_ARCHITECTURE.md), [PS4 platform feasibility](docs/PS4_PLATFORM_RESEARCH.md), [PS4 probe notes](docs/PS4_AUDIO_PROBE.md), [NXA project format](docs/PROJECT_FORMAT.md), [test matrix](docs/TEST_MATRIX.md), and [roadmap](docs/ROADMAP.md).
