# BitTorrent engine and content trust policy

This document is the acceptance contract for the BitTorrent implementation. It is deliberately stricter than a generic torrent client because this app handles installable console packages.

## Non-negotiable content scope

- Accept only homebrew, open-source games, public-domain content, and files whose distributor explicitly authorizes redistribution.
- Do not ship a scraper, index, tracker list, or prefilled catalog for unauthorized commercial game packages.
- Catalog entries are metadata, not proof of legitimacy or safety. Each source must identify its publisher and license/permission basis.
- No automatic PKG installation. A completed download remains a file in the library until a separate, explicit user action is designed and reviewed.

## Trust levels

1. **Built-in verified source** — source URL and signing-key fingerprint are pinned in the app; catalog document signature is verified before parsing.
2. **User-added source** — clearly marked unverified until the user pins its signing-key fingerprint. HTTPS alone is transport security, not publisher authentication.
3. **Direct magnet or .torrent input** — untrusted input. Validate all metainfo bounds and reject malformed paths, duplicate paths, unsafe filenames, excessive file counts, and excessive total size before creating files.

A source is not called “verified” merely because it has peers, a working tracker, a valid TLS certificate, or a matching BitTorrent piece hash.

## Integrity and safety checks

- Parse BitTorrent v1 metainfo with bounded bencode parsing and preserve the exact raw info dictionary bytes for the SHA-1 info-hash.
- Verify every completed piece against the piece hash from metainfo before marking it complete or exposing it in the library.
- The storage layer writes only SHA-1-verified pieces, supports positional reads, and can recheck every stored piece after restart.
- Resume sidecars bind their bitfield to the info-hash, file size, piece length, and piece count, and include a CRC32 corruption check. The bitfield is only a hint: the application must re-read and hash the actual file data before treating any piece as complete.
- Reject unsupported/ambiguous hybrid metadata until v1/v2 behavior is explicitly implemented and tested.
- Enforce limits for metainfo bytes, nesting depth, string length, file count, path depth, piece length, total payload size, peer count, connections, and tracker response size.
- Reject absolute paths, parent traversal, separators in path components, control characters, reserved device names, and collisions after normalization.
- Never execute downloaded content, inspect it as code, or auto-install it.
- Treat tracker, DHT, peer, filename, and catalog strings as untrusted. Do not follow arbitrary redirects or accept arbitrary URL schemes.
- Do not claim malware-free status. Hash checks prove consistency with the torrent metadata, not that the publisher's content is benign. Publisher signatures and independent scanning can improve confidence but cannot provide an absolute guarantee.

## Availability and speed

Peer availability and throughput are properties of the swarm and network, not guarantees the client can make. The client should expose peer count, tracker/DHT status, download rate, upload rate, ETA only when estimable, and clear stalled/error states. It must not advertise “stable peers” unless a live measurement supports that statement.

## Implementation gates

1. **Metainfo gate:** bounded bencode parser, exact info-hash calculation, path/size validation, deterministic tests and malformed-input tests.
2. **Piece gate:** SHA-1 piece verification, bounded disk writes, resume state that rechecks data before trusting it.
3. **Peer gate:** TCP peer-wire handshake, choke/unchoke, interested state, request/piece messages, connection limits and timeouts.
4. **Discovery gate:** tracker announce first; DHT and peer exchange only after protocol and abuse controls are tested. Do not hardcode public tracker lists.
5. **PS4 network gate:** verify OpenOrbis socket/TLS APIs and runtime behavior on firmware 14.05; CI compilation is not console networking validation.
6. **UI gate:** queue, pause/resume, progress, rates, peers, errors, and verified-piece status.
7. **Release gate:** test only with project-owned or otherwise authorized torrents; verify pause/resume, corruption rejection, restart recovery, storage exhaustion, and network loss on actual hardware.

## Current implementation status

- Bounded bencode parser accepts BitTorrent v1 single-file and multi-file metainfo, preserves the exact raw `info` dictionary for SHA-1, and validates relative path components, duplicate paths, file/directory collisions, file-count and aggregate-size limits.
- Exact raw `info` dictionary bytes are preserved for v1 SHA-1 info-hash calculation.
- Filename safety, total length, piece length, and expected 20-byte piece-hash count are validated.
- Multi-file metadata parsing, piece-to-file span mapping, and a separate multi-file storage backend are implemented. The backend creates files relative to an already-existing root directory, rejects symlink traversal in torrent-controlled path components, writes only SHA-1-verified pieces across file boundaries, supports recheck and restart recovery, and is connected to `TorrentStorageSession`. Host tests cover cross-file writes, zero-length files, checkpoint/recovery, and symlink rejection. v2/hybrid torrents remain unsupported.
- Verified-piece storage, positional reads, and full on-disk piece recheck primitives exist. New payload creation uses exclusive creation rather than truncating an existing path; recovery opens only regular files and rejects symlinks where supported.
- Regression tests cover symlink attacks against resume temporary files and new payload paths, including preservation of the symlink target. They also verify that attempting to start a new payload at an existing regular-file path fails without changing its contents.
- Resume sidecars are bound to torrent identity and layout, with CRC32 corruption detection. Checkpoint writes use a process-specific exclusive temporary file, reject symlinks where supported, fsync the file, atomically rename, and sync the containing directory. Persisted bits are not trusted until disk recheck.
- `TorrentStorageSession` ties verified piece acceptance, durable flushes, and atomic resume checkpointing into one local lifecycle. Each accepted piece is hash-verified before its resume bit is set; checkpointing flushes and persists those verified bits without rescanning the entire payload after every piece (avoiding quadratic download-time I/O). A full authoritative piece recheck still runs on recovery before any saved bit is trusted. Network code can commit pieces only through this session.
- The bounded BitTorrent v1 peer-wire codec and host-tested transfer state machine implement handshake validation, interest/unchoke state, 16 KiB block requests, bitfield validation, piece assembly, and SHA-1 verification.
- Metainfo stores supported HTTP(S) tracker URLs from `announce` and BEP 12 `announce-list`; UDP trackers are currently skipped. The BEP 3 announce builder and bounded tracker response parser support compact IPv4 peers and dictionary-form IPv4 peer entries; unsupported IPv6/hostname entries are skipped, and parser behavior has host tests.\n- PS4-only code now includes OpenOrbis TCP peer transport, handshake orchestration, and a tracker-to-peer-to-storage worker. It announces with port 0 because inbound listening/upload support is not implemented yet, caches a bounded tracker peer batch per info-hash across worker ticks (rather than re-announcing for every piece), rotates through peers, pumps enough bounded receive cycles for multi-block pieces under a per-peer deadline, and commits at most one verified piece per call. Worker state resets when the active info-hash changes. HTTP tracker requests are bounded and do not follow redirects; HTTPS retains certificate verification.\n- The PS4 network path has compiled in CI in earlier stages, but the latest tracker worker build and actual firmware 14.05 console/swarm behavior still require verification. There is no inbound seeding, UDP tracker, DHT/PEX, magnet metadata exchange, multi-peer piece scheduler, full queue/UI integration, or Rest Mode service yet.

Do not describe the application as a working BitTorrent client until the remaining implementation gates pass and authorized swarm tests succeed.
