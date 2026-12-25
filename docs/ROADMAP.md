# PS4 Game Hub
Target: PS4 firmware 14.05 with GoldHEN. GoldHEN version unknown; do not require an update. No build or console compatibility verified yet.

## Scope
Native homebrew app with PS4 and homebrew game catalogs from authorized sources, cover art, search, filters, BitTorrent and HTTP(S) downloads, local library and DualShock 4 navigation. Sources are configurable independently of the downloader. No automatic installation assumed.

## Milestones
1. Environment: identify suitable PS4 homebrew SDK, dependencies and packaging; build a minimal test package.
2. Console prototype: verify launch, controller input, TCP/UDP, writable storage and free space on the actual console.
3. Catalog: define versioned JSON source format with title, cover, description, size, version, firmware requirements and authorized download URL; add search and filters, refresh without rebuild.
4. BitTorrent: assess libtorrent portability; support magnet and torrent files, progress, pause/resume, queue persistence and integrity checks. Test with authorized sample content.
5. HTTP(S): direct downloads, progress, safe filenames, error handling and resume where supported.
6. UI: controller navigation, on-screen search, catalog cards, downloads, library and settings.
7. Library: track files, size, storage location and compatibility metadata across restarts.
8. Release: package, test on PS4 14.05, document setup, limitations and failures; optimize after core functionality works.

## Architecture
Separate UI, catalog/source adapters, download engines, persistent queue/settings, library and diagnostics. Validate source data and paths; avoid overwriting existing files. Installation of downloaded packages is out of initial scope.

## Verification
Build and launch are separate gates. Record actual console test results; do not mark untested features complete. First priority is SDK, launch, networking and storage before building the full UI.
