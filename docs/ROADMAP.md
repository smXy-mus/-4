# PS4 Game Hub
Target: PS4 firmware 14.05 with GoldHEN. GoldHEN version unknown; do not require an update.

**Verified on CI:** OpenOrbis v0.5.4 target compilation, EBOOT conversion, SFO generation and PKG packaging. **Not verified:** installation or launch on a physical PS4, storage access, networking and real controller behavior.

## Scope
Native homebrew app with PS4 and homebrew catalogs from authorized sources, cover art, search, filters, HTTP(S) downloads, BitTorrent for authorized content, local library and DualShock 4 navigation. Sources are configurable independently of the downloader. No automatic installation assumed.

## Milestones
1. **Environment and package prototype — CI build complete, console validation pending.** OpenOrbis v0.5.4 and SDL2 headers pinned; GitHub Actions compiles the PS4 target and creates a PKG artifact.
2. **Console prototype — pending.** Verify launch, DualShock 4 input, writable storage, TCP/UDP and free space on the actual console.
3. **Catalog — schema/parser foundation complete.** Version 1 JSON parser validates IDs, titles, descriptions, cover URLs, download URLs and kind; it rejects unknown/duplicate keys, malformed Unicode and oversized documents while preserving the previous catalog on failure. The SDL prototype parses a user-provided catalog at startup. A bounded source registry is implemented and tested. The PS4 OpenOrbis HTTPS transport compiles in the PKG. Remaining: wire source selection/refresh into UI, verify TLS and redirect behavior on hardware, verify publisher signatures, add search filters and metadata fields (size/version/firmware requirements).
4. **BitTorrent — protocol/storage foundation implemented; app integration is the next critical milestone.** Host-tested v1 metainfo parsing, multi-file mapping/storage, SHA-1 piece verification, resume/recheck, tracker response parsing, and peer-wire state machine are present. PS4-only code has outbound IPv4 TCP, peer handshake, and a bounded tracker → peer → verified-storage worker. **Implemented and CI-built in the current branch:** bounded inbox scanning, non-symlink `.torrent` validation, hash-addressed metainfo persistence, stable `torrent://<info-hash>` queue references, idempotent import, startup queue persistence, two background worker threads, per-job single-/multi-file storage recovery, verified-byte progress, and pause/resume through the queue. The shared PS4 HTTP runtime serializes tracker announces while peer sockets can operate concurrently. Remaining: real PS4 network/swarm validation, better per-job error visibility, cancellation latency measurement, and tests for simultaneous jobs under a controlled LAN seed. Then add multi-peer scheduling and discovery features in separate verified steps.
5. **HTTP(S) payload engine — not implemented.** Direct downloads, progress, safe filenames, error handling and resume where supported.
6. **UI — foundation present; download workflow incomplete.** Preserve the existing visual design. Finish controller navigation, import flow, queue controls, live progress, rates, peers, errors, library and settings.
7. **Library — incomplete.** Track files, size, storage location and compatibility metadata across restarts.
8. **Release — pending.** Package, test on PS4 14.05, document setup, limitations and failures; optimize after core functionality works.

## Architecture
Separate UI, catalog/source adapters, download engines, persistent queue/settings, library and diagnostics. Validate source data and paths; avoid overwriting existing files. Installation of downloaded packages is out of initial scope.

## Verification
Build and launch are separate gates. The CI package is not a console test. Record actual console test results; do not mark untested features complete. First priority is launch, controller, networking and storage before building the full UI.
