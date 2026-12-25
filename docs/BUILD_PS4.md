# PS4 build

Target: PS4 firmware 14.05 with GoldHEN. A successful host build is not proof of console compatibility.

## Pinned toolchain

- OpenOrbis release: [v0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4)
- Archive: `toolchain-llvm-18.tar.gz`
- SHA-256: `3c7cd5bb593ca74fa1c13fd59f3938dc0fc07985167f7275063019e63abe4526`
- Target triple: `x86_64-pc-freebsd12-elf`
- SDL2 and PS4 system link flags follow the official OpenOrbis `samples/SDL2/Makefile`.
- SDL2 headers are pinned separately to OpenOrbis' SDL-PS4 mirror commit `7774cf3e7d04448c44d569c50d1f9a4532a2efe7`.

The release metadata publishes the archive digest; CI verifies it before extraction. Do not silently substitute a moving toolchain branch or an unverified archive.

## Build on Linux

Install host tools (Ubuntu 24.04):

```sh
sudo apt-get update
sudo apt-get install clang-18 lld-18 make libicu-dev
```

Extract the official release so that `link.x`, `include/`, `lib/` and `bin/linux/` are at the toolchain root, then:

```sh
export OO_PS4_TOOLCHAIN="$HOME/opt/openorbis"
git clone https://github.com/OpenOrbis/SDL-PS4.git "$HOME/opt/SDL-PS4"
git -C "$HOME/opt/SDL-PS4" checkout --detach 7774cf3e7d04448c44d569c50d1f9a4532a2efe7
export SDL2_INCLUDE_DIR="$HOME/opt/SDL-PS4/include"
make ps4
```

Expected outputs on a successful build:

- `build/ps4/hub.elf` — PS4-target ELF.
- `eboot.bin` — converted Orbis executable.
- `IV0000-HUBS00001_00-PS4GAMEHUB000001.pkg` — installable package candidate.

The Makefile builds the existing SDL2 interface and core model. On the PS4 target, the UI uses the OpenOrbis SDL-PS4 software-renderer path and the SDL joystick API for DualShock 4 input; it does not rely on the desktop GameController backend. SDL2 headers are fetched from the pinned OpenOrbis SDL-PS4 mirror commit `7774cf3e7d04448c44d569c50d1f9a4532a2efe7`; the static SDL2 library comes from the pinned toolchain archive. For a local build, clone that exact commit and set `SDL2_INCLUDE_DIR` to its `include/` directory. It stages the official sample's `right.sprx`, `libc.prx`, and `libSceFios2.prx`; the icon is generated from the repository's base64 PNG source. The generated package is a development artifact, not a claim of tested firmware compatibility.

## CI

The `PS4 OpenOrbis package` workflow downloads the pinned release, verifies SHA-256, compiles the PS4 target, packages it, and uploads the PKG/ELF outputs as an Actions artifact. The legacy OpenOrbis `PkgTool.Core` package utility needs the OpenSSL 1.1 runtime; CI installs that compatibility library from Ubuntu's signed Focal Security repository on the ephemeral runner only. It is not bundled into the PS4 package. It is separate from the desktop SDL/core test workflow.

## Current limitations

- The package build is verified in CI, but the package has not yet been installed or launched on a physical PS4.
- The SDL2 port in the toolchain archive must be present for the PS4 compile/link to succeed.
- The current SDL prototype still uses a demo catalog and does not perform HTTP or BitTorrent transfers.
- The queue snapshot path is still a prototype path; the writable PS4 app-data location must be confirmed on-console before persistence is considered supported.
- No automated deployment to a console is performed by CI.

## Official references

- [OpenOrbis v0.5.4 release](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4)
- [Official SDL2 sample Makefile](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/samples/SDL2/Makefile)
- [OpenOrbis homebrew packaging guide](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/docs/MD/Building%20Homebrew.md)
