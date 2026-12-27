# PS4 AudioOut probe

## Purpose

This is a minimal native executable to validate the console output path before building the full DAW audio backend. It is intentionally separate from PS4 Game Hub and does not use SDL audio.

## Probe behavior

The probe:
1. calls `sceAudioOutInit()`;
2. accepts success or `ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT`;
3. opens the system user's main output port as float32 stereo at 48,000 Hz with 256-frame grains;
4. submits a low-amplitude 440 Hz sine wave for approximately ten seconds;
5. checks every `sceAudioOutOutput()` result;
6. closes the port and prints return codes.

The output buffer is preallocated and interleaved stereo. This is a feasibility probe, not the NEXUS audio backend.

## SDK declarations checked

The current OpenOrbis headers declare:
- `sceAudioOutInit(void)`;
- `sceAudioOutOpen(userId, port, index, length, sample_rate, param_type)`;
- `sceAudioOutOutput(handle, const void*)`;
- `sceAudioOutClose(handle)`.

The current type header defines `ORBIS_AUDIO_OUT_PORT_TYPE_MAIN = 0` and `ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO = 4`. The user header defines the system user ID as `0xFF`. The errors header defines `ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT = 0x8026000E`.

Header references:
- [AudioOut.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/AudioOut.h)
- [audio_out.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/audio_out.h)
- [user.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/user.h)
- [errors.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/errors.h)

Independent PS4 porting research reports 48 kHz output and grain sizes in multiples of 256 from 256 to 2048, with `sceAudioOutOutput` acting as a blocking output call. This is useful corroboration, but hardware testing remains authoritative:
- [orbis-porting-kit audio notes](https://github.com/orbis-ports/orbis-porting-kit)

## Build

The dedicated GitHub Actions workflow builds the probe with the pinned OpenOrbis v0.5.4 toolchain:

```sh
make -C nexus_audio/ps4
```

The workflow artifact contains `eboot.bin`, `audio_probe.elf` and `audio_probe.oelf`. It is not a PKG installer.

## Console acceptance checklist

On the target PS4 Slim with the intended firmware and homebrew environment:
- launch the probe using the project's approved homebrew test procedure;
- record all printed return codes;
- confirm a quiet, continuous tone is audible for the full probe interval;
- confirm the process exits normally;
- repeat at least five times from a fresh launch;
- record whether system audio or other running applications interfere;
- do not infer end-to-end DAW latency from the probe.

A successful CI compile proves only that the probe links against the pinned SDK. A successful return code does not prove audible output. Mark the platform gate verified only after the physical console test has been performed and its observations recorded.
