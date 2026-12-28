# Audio architecture

## Current implementation

## Sample-accurate transport clock

TransportClock is a fixed-state, integer-rational timeline clock with 960 PPQ ticks per quarter note. It converts rendered sample counts to musical ticks using a numerator of BPM × PPQ and a denominator of sample rate × 60, retaining the fractional remainder between blocks. This avoids floating-point drift when audio callbacks use irregular block sizes. The clock reports the number of samples until the next tick boundary so a future scheduler can split a render block at exact event offsets.

Tempo is bounded to 20–400 BPM and sample rate to 8–192 kHz. Tempo changes retain fractional tick phase; sample-rate changes reset the fractional phase; seeking sets an exact tick position and clears the remainder. Stop freezes the timeline, and start resumes it. The model is host-tested at 48 kHz and 44.1 kHz, including one-minute accumulation at 123 BPM.

The clock is not yet wired to Playlist clips, Piano Roll note events, or the PS4 AudioOut worker. It is the timing primitive for that next integration step; no project playback is implied by this component alone.

The first host-tested component is a fixed-capacity stereo summing engine:
- 128 mono float32 input slots;
- per-track gain, balance pan, mute and solo;
- master gain;
- caller-owned input/output buffers;
- no heap allocation, mutex, file access or logging inside `process()`;
- bounded single-producer/single-consumer command queue for track/master parameter changes, applied at block boundaries.

The setup setters/getters are for use only while the engine is stopped. At runtime, exactly one control thread posts commands and the audio thread consumes them. Queue overflow is reported to the producer; the UI must not silently assume a rejected update was applied. The SPSC queue is not safe for multiple UI producers without an additional serialized producer boundary.

## Implemented track insert DSP (host engine only)

DspChain provides two fixed insert slots per mono track. The current effects are:
- one-pole low-pass filter;
- peak-envelope compressor;
- normalized tanh saturation;
- mono feedback delay (up to 2047 samples).

Each track owns its own filter/envelope/delay state. A track may use at most one delay slot because its delay line is shared by the two-slot chain. Insert configuration is validated before direct setup or SPSC handoff. A changed chain resets that track's DSP state when the new controls are applied at a block boundary.

AudioEngine::process() copies each input into one reusable 1024-sample scratch block, processes the insert chain in-place, then applies track gain/pan and accumulates the stereo output. Requests larger than 1024 frames are split into bounded chunks; effect state persists across chunks. The delay buffer is preallocated per track. The render path remains allocation-free and does not perform locks or I/O.

This DSP chain is currently reachable through the host AudioEngine API and its tests only. It is not connected to the SDL2 PS4 UI or AudioOut backend, and no audible PS4 playback is claimed. The low-pass is a simple tone-shaping filter, not a parametric multi-band EQ.

## Typed bus and FX-return graph model

MixerGraphModel defines typed nodes for 128 tracks, 32 buses, 16 FX returns and the Master destination. Every non-Master node has one main output and four sends. Track, bus and FX-return identifiers are distinct types; invalid indices, self-routes and feedback cycles across mixed node types are rejected using a fixed-size graph traversal. Bus and FX-return gain/pan/mute/solo editor controls are also represented.

The graph and bus/FX channel controls are persisted by NXA v5, including a tested v4 migration path. AudioEngine now exposes a separate `process_routed()` host-render path that consumes this typed graph: it topologically orders main-output and send edges, sums 128 track sources into 32 buses / 16 FX returns, applies track and bus/return gain, pan and mute, then accumulates the Master output. All four sends are processed at their configured linear levels. The original `process()` API remains available for direct-to-Master rendering.

`process_routed()` uses a caller-owned fixed workspace (176 nodes × stereo × 256 frames) that must be allocated before playback. It splits larger requests into bounded 256-frame chunks, preserves per-track insert DSP state, rejects an invalid/cyclic traversal by returning silence, and performs no allocation or locking in the render path. Host tests cover Track → Bus summing, bus gain/pan, parallel send summing through send slot 4, chunk-boundary delay continuity and zero render allocations.

This is host-engine functionality only. The PS4 UI still edits/persists graph state but does not yet call `process_routed()`; no PS4 AudioOut output is active. Bus/FX mute, gain and pan affect this renderer. Graph-aware solo retains the upstream contributors and downstream route around soloed Track/Bus/FX nodes; host tests cover soloing a Bus while silencing unrelated tracks. Solo reachability uses bounded queue-based graph walks; upstream-only nodes forward signal only along edges leading to the solo target, preventing unrelated parallel routes from leaking into the Master. Host tests cover both Bus solo and FX Return solo with a competing source route.

## AudioOut buffer conversion groundwork

