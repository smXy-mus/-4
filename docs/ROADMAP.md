# PS4 Game Hub
Target: PS4 firmware 14.05 with GoldHEN. GoldHEN version unknown; do not require an update.

**Verified on CI:** OpenOrbis v0.5.4 target compilation, EBOOT conversion, SFO generation and PKG packaging. **Not verified:** installation or launch on a physical PS4, storage access, networking and real controller behavior.

## Scope
Native homebrew app with PS4 and homebrew catalogs from authorized sources, cover art, search, filters, HTTP(S) downloads, BitTorrent for authorized content, local library and DualShock 4 navigation. Sources are configurable independently of the downloader. No automatic installation assumed.

## Milestones
1. **Environment and package prototype — CI build complete, console validation pending.** OpenOrbis v0.5.4 and SDL2 headers pinned; GitHub Actions compiles the PS4 target and creates a PKG artifact.
2. **Console prototype — next.** Verify launch, DualShock 4 input, writable storage, TCP/UDP and free space on the actual console.
3. **Catalog — schema/parser foundation complete.** Version 1 JSON parser validates IDs, titles, descriptions, cover URLs, download URLs and kind; it rejects unknown/duplicate keys, malformed Unicode and oversized documents while preserving the previous catalog on failure. The SDL prototype now parses a bundled placeholder catalog at startup. A bounded source registry is now implemented: HTTPS endpoint validation, enabled/disabled state, unverified/pinned trust labels, duplicate rejection and a 32-source cap. It is compiled into both host and PS4 targets and has dedicated tests. The PS4 OpenOrbis HTTPS callback is now implemented and compiles in the PKG: bounded 1 MiB reads, HTTP 200 check, connect/DNS/send timeouts and fail-closed TLS verification callback. Remaining: verify TLS and redirect behavior on hardware, wire source selection/refresh into the UI, verify publisher signatures, add search filters and metadata fields (size/version/firmware requirements).
4. **BitTorrent — not implemented.** The current queue only accepts magnet URI syntax; it does not parse .torrent files or transfer data. Implementation acceptance gates (metainfo parsing, piece verification, peer-wire, discovery, PS4 networking and hardware tests) are defined in [TORRENT_SECURITY.md](TORRENT_SECURITY.md). Do not advertise a working torrent client or malware-free downloads until the relevant gates have passed.
5. **HTTP(S).** Direct downloads, progress, safe filenames, error handling and resume where supported.
6. **UI.** Controller navigation, on-screen search, catalog cards, downloads, library and settings.
7. **Library.** Track files, size, storage location and compatibility metadata across restarts.
8. **Release.** Package, test on PS4 14.05, document setup, limitations and failures; optimize after core functionality works.

## Architecture
Separate UI, catalog/source adapters, download engines, persistent queue/settings, library and diagnostics. Validate source data and paths; avoid overwriting existing files. Installation of downloaded packages is out of initial scope.

## Verification
Build and launch are separate gates. The CI package is not a console test. Record actual console test results; do not mark untested features complete. First priority is launch, controller, networking and storage before building the full UI.
