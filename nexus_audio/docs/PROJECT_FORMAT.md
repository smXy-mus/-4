# NXA project container format

**Status: specification only.** The serializer, parser and migration code do not exist yet. NXA is a project-specific format name, not an industry standard.

## Container layout

A project is a directory with the `.nxa` suffix:

```text
Example.nxa/
  project.json
  arrangement/
    timeline.json
  tracks/
    audio/
    midi/
  media/
    audio/
  presets/
  plugin-state/
  workspace/
  autosave/
  cache/
```

Only authored project data and referenced media are required for portability. Cache and workspace state are disposable/rebuildable.

## Manifest example

```json
{
  "format": "nxa-project",
  "format_version": 1,
  "application": {
    "name": "NEXUS AUDIO",
    "minimum_version": "0.1.0"
  },
  "project": {
    "id": "replace-with-generated-uuid",
    "name": "Example",
    "sample_rate": 48000,
    "tempo_bpm": 120.0,
    "time_signature": { "numerator": 4, "denominator": 4 },
    "ticks_per_quarter": 960
  },
  "tracks": [],
  "media": [],
  "arrangement": {
    "timeline": "arrangement/timeline.json"
  }
}
```

This is an illustrative schema, not a file accepted by a current parser.

## Time model

- Musical positions are integer ticks at 960 ticks per quarter note.
- Tempo is stored as a positive finite BPM value; the engine converts it to sample positions using the active output sample rate.
- Time signatures use positive integer numerator and a power-of-two denominator.
- Audio clip offsets and source offsets are stored in integer sample frames, not floating-point seconds.
- MIDI note positions and durations use integer ticks.
- Conversion between ticks and samples must use a stable tempo map and 64-bit intermediate arithmetic.

## Track identity and ordering

- Every track has a stable UUID independent of its visible name or Playlist row.
- Track order is stored separately from identity.
- Deleting a track must not silently remap automation or plugin state to another track.
- Track types are explicit: audio, instrument/MIDI, bus, FX return and master.
- Unknown optional fields are preserved where possible; unknown required feature versions must fail clearly rather than being silently discarded.

## Media references

- Media paths are relative to the project root.
- Reject absolute paths, parent traversal segments and paths escaping the project directory.
- Record expected file size and a content hash for relink validation.
- Never overwrite source media during import or editing.
- Missing media must produce a visible relink prompt and a recoverable project state.
- Decoding, hashing and waveform generation happen on worker threads.

## Save and recovery model

1. Serialize a complete snapshot to a temporary file/directory.
2. Flush and close it.
3. Validate that the temporary manifest can be parsed.
4. Replace the previous manifest atomically where the filesystem supports it.
5. Keep a bounded number of autosave generations.
6. On startup, compare the primary project and autosaves; offer recovery rather than silently replacing the primary file.

The audio render thread must never serialize project data or block on storage.

## Compatibility and migration

- `format_version` is mandatory.
- Version 1 has no implicit migrations.
- Each future migration must be deterministic and tested against checked-in fixtures.
- Preserve unknown user media and plugin-state blobs when possible.
- A project requiring unsupported mandatory plugin state must open in a recoverable degraded mode, not delete the plugin data.

## Plugin state

Plugin state is stored as opaque versioned data owned by the plugin identifier and ABI version. The host validates file size limits and path boundaries. Plugin state must not be loaded from arbitrary executable paths as part of project opening.