`AudioOutputAdapter::interleave_float_stereo()` converts the engine's planar L/R output into interleaved float stereo in a caller-owned buffer. It is bounded to the initial 256-frame AudioOut grain, sanitizes non-finite samples to silence, validates pointers and frame count, and performs no allocation. Host tests verify channel order, invalid-input handling and non-finite sanitization.

This is only a format adapter. It does not open an AudioOut port, submit buffers, schedule an output thread or prove the SDK's expected layout on hardware. The adapter must be checked against the pinned SDK and physical PS4 before being used for audible playback.

## Pattern-to-mixer software playback path

`PolySynth` consumes the scheduler's ordered events and renders a built-in sine instrument into 128 fixed mono track buffers. It has 64 fixed voices, a 2,048-sample interpolated wavetable, precomputed pitch increments, velocity scaling, a 5 ms linear attack, 0.72 sustain level, 80 ms release, and deterministic oldest-voice stealing when polyphony is exhausted. Note-off matching uses track, clip ID and note ID, so overlapping notes of the same pitch remain independent. The render path performs no allocation and no trigonometric/pitch-table setup; oscillator table and pitch increments are prepared at construction.

`PatternPlaybackPipeline` now connects the stages in software: Playlist/Piano Roll models -> `PatternScheduler` -> `PolySynth` -> existing `AudioOutputPipeline` -> typed mixer graph and interleaved stereo buffer. Its host integration test verifies a scheduled note becomes nonzero stereo output. The pipeline compares each incoming transport state with the expected state after the previous block. Contiguous blocks do not retrigger sustained notes; a seek, tempo/sample-rate change, stop or restart clears stale voices and restores notes active at the new position. The caller must advance the transport by the rendered frame count between contiguous calls, provide stable model snapshots for the duration of a render, and preallocate the routed mixer workspace before playback.

The PS4 UI now publishes bounded immutable Playlist, Piano Roll and mixer-graph snapshots to the AudioOut worker. When the transport is running, that worker advances a 48 kHz integer transport clock, schedules pattern notes, renders the fixed-voice sine instrument through the typed mixer graph, and submits the interleaved stereo block to AudioOut. F10 opens/closes the worker; Space or the transport control starts/stops pattern playback. Large render workspace and synth buffers are allocated once at worker startup, outside the real-time loop. This is the first native PS4 pattern playback integration, but the sine voice remains a basic test instrument—not a sampler, subtractive synth or plugin host. Cross-build evidence and physical-console audible output are tracked separately; hardware playback remains unverified.

## Pattern event scheduling

`PatternScheduler` converts active, unmuted Playlist pattern clips (clip kind 1) and Piano Roll notes into a fixed-capacity array of note-on/note-off events. Pattern positions are relative to the clip start; one Piano Roll step is a sixteenth note (240 ticks at 960 PPQ), and Playlist clip boundaries truncate notes. Events carry a sample offset within the requested render block, track, pitch, velocity, clip ID and note ID.

The scheduler uses `TransportClock::samples_until_tick()` to map musical tick boundaries to the first sample at or after the boundary, retaining the clock's fractional phase. Events are ordered by sample offset, with note-offs before note-ons at the same sample to support legato retriggers. Notes already in progress when playback starts are restored at offset zero. Events exactly at the end of a block are deferred and emitted at offset zero in the next block; this boundary behavior is covered by host tests.

The scheduler has a fixed 2,048-event buffer and rejects invalid block sizes or overflow rather than allocating. It does not decode samples. The PS4 AudioOut worker now owns the scheduler through PatternPlaybackPipeline and submits rendered blocks; actual sound output still requires physical-console verification.

## Master output metering (host engine)

Both direct and routed renderers publish a lock-free latest-block Master meter snapshot:
- independent left/right sample peaks;
- independent left/right RMS values;
- count of output samples at or above absolute full scale (counted per channel);
- monotonically increasing rendered-block counter.

The render thread computes the meter after Master gain and stores scalar values through relaxed atomics. The UI can read a snapshot without taking a mutex or touching the render workspace. A read may combine adjacent blocks if it races a publication; each individual field remains data-race-free. Metering does not clamp or limit audio. A nonzero full-scale counter is a warning, not a guarantee of audible distortion, and no limiter is implemented yet.

## Planned signal flow

```text
Audio clips / instruments
        |
   128 track sources
        |
   Track gain / pan / mute / solo
        |
   Insert effect chain
        |
   Track output routing
        |
   32 buses / 16 FX returns
        |
   Master chain
        |
   Limiter / output meter
        |
   Format conversion + PS4 AudioOut backend
```

This is the intended topology, not a claim that every stage exists in the current code.

## Real-time thread rules

The audio callback / render worker must:
- use preallocated buffers and fixed-capacity structures;
- avoid malloc/new, free/delete and container growth;
- avoid mutexes, condition-variable waits, filesystem access and network calls;
- avoid UI calls, logging and unbounded plugin work;
- process a bounded number of frames and publish telemetry through lock-free or bounded mechanisms;
- produce silence or a controlled fallback if a source misses its deadline.

