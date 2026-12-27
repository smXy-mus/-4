# Product scope

## Product definition

NEXUS AUDIO is a native, offline-first multitrack DAW for PS4. The intended user workflow is pattern-based composition, arranging audio and patterns on a Playlist, editing MIDI in a Piano Roll, and mixing through a channel-strip Mixer.

The interface should feel familiar to someone who has used FL Studio, without copying its protected artwork, icons, source code, branding, or exact visual assets. The name NEXUS AUDIO and the NXA project/plugin formats are project-owned names, not existing industry standards.

## Target platform

- Primary target: PS4 Slim CUH-2208B, firmware 14.05, running homebrew under GoldHEN.
- Build target under evaluation: OpenOrbis toolchain, C++17.
- Initial output target: stereo float32 engine internally, with a PS4 backend expected to submit the console-supported format after conversion if required.
- Current platform research indicates PS4 AudioOut output is normally 48 kHz and uses grain/block sizes in multiples of 256 samples (reported supported range 256–2048). Treat 48 kHz as the only initial console output mode until verified against the pinned SDK and physical console.
- 44.1 kHz files may be imported and resampled in a worker/engine boundary later; do not assume 44.1 kHz native AudioOut support.

## Capacity goals (not performance guarantees)

| Resource | Product target | Qualification |
|---|---:|---|
| Audio tracks | 128 | Structural limit target; real-time effect capacity must be benchmarked |
| MIDI tracks | 128 | Structural limit target |
| Mixer buses | 32 | Planned |
| FX channels | 16 | Planned |
| Master | 1 | Planned |

A project that contains 128 tracks is not guaranteed to play 128 complex chains of effects simultaneously. CPU budget, buffer size, sample rate, plugin cost and disk streaming all affect real-time capacity.

## First release priorities

1. Reliable audio output with underrun/xrun telemetry.
2. Stable transport and sample-clock model.
3. Basic audio clip playback and arrangement.
4. Mixer routing, gain, pan, mute, solo and master.
5. WAV import and export.
6. Pattern/Channel Rack and Piano Roll foundations.
7. Save, autosave and crash recovery.
8. Built-in lightweight DSP and instruments.
9. Native NXA plugin ABI only after engine and lifecycle rules are stable.

## Explicit non-goals for the first release

- Loading Windows VST2/VST3 binaries directly on PS4.
- Online accounts, cloud projects or mandatory network access.
- Claiming 128 fully processed tracks without benchmark evidence.
- Recording from every possible PS4 input route before capture APIs are verified.
- Copying FL Studio's proprietary implementation or artwork.

## User input

Keyboard and mouse are primary precision-editing devices. DualShock 4 is supported as a first-class navigation and transport controller, with configurable mappings and no requirement to use a pointer for basic operation.
