# Audio architecture

## Current implementation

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

This is a standalone host-tested model at this stage. It is not yet merged with the existing NXA v4 MixerModel state, serialized into projects, displayed in the PS4 UI or processed by AudioEngine. The current AudioEngine still renders independent mono tracks directly to the stereo master; bus and FX-return audio summing is future work.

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
- No audio device backend exists yet.
- The SPSC command queue requires exactly one producer; UI events must be serialized before posting.
- No bus/FX-return processing graph, automation, clip scheduler or plugin host exists yet. The two-slot track insert DSP is host-engine-only and is not wired to the PS4 UI.
- No limiter is implemented; summing can exceed full scale. Clipping prevention is a later explicit stage, not hidden inside the mixer.
