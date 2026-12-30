# NEXUS AUDIO roadmap

Status labels: **not started**, **in progress**, **verified**. A task is verified only when its stated acceptance evidence exists. Cross-build evidence is not physical-console evidence.

## Stage 0 — project isolation and design
- [x] Create independent `nexus_audio/` directory on `nexus-audio` branch.
- [x] Define product scope and non-goals.
- [x] Specify FL-inspired workspace and controller model.
- [x] Add standalone host build and deterministic mixer tests.
- [x] Specify and implement NXA v1 binary snapshot serialization with checksum validation.
- [x] Add requirement-to-test traceability matrix.
- [x] Add fixed-capacity Playlist and Piano Roll editor models with host tests.
- [x] Add bounded session-only editor undo/redo with host tests.

## Stage 1 — PS4 native UI packaging proof
- [x] Build native SDL2 workspace shell with OpenOrbis v0.5.4.
- [x] Correct FSELF generation so OELF remains an intermediate artifact.
- [x] Verify executable output and produce a PKG in CI.
- [x] Add Playlist multi-selection and group edit commands.
- [x] Add Piano Roll multi-selection and group edit commands.
- [x] Add NXA save/load integration, startup load, and periodic autosave code paths.
- [ ] Launch on the physical target console and verify stable rendering.
- [ ] Verify physical DualShock 4 mapping and keyboard/mouse input.
- [ ] Verify project save/load and autosave recovery on the console filesystem.

