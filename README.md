# PS4 Game Hub

Native homebrew catalog and download client planned for PS4 firmware 14.05 with GoldHEN.

## Current status

- **PS4-target compilation and PKG packaging pass in GitHub Actions** using the pinned OpenOrbis v0.5.4 toolchain.
- The generated PKG is a development candidate. It has **not** yet been installed or launched on a physical PS4.
- The catalog parser, source registry, HTTPS transport, persistent queue, and SDL controller UI foundation are present. Remote catalog refresh is not wired to the UI.
- The BitTorrent v1 foundation includes bounded single-file/multi-file metainfo parsing, exact info-hash calculation, verified-piece storage, resume/recheck, tracker announce/response parsing (compact and dictionary IPv4 peers), peer-wire state machine, PS4 TCP peer transport, and a PS4 tracker-to-peer-to-storage worker.
- **Torrent import is now wired into the queue.** Place authorized `.torrent` files in `/data/ps4-game-hub/inbox`; on startup the app validates regular files, stores metainfo under a SHA-1 info-hash filename, and adds durable `torrent://<info-hash>` queue entries. The host prototype accepts an inbox path as its third argument and metainfo-store path as its fourth argument. Import does not yet start network downloads: the scheduler is not connected to queue lifecycle, and live progress/rates are not available.
- HTTP(S) payload downloads are not implemented. Magnet URI syntax validation is not magnet metadata exchange.
- BitTorrent currently supports v1 over HTTP(S) trackers and outbound IPv4 TCP peers only. UDP trackers, DHT/PEX, inbound seeding, multi-peer piece scheduling, and Rest Mode operation are not implemented.
- BitTorrent security, source trust levels, and implementation acceptance gates are documented in [TORRENT_SECURITY.md](docs/TORRENT_SECURITY.md). Piece hashes can detect corrupted transfers; they cannot prove downloaded content is malware-free.

For the current import-only prototype, copy `.torrent` files into `/data/ps4-game-hub/inbox` before launching. Imported jobs appear in the queue; do not expect network activity until the scheduler milestone is complete.

See the [roadmap](docs/ROADMAP.md), [catalog format](docs/catalog.md), [PS4 build guide](docs/BUILD_PS4.md), and [console test plan](docs/PS4_TEST_PLAN.md).

## Host build and tests

Requirements: CMake and a C++17 compiler.

    cmake -S . -B build
    cmake --build build
    ctest --test-dir build --output-on-failure

To build the desktop SDL prototype:

    cmake -S . -B build-sdl -DHUB_SDL=ON
    cmake --build build-sdl

## PS4 package

The [PS4 OpenOrbis package workflow](https://github.com/smXy-mus/-4/actions/workflows/ps4-build.yml) builds a PKG and publishes it as a downloadable Actions artifact. The artifact is not a claim of console compatibility; complete Gate A and Gate B in docs/PS4_TEST_PLAN.md on the actual target before treating the app as launch-tested.

## Content scope

Use only homebrew and files that you own or are authorized to distribute or download. CI and console tests use project-owned or harmless test payloads; commercial game packages are not test inputs.
