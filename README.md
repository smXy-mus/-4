# PS4 Game Hub

Native homebrew catalog and download client planned for PS4 firmware 14.05 with GoldHEN.

## Current status

- **PS4-target compilation and PKG packaging pass in GitHub Actions** using the pinned OpenOrbis v0.5.4 toolchain.
- The generated PKG is a development candidate. It has **not** yet been installed or launched on a physical PS4.
- The core parses a strict, versioned JSON catalog (schema v1) with bounds, Unicode escape handling and atomic replacement; the SDL screen parses a bundled placeholder catalog through this parser, but external file/remote source loading is not wired yet.
- The current UI contains a demo catalog and queue model with queue snapshot persistence. The core has a configurable HTTPS catalog-source registry and a tested refresh adapter: a platform-supplied fetch callback retrieves a bounded JSON response, then the strict parser validates it and atomically replaces the catalog. A PS4 OpenOrbis HTTPS transport is now compiled into the PKG: it caps catalog responses at 1 MiB, checks HTTP 200, applies connect/DNS/send timeouts and rejects TLS verification errors. It is not yet invoked by the UI; redirects and TLS behavior still need physical-console verification.
- HTTP(S) and BitTorrent transfer engines, live catalog adapters, and the local library are not implemented yet. Magnet URI syntax validation is not a torrent engine.
- BitTorrent security, source trust levels, and implementation acceptance gates are documented in [TORRENT_SECURITY.md](docs/TORRENT_SECURITY.md). Piece hashes can detect corrupted transfers; they cannot prove downloaded content is malware-free.

See the [roadmap](docs/ROADMAP.md), [catalog format](docs/catalog.md), [PS4 build guide](docs/BUILD_PS4.md), and [console test plan](docs/PS4_TEST_PLAN.md).

## Host build and tests

Requirements: CMake and a C++17 compiler.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

To build the desktop SDL prototype:

```sh
cmake -S . -B build-sdl -DHUB_SDL=ON
cmake --build build-sdl
```

## PS4 package

The [PS4 OpenOrbis package workflow](https://github.com/smXy-mus/-4/actions/workflows/ps4-build.yml) builds a PKG and publishes it as a downloadable Actions artifact. The artifact is not a claim of console compatibility; complete Gate A and Gate B in `docs/PS4_TEST_PLAN.md` on the actual target before treating the app as launch-tested.

## Content scope

Use only homebrew and files that you own or are authorized to distribute or download. CI and console tests use project-owned or harmless test payloads; commercial game packages are not test inputs.