Current build evidence: PS4 UI build and PKG artifact [52732475274](https://github.com/smXy-mus/-4/actions/runs/52732475274), source commit `1f2810df4375e1c2190ed47db529214a5a31caf2`; host tests [52732475331](https://github.com/smXy-mus/-4/actions/runs/52732475331) and Core/SDL [52732475375](https://github.com/smXy-mus/-4/actions/runs/52732475375) passed on code commit `1f2810d`. Later branch HEAD `3ea4f3dbe7552315d59ba36b11630aefcead3653` contains documentation-only changes. This proves cross-compilation, FSELF verification, packaging and host tests, not physical launch.

## Stage 2 — PS4 AudioOut proof
- [x] Inspect AudioOut declarations and compile a minimal native probe against pinned OpenOrbis headers.
- [x] Document the OpenOrbis AudioOut API contract, proposed worker ownership, buffer boundary and hardware acceptance matrix in `PS4_AUDIOOUT_BACKEND.md`.
- [ ] Confirm supported 48 kHz configuration and grain sizes on hardware.
- [ ] Confirm audible output, blocking behavior, port ownership and shutdown on hardware.
- [ ] Run repeated physical-console stability tests and publish measurements.

Exit criterion: reproducible audio output on the actual target with documented error handling and no unexplained dropouts.

## Stage 3 — real-time engine foundation
- [x] Add bounded SPSC command queue for track/master parameter updates.
- [x] Bound command application to 64 commands per audio block.
- [x] Test 128-track summing and zero C++ heap allocations in the host render call.
- [x] Add bounded immutable mixer-graph snapshot publication into audio-owned renderer state.
- [x] Add preallocated 256-frame planar-to-interleaved render pipeline for the output worker.
- [x] Add opt-in PS4 AudioOut probe worker with F10 start/stop and join-before-close lifecycle.
- [ ] Verify audible output and repeated open/close on physical PS4 hardware.
- [~] Replace the host software path's diagnostic source with scheduled Piano Roll notes and a fixed 64-voice sine instrument; the PS4 AudioOut probe remains a separate diagnostic tone.
- [x] Add bounded planar-to-interleaved float-stereo conversion adapter with host tests.
- [ ] Add render deadline and underrun telemetry.
- [x] Add integer-rational sample-accurate transport clock with exact PPQ phase accumulation and host tests.
- [x] Add bounded sample-offset scheduling from Playlist pattern clips and Piano Roll notes, including note-on/off ordering and block-boundary handling.
- [x] Connect scheduler events to a fixed-voice wavetable sine instrument and the preallocated typed-mixer output pipeline; host-tested end to end.
- [~] Publish bounded immutable Playlist/Piano Roll/mixer-graph snapshots from the PS4 UI to the AudioOut worker; the worker now renders scheduled pattern notes through PatternPlaybackPipeline when transport is running. Cross-build and physical audio verification pending.
- [ ] Add stereo source support.
- [ ] Integrate the engine with the PS4 AudioOut backend after hardware probe acceptance.

Exit criterion: long-running test with zero allocations/locks in the render path and measured deadline headroom.

## Stage 4 — arrangement and media
- [x] Fixed-capacity Playlist clip model and group editing.
- [x] NXA v1 persistence for Playlist clips, Piano Roll notes, Channel Rack steps, BPM and metronome.
- [x] Add bounded RIFF/WAVE metadata reader with chunk-order handling, odd-byte padding, PCM/IEEE-float format checks and malformed-file rejection; integrate it into Browser metadata inspection with host tests.
- [~] SDL_LoadWAV + SDL_AudioCVT path decodes supported WAV files for preview and converts to 48 kHz float stereo; full media metadata model and playlist sample source integration remain open.
- [ ] Background decode and streaming cache.
- [ ] Audio clip model connected to decoded media and transport.
- [ ] Save As, autosave generations and recovery-choice flow.
- [ ] Export/render-to-WAV path.

## Stage 5 — pattern workflow
- [x] Fixed-capacity MIDI note model and initial Piano Roll editing.
- [x] Eight-row, 16-step Channel Rack editor state.
- [x] Session-only bounded undo/redo.
- [ ] MIDI file import/export.
- [ ] Piano Roll copy/paste, quantize, scale highlighting and active snap-grid behavior.
- [ ] Automation lanes and persistent undo/redo history.

## Stage 6 — Mixer and DSP
- [x] Legacy 128-strip mixer routing with feedback-cycle rejection and NXA v4 persistence (editor state only).
- [x] Typed 128-track / 32-bus / 16-FX-return graph with four sends per node and mixed-node cycle rejection.
- [x] NXA v5 persistence for typed graph, bus/FX channel controls and v4-to-v5 migration.
- [x] Add a stable 52-entry built-in effect catalogue, bounded effect instances and two insert slots per playable track in both mixer render paths; host tests verify real signal change and zero render allocations.
- [x] NXA v9 persistence for six Playlist-track synth selections, 18 synth controls per track, two effect slots per track, audio clip source trim offsets and v1-v8 migration.
- [~] Expose a 52-effect picker and four-parameter/wet-dry editor in the PS4 Mixer; add 32 named processing presets. Current modules share a smaller set of DSP families, with convolution IR loading, analytic frequency shifting and FFT spectral freeze still prototype-level.
- [x] Two fixed insert slots per mono track in the host AudioEngine, with bounded SPSC parameter handoff.
- [x] Low-pass, peak-envelope compressor, normalized saturation and mono feedback delay DSP.
- [x] Host tests for effect output, parameter validation, queued updates and delay continuity across 1024-frame chunks.
- [x] Host AudioEngine typed-graph renderer: realtime Track/Bus/FX-return summing, four parallel sends, per-node gain/pan/mute, graph-aware solo reachability, bounded topological traversal and 256-frame workspace chunks; host tests verify routing, Bus solo behavior and zero render allocations.
- [~] Parametric filter, delay and reverb effect families are present in the built-in catalogue/runtime; studio-grade EQ, long-tail reverb, convolution IRs and optional safety limiter remain open.
- [x] Persist the typed bus/FX graph and channel controls in NXA v5.
- [x] Expose typed Bus and FX Return gain/pan/mute/solo/output plus all four independently selectable send slots, editable send levels and cycle-safe destinations in paged PS4 Mixer banks; mouse, keyboard and DS4 input share MixerGraphModel.
- [ ] Connect the host-tested typed graph renderer and mixer/insert controls to the PS4 UI and AudioOut after hardware probe acceptance.
- [ ] Performance profiling under realistic project loads.

## Stage 7 — NXA plugin system
- [x] Define stable built-in effect IDs, descriptors, parameter ranges and a bounded real-time instance interface.
- [x] Add 52 selectable built-in effect modules and two mixer insert slots per playable track.
- [x] Persist effect IDs, enable state, parameters and wet/dry mix in NXA v6; NXA v8 adds sample clip trim offsets and preserves v1-v7 migration.
- [~] Add mixer picker and parameter editor for built-in effects; several advanced modules still share prototype DSP implementations.
- [ ] Freeze a separate third-party plugin ABI, lifecycle and state contract.
- [ ] Build a native example third-party plugin and test host.
- [ ] Validate crash containment and plugin scan isolation.
- [ ] Add version compatibility and signing/trust policy.

## Stage 8 — UI completion
- [x] Native SDL2 workspace shell and transport UI state.
- [x] Initial Playlist, Channel Rack and Piano Roll panels.
- [~] Keyboard/mouse editing gestures and shortcuts (partial)
- [x] Add per-track selectors for five built-in synth engines and publish selections to the AudioOut worker.
- [x] Add 18 editable per-track synth controls (ADSR, filter, dual oscillators, unison, detune, FM, noise and LFO) to the AudioOut path and NXA v9.
- [x] Add 20 factory synth presets and mouse/keyboard/DualShock preset navigation.
- [x] Add an 18-control oscillator lab with dual oscillator shape/mix, detune, unison, pulse width, sub, FM, noise, LFO and filter envelope; host-tested signal changes and NXA v9 round-trip.
- [x] Add parametric 3-band EQ and vocal-presence EQ DSP modules.
- [x] Add 32 factory processing presets for vocal, dynamics, EQ, saturation, chorus, reverb and delay.
- [x] Add Browser WAV import-to-Playlist, bounded UI-thread predecode, real waveform cache and sample-accurate bar scheduling through track inserts and routing.
- [x] Add non-destructive left-edge source trim, arrangement right-edge resize and NXA v8 trim persistence.
- [~] Playlist sample playback currently downmixes to mono for the existing mono-track mixer input; stereo track input and time-stretch remain open.
- [~] Add two insert FX slot buttons, 52-effect picker and mouse-accessible parameter/wet-dry editor.
- [~] DualShock 4 button navigation (initial mapping; physical verification pending).
- [x] Playlist/Piano Roll copy/paste and context menus.
- [~] Mixer functional controls (legacy inserts plus editable paged Bus/FX banks; no realtime audio processing yet).
- [~] PS4 Browser scans project, USB 0/1 and system data folders; supports WAV filtering, folder navigation, sample audition through AudioOut, and copying USB WAVs into the project sample library. Playlist sample placement and persistent media references remain open.
- [~] Add bounded five-window geometry model with z-order, title dragging, resize constraints, validated layout save/restore state and host tests; SDL now renders all visible Playlist, Rack, Piano, Mixer and Browser workspaces independently, routes pointer input to the topmost window, and supports independent move/resize with persisted geometry. Default layout opens Playlist, Rack, Piano and Mixer as separate panels; Browser opens on demand. Title bars have close/hide controls and function-key/tab reopen; scaled mouse and wheel events target the topmost window. Physical-console verification remains open.
- [ ] Complete controller remapping and stick navigation.

## Beta acceptance

See [BETA_TEST_PLAN.md](BETA_TEST_PLAN.md) for the console acceptance matrix. The current source is still a development candidate: recording, real Playlist audio clips, dockable/resizable windows and physical PS4 validation remain incomplete.

## Release gate

A release candidate requires:
- clean host tests and reproducible PS4 build;
- physical PS4 launch and controller/input verification;
- audible audio output and shutdown/relaunch stability;
- project save/load and recovery tests on hardware;
- long-duration playback test with telemetry;
- documented known limitations and a reproducible build artifact.
