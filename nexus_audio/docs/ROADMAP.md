# NEXUS AUDIO roadmap

Status labels: **not started**, **in progress**, **verified**. A task is only verified when its stated acceptance evidence exists.

## Stage 0 — project isolation and design
- [x] Create independent `nexus_audio/` directory on `nexus-audio` branch.
- [x] Define product scope and non-goals.
- [x] Specify FL-inspired workspace and controller model.
- [x] Add standalone host build.
- [x] Add deterministic mixer tests and dedicated Debug CI.
- [x] Specify versioned NXA project container and implement binary v1 snapshot serializer with checksum validation.
- [x] Add requirement-to-test traceability matrix.

## Stage 1 — PS4 AudioOut proof
- [x] Inspect AudioOut API declarations and compile against pinned OpenOrbis v0.5.4 headers.
- [x] Build a minimal native output probe without involving the Game Hub app (ELF/OELF/eboot produced in CI).
- [ ] Confirm 48 kHz and accepted grain sizes on the physical console.
- [ ] Confirm audible output, blocking behavior, port ownership and shutdown on hardware.
- [ ] Run physical-console stability test and publish measurements.

Exit criterion: reproducible audio output on the actual target with documented error handling and no unexplained dropouts.

## Stage 2 — real-time engine foundation
- [x] Add bounded SPSC command queue for track and master parameter updates.
- [x] Bound command application to 64 commands per audio block.
- [x] Test full 128-track summing and zero C++ heap allocations in the render call.
- [ ] Add preallocated block pool and output conversion.
- [ ] Add render deadline and underrun telemetry.
- [ ] Add sample-accurate transport clock.
- [ ] Add stereo source support and deterministic summing tests.

Exit criterion: long-running engine test with zero allocations/locks in the render path and measured deadline headroom.

## Stage 3 — media and arrangement
- [ ] WAV parser and metadata validation.
- [ ] Background decode and streaming cache.
- [ ] Audio clip timeline and transport.
- [~] Versioned NXA v1 save/load for Playlist, Piano Roll, Channel Rack steps, BPM and metronome (PS4 integration build and hardware filesystem check pending).\n- [ ] Autosave generations, recovery and Save As.
- [ ] Export/render-to-WAV path.

## Stage 4 — pattern workflow
- [ ] Pattern and Channel Rack model.
- [x] Fixed-capacity MIDI note model and initial Piano Roll editing (group tools and viewport navigation); persistence/audio integration pending.
- [ ] Step Sequencer.
- [~] Session-only bounded undo/redo snapshot history (32 states; undo history is not persisted).
- [ ] Automation lanes and persistent undo/redo history.

## Stage 5 — Mixer and DSP
- [ ] Track insert chain and routing graph.
- [ ] Bus and FX return model.
- [ ] EQ, compressor, delay, reverb and saturation.
- [ ] Master metering and optional safety limiter.
- [ ] Performance profiling under realistic project loads.

## Stage 6 — NXA plugins
- [ ] Freeze ABI, lifecycle, parameter and state contracts.
- [ ] Build a native example plugin and test host.
- [ ] Validate crash containment and plugin scan isolation.
- [ ] Add version compatibility and signing/trust policy.

## Stage 7 — user interface
- [x] Native SDL2 workspace shell and transport UI state.
- [x] Initial Playlist, Channel Rack and Piano Roll panels.
- [~] Keyboard/mouse shortcuts and editing gestures (partial; see UX_SPEC.md).
- [~] DualShock 4 button/focus navigation (initial map; physical verification pending).
- [ ] Mixer and Browser functional controls.
- [ ] Dock/floating window manager and responsive scaling.
- [ ] Complete controller remapping and stick navigation.

## Release gate

A release candidate requires:
- successful clean build and automated tests;
- physical PS4 launch and audio output verification;
- project save/load and recovery tests;
- long-duration playback test with telemetry;
- documented known limitations and a reproducible build artifact.
