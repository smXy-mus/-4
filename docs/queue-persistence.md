# Queue persistence

The core provides two layers:

- `serialize_queue` / `deserialize_queue` convert queue state to the versioned
  `HUBQ1` snapshot format.
- `save_queue_file` / `load_queue_file` store and restore that snapshot.

`save_queue_file(path, queue)` writes a sibling `.tmp` file, flushes and closes
it, then renames it over the destination. The parent directory must already
exist and be writable. On the PS4 POSIX filesystem this rename is intended to
replace the previous snapshot atomically. A failed write or rename returns
false and removes the temporary file when possible.

`load_queue_file(path, queue)` rejects missing, unreadable, malformed, or
oversized snapshots. The 2 MiB file limit is checked while reading. Deserialization
validates all entries before committing them, so a failed load leaves the
in-memory queue unchanged. In-flight entries are restored as queued by the
snapshot format; this does not claim that their network transfer has resumed.

The current SDL prototype does not yet call these functions automatically.
The application lifecycle integration and a PS4-specific writable data path
remain separate tasks.
