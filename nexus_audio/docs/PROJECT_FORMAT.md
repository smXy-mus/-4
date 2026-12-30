# NXA project format

**Current format: NXA v9.** Saves are fixed-capacity binary snapshots with a CRC-32 payload checksum. The loader accepts versions 1–9 and supplies defaults for fields introduced after the source version. Decoding is transactional: invalid data is rejected without partially changing the editor state.

## File and container

The prototype stores `/data/nexus_audio/current.nxa`. Ctrl+S saves, Ctrl+O loads, and autosave writes `/data/nexus_audio/autosave.nxa`.

All integers are little-endian. Floating point values are IEEE-754 binary32 bit patterns. The 16-byte header contains:

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 4 | ASCII `NXAP` |
| 4 | 2 | Format version; new saves use 9 |
| 6 | 2 | Reserved zero |
| 8 | 4 | Payload byte count |
| 12 | 4 | CRC-32/IEEE of payload |

## Payload evolution

Each version appends to the prior version's payload; fields are not reordered.

- **v1:** 32 Playlist clip records without mute state; 256 Piano Roll note records; 8 × 16 Channel Rack step flags; BPM and metronome.
- **v2:** Adds the clip muted flag.
- **v3:** Adds Master gain and 128 legacy mixer channel records with gain, pan, mute and solo.
- **v4:** Adds output destinations and four send records per legacy mixer channel.
- **v5:** Adds 32 Bus and 16 FX Return channel-control records plus 176 typed graph nodes (128 Tracks, 32 Buses, 16 FX Returns), each with an output and four typed sends.
- **v6:** Adds six Playlist-track instrument selections and two effect insert records per playable track. Each insert stores module ID, enabled flag, four parameters and wet/dry mix.
- **v7:** Adds six ADSR/filter floats per synth track: Attack, Decay, Sustain, Release, Cutoff and Resonance.
- **v8:** Adds one source-offset frame count to each of the 32 Playlist clip records for non-destructive sample trimming.
- **v9:** Adds twelve synth oscillator/modulation floats to each of the six synth records: OSC A shape, OSC B shape, OSC B blend, detune, unison width, pulse width, sub level, FM index, noise, LFO rate, LFO depth and filter-envelope amount.

## Validation

The store rejects invalid flags, non-finite floats, out-of-range synth/effect/mixer parameters, invalid routing references, feedback cycles, bad record sizes, trailing/truncated data and checksum mismatches. Old versions receive factory defaults for newly introduced instruments, effects, synth controls and source offsets.

The v9 oscillator ranges are bounded: waveform indices 0–4; blend, detune and unison 0–1; pulse width 0.05–0.95; sub/FM/LFO depth 0–1; noise 0–0.5; LFO rate 0.05–20 Hz; filter envelope -1–1.

## Save safety and limits

- Save writes a sibling temporary file, flushes/closes it, then renames it over the target where supported.
- Durable `fsync`/directory-sync behavior is not yet implemented or verified on PS4.
- Autosave runs every 60 seconds. Ctrl+Shift+O restores the autosave; startup falls back to it if the primary file is absent or invalid.
- Dirty-state tracking, rotating autosave generations, Save As, media-reference manifests, persistent undo history and plugin-state blobs remain future work.
- The format persists mixer graph state, but physical PS4 AudioOut behavior still requires console validation.

