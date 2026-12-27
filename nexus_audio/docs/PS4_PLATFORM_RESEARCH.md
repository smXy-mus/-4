# PS4 platform research

## Current finding: AudioOut is block-oriented

The pinned OpenOrbis-facing header declarations have now been inspected. They expose:
- `sceAudioOutInit(void)`;
- `sceAudioOutOpen(OrbisUserServiceUserId, enum OrbisAudioOutPort, int32_t, uint32_t length, uint32_t sample_rate, uint32_t param_type)`;
- `sceAudioOutOutput(int32_t, const void *)`;
- `sceAudioOutClose(int32_t)`.

The current type header defines:
- `ORBIS_AUDIO_OUT_PORT_TYPE_MAIN = 0`;
- `ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO = 1`;
- `ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_MONO = 3`;
- `ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO = 4`.

The user header defines `ORBIS_USER_SERVICE_USER_ID_SYSTEM = 0xFF`. The errors header defines `ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT = 0x8026000E`. These declarations are from the current OpenOrbis repository; the CI probe uses the pinned v0.5.4 toolchain, so the exact pinned header remains the build authority.

References:
- [OpenOrbis AudioOut.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/AudioOut.h)
- [OpenOrbis audio_out.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/audio_out.h)
- [OpenOrbis user.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/user.h)
- [OpenOrbis errors.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/errors.h)
- [orbis-porting-kit README](https://github.com/orbis-ports/orbis-porting-kit) — documents observed 48 kHz output, grain sizes that are multiples of 256 in the 256–2048 range, blocking output behavior and open questions requiring physical-console confirmation.
- [OpenOrbis AudioOut usage example](https://github.com/marcussacana/OrbisGL/blob/master/OrbisGL/Audio/OrbisAudioOut.cs) — shows initialization, port open, buffered output and shutdown patterns.

## Consequences for NEXUS AUDIO

1. Start with 48 kHz output. Do not promise native 44.1 kHz output.
2. Keep the DSP core float32 internally; the first probe uses the SDK's float32 stereo format constant (4).
3. Build a dedicated output thread around bounded preallocated blocks if the call is blocking.
4. Begin with 256 and 512 frame grains; benchmark larger grains if deadlines are missed.
5. Keep exactly one component responsible for owning the AudioOut port. Do not let SDL audio and a custom AudioOut backend both open competing output paths.
6. Treat microphone/input recording as a separate feasibility task. The cited compatibility table marks AudioIn operations as stubs in that specific runtime; this does not prove that every PS4 homebrew route is impossible, but it means recording cannot be promised yet.
7. Confirm module loading, user ID, port type, format constants and teardown against the pinned OpenOrbis SDK version used by CI.

## Native probe

A minimal native sine-wave probe is in `nexus_audio/ps4/`. It requests system user, main output, 48 kHz, float stereo and 256-frame grains; checks all output calls; and closes the handle. The dedicated workflow builds an ELF/OELF and eboot binary. A CI build does not prove the probe is audible or launchable on the physical console.

## Required physical-console gate

On the target PS4 Slim and firmware:
- launch the probe using the project's approved homebrew test procedure;
- record initialization, open, output and close return codes;
- confirm audible output for the full probe interval;
- repeat from a fresh launch at least five times;
- test application exit/relaunch;
- confirm no competing audio backend is active;
- later repeat at 512, 1024 and 2048 frames;
- document actual audible result and measured stability.

Do not proceed to recording, low-latency monitoring or a complex plugin host until this gate passes.
