# PS4 platform research

## Current finding: AudioOut is block-oriented

Public OpenOrbis-facing projects and reverse-engineered references consistently show use of:
- `sceAudioOutInit()`;
- `sceAudioOutOpen(...)`;
- `sceAudioOutOutput(handle, buffer)`;
- `sceAudioOutClose(handle)`.

A recent PS4 porting-kit research note reports a 48 kHz output path, grain sizes that are multiples of 256 in the 256–2048 range, `sceAudioOutOutput` as a blocking call/clock, and one output port per process in the examined path. Treat these as strong implementation leads, not a substitute for checking the exact OpenOrbis headers and testing on the target firmware.

References:
- [orbis-porting-kit README](https://github.com/orbis-ports/orbis-porting-kit) — documents its measured AudioOut behavior and explicitly flags points requiring physical-console confirmation.
- [OpenOrbis AudioOut API usage example](https://github.com/marcussacana/OrbisGL/blob/master/OrbisGL/Audio/OrbisAudioOut.cs) — shows initialization, port open, buffered output and shutdown patterns.
- [OpenOrbis SDK sysmodule definitions](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/sysmodule.h) — lists internal AudioOut and AudioIn module identifiers.
- [PS4 runtime library reference](https://github.com/HayatoG/ps4_core/blob/main/docs/LIBRARIES.md) — lists AudioOut exports and shows AudioIn entries as stubs in that project's compatibility layer.

## Consequences for NEXUS AUDIO

1. Start with 48 kHz output. Do not promise native 44.1 kHz output.
2. Keep the DSP core float32 internally; add a tested conversion stage only after confirming the chosen AudioOut format.
3. Build a dedicated output thread around bounded preallocated blocks if the call is blocking.
4. Begin with 256 and 512 frame grains; benchmark larger grains if deadlines are missed.
5. Keep exactly one component responsible for owning the AudioOut port. Do not let SDL audio and a custom AudioOut backend both open competing output paths.
6. Treat microphone/input recording as a separate feasibility task. The cited compatibility table marks AudioIn operations as stubs in that specific runtime; this does not prove that every PS4 homebrew route is impossible, but it means recording cannot be promised yet.
7. Confirm module loading, user ID, port type, format constants and teardown against the pinned OpenOrbis SDK version used by CI.

## Required physical-console gate

On the target PS4 Slim and firmware:
- initialize AudioOut and log the exact return code;
- open one stereo output port at 48 kHz with the smallest supported grain;
- output a low-level generated sine wave and silence;
- run for 30 minutes while collecting block timing and errors;
- test suspend/resume and application exit/relaunch;
- confirm no competing audio backend is active;
- repeat at 512, 1024 and 2048 frames;
- document the actual audible result and measured stability.

Do not proceed to recording, low-latency monitoring or a complex plugin host until this gate passes.