File decoding, WAV parsing, waveform generation, project serialization, plugin scanning and sample streaming belong to worker threads. Data moves to the audio thread through bounded queues and preallocated pages.

## Clock and buffer model

The PS4 output API appears block-oriented and blocking in multiple public implementations. Therefore the engine should initially be driven by a dedicated audio-output thread that renders one block and submits it, rather than assuming a desktop-style callback supplied by the console.

The backend must confirm:
- actual AudioOut grain accepted by firmware 14.05;
- float-stereo vs signed-16 stereo support in the selected path;
- whether the SDK's output call blocks until consumption;
- how to handle device/port errors and shutdown;
- whether the process can open exactly one required port and whether other middleware is already using it.

Initial target: 48,000 frames/second output. A 256-frame block is approximately 5.33 ms of audio; 512 frames is approximately 10.67 ms. These are block durations, not guaranteed end-to-end latency measurements.

## Metering and diagnostics

Record per-block:
- render duration and deadline budget;
- output submission duration;
- underrun/xrun or missed-deadline count;
- peak and RMS per track and master;
- active voices and effect count;
- worker queue high-water marks.

Telemetry must not allocate or print from the real-time thread. Aggregate and display it from the UI thread.

## Current limitations

- The mixer currently accepts mono source pointers and creates stereo output. Stereo clips, channel mapping and resampling are future work.
- The native PS4 AudioOut worker exists and now submits pattern-rendered blocks; its audible behavior and long-run stability remain unverified on hardware.
- The SPSC command queue requires exactly one producer; UI events must be serialized before posting.
- The typed bus/FX-return graph renderer and pattern pipeline are now connected to PS4 AudioOut. The two-slot track insert DSP remains host-engine-only; automation and plugin hosting remain future work.
- No limiter is implemented; summing can exceed full scale. Clipping prevention is a later explicit stage, not hidden inside the mixer.

## Mixer graph publication

The engine accepts complete `MixerGraphModel` snapshots through a bounded single-producer/single-consumer queue (two usable snapshots). The snapshot-driven routed renderer adopts queued snapshots at the start of a block into audio-thread-owned storage. Publication copies the graph, so the producer may continue editing its own instance; queue-full is reported to the control side and never blocks rendering. The output stream must use one serialized producer and one consumer, as required by the SPSC contract.

## Preallocated device render pipeline

`AudioOutputPipeline` is the bounded render-to-device stage. It holds references to the engine and the output worker's `RoutedWorkspace`, plus fixed planar L/R and interleaved stereo buffers sized for 256 frames. `render()` runs the snapshot-driven graph renderer and interleaves the block; `data()` and `frames()` expose the completed output. It performs no allocation, lock, wait, file access or device call. Construct it before playback and keep it on the output worker's ownership side. The PS4 backend must still submit the block to AudioOut and manage the worker/port lifecycle.

## PS4 sample browser and WAV preview

The native Browser workspace now scans real directories instead of showing placeholder categories:
- Project sample library: `/data/nexus_audio/samples`.
- USB mount points: `/mnt/usb0` and `/mnt/usb1`.
- System data fallback: `/data`.

Directories are listed before supported audio files. The first implementation filters PCM/decoder-supported `.wav` files, supports folder navigation, selection, mouse wheel, keyboard navigation and DS4 navigation, and displays file size plus RIFF/WAV sample rate, channel count, bit depth and duration when the header is recognized. USB files can be copied into the project sample library with **Add to Project Library**. The browser can queue a WAV preview through the native AudioOut worker and stop the preview independently without closing the device stream. WAV data is decoded and converted on the UI/control side, then transferred by pointer ownership through a bounded SPSC queue; the audio worker performs no file I/O or conversion.

Preview decoding uses SDL_LoadWAV and SDL_AudioCVT on the UI/control side to convert supported WAV input to 48 kHz float stereo, with a 64 MiB decoded-buffer ceiling. The decoded buffer is transferred to the audio worker through a bounded SPSC queue; the worker only copies predecoded frames into its fixed 256-frame block and submits them to AudioOut. A preview temporarily takes priority over pattern synthesis and then returns to the current transport stream. F10 stops/closes the AudioOut worker.

Important boundaries:
- This is WAV browsing, project-library copying and auditioning—not yet drag-and-drop sample placement into Playlist.
- Playlist audio clip references, waveform display, sample start/end, time-stretch, resampling policy, and project-relative media-path persistence are not implemented yet.
- Non-WAV formats such as MP3, FLAC, OGG and AIFF are not currently exposed by this browser.
- USB mount paths vary by console/setup; unavailable mounts simply show an unavailable-folder status.
- Physical USB enumeration, actual sample audition and long-run audio stability still require testing on the target PS4.
