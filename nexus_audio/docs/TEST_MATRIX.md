# NEXUS AUDIO test matrix

This matrix separates automated evidence from hardware-only evidence. A CI pass must never be reported as a physical-console test.

| Requirement / behavior | Implementation | Verification | Current evidence |
|---|---|---|---|
| 128 audio input slots | `AudioEngine::kMaxTracks` | Mix all 128 inputs | Host test |
| Stereo sum at unity | `AudioEngine::process` | Centre-pan sample comparison | Host test |
| Track gain and balance pan | Track controls | Left/right endpoint assertions | Host test |
| Mute and solo | Track controls | Muted track excluded; solo isolates | Host test |
| Master gain and finite-value handling | Master controls | NaN sanitization and output check | Host test |
| Invalid track index rejected | Track control API | Boundary index assertions | Host test |
| Runtime UI-to-audio parameter handoff | SPSC command queue | Next-block application test | Host test |
| Bounded command work per block | 64-command application limit | 101 queued updates across two blocks | Host test |
| SPSC queue capacity and wrap | `SpscQueue` | Full, empty, pop, wrap and reuse | Host test |
| No C++ heap allocation in mixer block | Fixed arrays and `process()` | Global new/new[] counter around render | Host test |
| SDL2 UI platform link compatibility | `nexus_audio/ps4/audio_probe.cpp` + PS4 Makefile | Pinned OpenOrbis v0.5.4 cross-build | In progress; latest result pending |
| Audible output at 48 kHz | AudioOut probe | Physical console listen/test | Not yet tested |
| Port shutdown and relaunch stability | AudioOut probe | Repeated console runs | Not yet tested |
| NXA project serialization | NXA format specification | Parser/serializer fixtures | Not implemented |
| DAW panel rendering and initial controller navigation | SDL2 UI prototype | Cross-build, then physical PS4 visual/input check | Prototype implemented; hardware check pending |

## Automated test commands

Host engine:

```sh
cmake -S nexus_audio -B nexus_audio/build -DCMAKE_BUILD_TYPE=Debug
cmake --build nexus_audio/build --parallel 2
ctest --test-dir nexus_audio/build --output-on-failure
```

PS4 SDL2 UI cross-build (audio deliberately disabled):

```sh
make -C nexus_audio/ps4
```

## Acceptance rules

- Host tests prove deterministic host behavior only.
- Cross-compilation proves the selected SDK declarations and linker inputs are sufficient to produce the probe executable.
- Physical audio output requires a real console, audible confirmation, return-code capture and repeated-run evidence.
- A feature without implementation or tests remains explicitly not implemented.
