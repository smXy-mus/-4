# NEXUS AUDIO test matrix

This matrix separates host tests, cross-build evidence and hardware-only acceptance. A CI pass is never a physical-console test.

| Requirement / behavior | Implementation | Verification | Current evidence |
|---|---|---|---|
| 128-track stereo summing | `AudioEngine::process` | Mix all 128 inputs and compare output | Host test |
| Track gain, pan, mute and solo | Track controls | Endpoint, mute and solo assertions | Host test |
| Master gain and finite-value handling | Master controls | NaN sanitization and output checks | Host test |
| Master meter peak/RMS/clipping telemetry | `AudioEngine::process` and `process_routed` | Verify post-master-gain L/R peak and RMS, per-channel over-full-scale count, block counter | Host test |
| Planar-to-interleaved AudioOut conversion | `AudioOutputAdapter::interleave_float_stereo` | Verify L/R ordering, non-finite sanitization, zero-frame handling and 256-frame bound | Host test |
| Invalid track index rejected | Track control API | Boundary index assertions | Host test |
| Runtime parameter handoff | Bounded SPSC command queue | Next-block application test | Host test |
| Bounded command work per block | 64-command application limit | 101 queued updates across two blocks | Host test |
| SPSC queue capacity and wrap | `SpscQueue` | Full, empty, pop, wrap and reuse | Host test |
| No C++ heap allocation in mixer block | Fixed arrays and `process()` | Global new/new[] counter around render | Host test |
| Low-pass insert DSP | `DspChain` / `AudioEngine::process` | Impulse response decay values | Host test |
| Compressor insert DSP | `DspChain` / `AudioEngine::process` | Threshold/ratio output assertion | Host test |
| Saturation insert DSP | `DspChain` / `AudioEngine::process` | Normalized tanh output assertion | Host test |
| Delay insert DSP | `DspChain` / `AudioEngine::process` | Wet/dry impulse and feedback-delay checks | Host test |
| Insert config validation | `DspChain::valid` | Reject invalid values and multiple delay slots | Host test |
| Delay continuity across render chunks | `AudioEngine::process` | 1024-sample chunk-boundary continuity assertion | Host test |
| Queued insert update | SPSC track-control command | Effect config applied at next render block | Host test |
| Typed track/bus/FX routing | `MixerGraphModel` | Build mixed-node routes and inspect destinations | Host test |
| Mixed-node feedback rejection | `MixerGraphModel` | Reject cycles spanning tracks, buses and FX returns | Host test |
| Bus and FX-return controls | `MixerGraphModel` / `ProjectStore` | Range validation and NXA v5 round-trip | Host test |
| Graph-aware Bus solo | `AudioEngine::process_routed` | Solo a Bus fed by one track and verify unrelated direct track is silent | Host test |
| FX Return solo path isolation | `AudioEngine::process_routed` | Solo an FX Return reached by a parallel send; verify the source's unrelated main route and another track do not leak to Master | Host test |
| NXA v5 typed graph persistence | `ProjectStore` | Save/load mixed track-bus-FX routes and channel controls | Host test |
| NXA v4 to v5 migration | `ProjectStore` | Load v4 fixture with typed graph defaults | Host test |
| Invalid persisted typed graph | `ProjectStore` | Reject invalid types, mixed-node cycles, NaN send levels and invalid bus controls | Host test |
| Playlist clip editing | `PlaylistModel` | Create, select, move, resize, duplicate, delete and bounds | Host test |
| Playlist multi-selection | `PlaylistModel` | Rectangle/additive/toggle selection and bounded group edits | Host test |
| Piano Roll note editing | `PianoRollModel` | Create, select, move, resize, transpose, velocity, duplicate, delete and bounds | Host test |
| Piano Roll multi-selection | `PianoRollModel` | Multi-select, group operations and selection clearing | Host test |
| Bounded editor undo/redo | `FixedHistory<EditorSnapshot, 32>` | Undo, redo, branch truncation and capacity rollover | Host test |
| NXA v1 serialization | `ProjectStore` | Round-trip, CRC corruption, invalid BPM, truncated/invalid input | Host test |
| Model state import/export | Playlist/Piano Roll models | Restore state and reconstruct IDs | Host test |
| Native SDL2 PS4 UI build | OpenOrbis SDL2 + PS4 Makefile | Clean cross-build, executable format checks and PKG packaging | Passed on source commit `1fc769b92cfbbba36c0eb5e8005df552dcb888b2`, Actions run [52227384237](https://github.com/smXy-mus/-4/actions/runs/52227384237) |
| FSELF output | `create-fself` build step | Check `eboot.bin` FSELF magic | Passed in run [52227384237](https://github.com/smXy-mus/-4/actions/runs/52227384237) |
| UI-to-audio engine integration | Not implemented | End-to-end editor transport renders audio | Not implemented |
| Bus/FX graph persistence | `ProjectStore` NXA v5 | Save/load typed graph and v4 migration fixture | Host test |
| Bus/FX realtime audio summing | `AudioEngine::process_routed` | Render track -> bus -> FX return -> master signal path | Host tests |
| PS4 UI insert controls | Not implemented | Edit an insert on console and hear its processing | Not implemented |
| Audible 48 kHz output | PS4 AudioOut backend | Physical console listen test and return-code capture | Not implemented |
| AudioOut shutdown/relaunch stability | PS4 AudioOut backend | Repeated console runs | Not implemented |
| Keyboard/mouse end-to-end behavior | SDL2 UI event handling | Physical PS4 interaction test | Not hardware-verified |
| DualShock 4 physical mapping | SDL joystick polling | Confirm button indices and repeat behavior on target | Not hardware-verified |
| Project save/load on console filesystem | NXA v1 integration in UI | Save, restart, load, corrupt-file and recovery tests on PS4 | Cross-build passed; hardware test pending |
| Autosave recovery | 60-second autosave + startup fallback | Physical interruption/relaunch test | Code path present; hardware test pending |

## Automated test commands

Host:

```sh
cmake -S nexus_audio -B nexus_audio/build -DCMAKE_BUILD_TYPE=Debug
cmake --build nexus_audio/build --parallel 2
ctest --test-dir nexus_audio/build --output-on-failure
```

PS4 SDL2 UI cross-build (audio deliberately disabled):

```sh
make -C nexus_audio/ps4 clean
make -C nexus_audio/ps4
```

## Acceptance rules

- Host tests prove deterministic host behavior only.
- Cross-compilation proves that the selected SDK declarations and linker inputs produce the executable/package; it does not prove launch.
- FSELF magic and PKG packaging checks prove artifact structure only.
- Physical audio output requires a real console, audible confirmation, return-code capture and repeated-run evidence.
- A feature without implementation or evidence remains explicitly not implemented or hardware-unverified.

| Mixer graph snapshot handoff | `AudioEngine::post_graph_snapshot` + snapshot-driven `process_routed` | Verify copied snapshot isolation, newest queued snapshot adoption, queue-full behavior and zero render allocations | Host test |

| Engine-to-device render pipeline | `AudioOutputPipeline::render` | Verify graph snapshot consumption, stereo interleaving, 256-frame bound and zero render allocations | Host test |

| PS4 AudioOut diagnostic tone | F10 starts/stops opt-in 440 Hz probe | Verify port open, audible stereo output, stop/join/close and error reporting on PS4 Slim | Physical console required; not yet verified |
