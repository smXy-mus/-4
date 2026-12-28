# NXA project format

**Status:** Version 3 binary snapshot is implemented and host-tested. It stores Playlist clips (including mute state), Piano Roll notes, Channel Rack steps, BPM, metronome, 128 mixer channel gain/pan/mute/solo states and Master gain. Versions 1 and 2 remain readable; legacy mixer values default to unity gain, centred pan, unmuted and unsoloed.

## File layout

An NXA project is currently a single file with the `.nxa` extension. The PS4 prototype uses a fixed working file at:

```text
/data/nexus_audio/current.nxa
```

Keyboard shortcuts: `Ctrl+S` saves to this file; `Ctrl+O` loads it. Save/load operations run on the UI thread in this prototype, so they must remain small and must never be moved into the audio render callback.

## Versioned binary container

All integer fields are little-endian. Floating-point mixer fields are serialized as IEEE-754 binary32 bit patterns in little-endian byte order. The 16-byte header contains:

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 4 | ASCII magic `NXAP` |
| 4 | 2 | Format version (3 for new saves; 1 and 2 remain readable) |
| 6 | 2 | Reserved, must be zero |
| 8 | 4 | Payload byte count |
| 12 | 4 | CRC-32 of the payload (IEEE polynomial) |

Version 3 payload is a fixed sequence:

1. 32 Playlist clip records: start, length, track, kind, active flag, stable ID, muted flag.
2. 256 Piano Roll note records: start, length, MIDI pitch, velocity, active flag, stable ID.
3. 8 × 16 Channel Rack step flags.
4. BPM (unsigned 16-bit) and metronome flag.
5. Master gain (binary32).
6. 128 mixer records, each containing gain (binary32), pan (binary32), muted flag and solo flag.

Mixer gain range is 0.0–2.0, pan range is -1.0–+1.0, and boolean fields must be 0 or 1. Invalid or non-finite values are rejected. The editor applies the loaded mixer snapshot transactionally through a temporary model before replacing live state.

Version 2 used the same sequence as v1 with an additional clip muted flag. Version 1 had no clip muted flag. Both versions load with default mixer settings. New saves always write version 3.

Record fields use fixed-width integers. Active records are validated before replacing the current editor state. Unknown versions, incorrect payload sizes, invalid field ranges, truncated files, trailing bytes and checksum mismatches are rejected. Loading is transactional: data is decoded and validated into a temporary structure before it is applied to the editor.

## Save safety

- Save writes a sibling temporary file, flushes and closes it, then renames it over the target where the filesystem supports atomic replacement.
- Failed writes remove the temporary file and leave the previous target untouched.
- The audio render thread never performs project I/O.
- The prototype has one fixed manual save slot plus a separate periodic recovery snapshot at `/data/nexus_audio/autosave.nxa`.
- The UI writes the recovery snapshot every 60 seconds; Ctrl+Shift+O explicitly restores it.
- Startup loads the primary project first and falls back to the recovery snapshot when the primary file is absent or invalid.
- Autosave currently snapshots the editor state unconditionally; dirty-state tracking, rotating generations and a recovery-choice dialog are not implemented.
- The implementation calls `fflush`; durable `fsync`/directory-sync behavior is not yet implemented or verified on PS4.

## Current limitations and future compatibility

- Versions 1–3 are prototype snapshots, not yet the full production project schema.
- Mixer parameters are editor state only; the audio backend does not yet consume them.
- The current Mixer model does not yet serialize routing, buses, inserts, sends, meters, automation or plugin state.
- The original directory/JSON layout below is a future design target, not accepted by the current parser.
- Future versions must add deterministic migrations and fixture tests; existing versions must not be silently reinterpreted.
- Media references, relative-path validation, content hashes, track UUIDs, automation, plugin state, autosave generations and Save As remain future work.

## Future expanded project layout

```text
Example.nxa/
  project.json
  arrangement/
  tracks/
  media/
  presets/
  plugin-state/
  workspace/
  autosave/
  cache/
```

The future manifest should include sample rate, tempo map, time signature, ticks per quarter note, stable track identities, ordered track references and media metadata. Media paths must remain inside the project root; missing media must produce a recoverable relink flow. Plugin state must be treated as opaque versioned data and must never cause arbitrary executable paths to be loaded during project opening.
