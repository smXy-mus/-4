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
| SDL2 UI platform link compatibility | `nexus_audio/ps4/audio_probe.cpp` + PS4 Makefile | Pinned OpenOrbis v0.5.4 cross-build and FSELF header check | Passed on commit `4cf2b06` (run [52183567998](https://github.com/smXy-mus/-4/actions/runs/52183567998)) |
| Audible output at 48 kHz | PS4 AudioOut backend | Physical console listen/test | Not implemented |
| AudioOut port shutdown and relaunch stability | PS4 AudioOut backend | Repeated console runs | Not implemented |
| NXA v1 project snapshot | `ProjectStore` + Playlist/Piano Roll state import/export | Host save/load, field round-trip, invalid BPM and checksum-corruption tests | Host tests passed on commit `b5703d1`; PS4 integration build pending |
| Fixed-capacity Piano Roll note editing | `PianoRollModel` | Host tests for draw, select, move, resize, transpose, velocity, multi-select, group operations and bounds | Host tests passed on commit `b4d1114` |
| Bounded editor undo/redo | `FixedHistory<EditorSnapshot, 32>` | Host tests for undo, redo, branch truncation and capacity rollover | Host tests passed on commit `62eeb5a` |
| DAW panel rendering and initial controller navigation | SDL2 UI prototype | Cross-build, then physical PS4 visual/input check | Cross-build passed on `b4d1114` (run [52222021656](https://github.com/smXy-mus/-4/actions/runs/52222021656)); physical console check pending |

| Playlist multi-select and group edits | `PlaylistModel` + SDL2 marquee input | Host tests for rectangle selection, additive/toggle selection, bounded group move/resize, duplicate and delete | Host tests passed on `b8bc2391`; PS4 UI cross-build passed on `dca5c560` |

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
