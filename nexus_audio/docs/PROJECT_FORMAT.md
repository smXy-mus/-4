# NXA project format

**Status:** NXA v4 is implemented in the native editor and covered by host tests. It stores Playlist clips (including mute), Piano Roll notes, Channel Rack steps, tempo/metronome, Master gain, 128 mixer strips (gain/pan/mute/solo), per-strip output routing and four send slots per strip. The loader retains v1, v2 and v3 migration paths.

## File and location

The prototype stores a single binary `.nxa` file at `/data/nexus_audio/current.nxa`. Ctrl+S writes the project; Ctrl+O loads it. Save/load run on the UI thread, never in the audio render callback.

## Container

All integer fields are little-endian. Floating point mixer values are IEEE-754 binary32 bit patterns. The 16-byte header is:

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 4 | ASCII `NXAP` |
| 4 | 2 | Format version (4 for new saves) |
| 6 | 2 | Reserved; must be zero |
| 8 | 4 | Payload byte count |
| 12 | 4 | CRC-32/IEEE of payload |

### Version 4 payload

1. 32 Playlist clip records: start, length, track, kind, active, stable ID, muted.
2. 256 Piano Roll note records: start, length, MIDI pitch, velocity, active, stable ID.
3. 8 × 16 Channel Rack step flags.
4. BPM (u16) and metronome flag.
5. Master gain (f32).
6. 128 mixer records. Each has gain (f32), pan (f32), muted and solo flags, output destination (signed 16-bit), then four send records. Each send contains destination (signed 16-bit), level (f32), and active flag.

Mixer gain is 0.0–2.0; pan is -1.0–+1.0; send level is 0.0–1.0. Destination -1 means Master; 0–127 means another mixer strip. Self-routes and any routing graph that would introduce a feedback cycle are rejected. Boolean flags must be 0 or 1. Non-finite values, invalid destinations, invalid payload sizes, trailing/truncated data and checksum mismatches are rejected.

The project store validates routing through the same bounded mixer routing model before writing and after decoding. Loading remains transactional: decoded state is validated before it is returned to the editor.

### Backward compatibility

- v1: no clip mute or mixer state; both default off/unity.
- v2: clip mute is present; mixer state defaults to unity/centered, unmuted/unsoloed, routed to Master with empty sends.
- v3: mixer gain/pan/mute/solo and Master gain are retained; output routes default to Master and sends are empty.
- v4: adds output routes and four sends per mixer channel.
- New saves always write v4.

## Save safety and current limits

- Save writes a sibling temporary file, flushes/closes it, then renames it over the target where supported.
- Failed writes remove the temporary file and leave the previous target untouched.
- The implementation calls `fflush`; durable `fsync`/directory-sync behavior is not yet implemented or verified on PS4.
- The prototype has a fixed manual save slot and a separate recovery snapshot at `/data/nexus_audio/autosave.nxa`. Autosave runs every 60 seconds; Ctrl+Shift+O explicitly restores it, and startup falls back to it if the primary file is absent/invalid.
- Autosave snapshots unconditionally; dirty-state tracking, rotating generations and a recovery-choice dialog are not implemented.
- Mixer routing is editor/project state only. It does not yet route actual audio because the PS4 audio backend is not connected.
- Buses, insert/send effects, automation, plugin state, media references, Save As, track UUIDs and persistent undo history are not in the current schema.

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

This directory/manifest layout is a future design target, not accepted by the current parser. Future migrations must remain deterministic and fixture-tested.
