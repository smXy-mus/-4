# Queue persistence

The core provides two layers:

- `serialize_queue` / `deserialize_queue` convert queue state to the versioned
  `HUBQ1` snapshot format.
- `save_queue_file` / `load_queue_file` store and restore that snapshot.

`save_queue_file(path, queue)` writes a sibling `.tmp` file using a bounded
write loop, calls `fsync` on the temporary file, and atomically renames it over
the destination. It then attempts a best-effort parent-directory `fsync`
because some console filesystems do not support syncing directory descriptors.
A failed write or rename returns false, preserves the system error in
`errno`, and removes the temporary file when possible. The 2 MiB snapshot
limit is checked before writing.

`load_queue_file(path, queue)` rejects missing, unreadable, malformed, or
oversized snapshots. The 2 MiB file limit is checked while reading.
The queue is capped at 512 entries on both add and restore. Filenames are
compared using ASCII case folding so names such as `Game.pkg` and `game.PKG`
cannot collide on case-insensitive filesystems. Queue IDs reject control bytes.
Deserialization validates all entries before committing them, so a failed load
leaves the in-memory queue unchanged. If a snapshot already exists but fails to load, the SDL app blocks automatic writes for that session rather than replacing potentially recoverable data. In-flight entries are restored as queued;
this does not claim that a network transfer has resumed.

The SDL app restores the snapshot at startup and saves after queue mutations
and on normal shutdown. The PS4 build defaults to
`/data/ps4-game-hub/queue.snapshot`; it creates the directory if needed,
checks that it is a directory, and performs a process-specific exclusive
write/fsync probe before showing the app as writable. The probe uses
`O_EXCL`/`O_NOFOLLOW` where available, so it will not truncate or follow a
pre-existing probe path. The desktop SDL build defaults to
`queue.snapshot` in the process working directory. Both builds accept an
optional first command-line argument as the snapshot path.

The UI reports a storage warning if the directory probe or snapshot write
fails. The PS4 path and persistence behavior still require confirmation on the
target console; a successful CI build is not hardware evidence.
