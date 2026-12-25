# PS4 build investigation

Target: PS4 firmware 14.05 with GoldHEN. No console test has been performed.

## Pinned toolchain baseline

The current official OpenOrbis release checked for this project is **v0.5.4**, asset `toolchain-llvm-18.tar.gz`:
https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4

Asset SHA-256 (from the GitHub release metadata):
`3c7cd5bb593ca74fa1c13fd59f3938dc0fc07985167f7275063019e63abe4526`

Use the release archive rather than an arbitrary checkout of the moving `master` branch. Record the archive hash and the host clang/clang++/lld versions in the build log. The toolchain README documents the `OO_PS4_TOOLCHAIN` environment variable and the required LLVM linker/compiler tools:
https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain

## Official sample-first gate

Before adapting Game Hub, build the unmodified official SDL2 sample on the host:

- Sample source and Makefile: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/tree/master/samples/SDL2
- The sample Makefile targets `x86_64-pc-freebsd12-elf`, uses the toolchain sysroot and C++ headers, links `-lSDL2` and PS4 system libraries, then runs the ELF/package tools.
- Set `OO_PS4_TOOLCHAIN` to the extracted toolchain root and follow the sample's Linux Makefile from its sample directory.
- Do not copy the sample's package identity into Game Hub; use a unique homebrew title ID and content ID.

The official sample Makefile is the reference for the PS4 SDL2 compile/link flags. The desktop CMake target in this repository is only a host prototype and is not a PS4 package build.

## Gates

1. Pin and verify the v0.5.4 release archive and matching host LLVM tools.
2. Build the unmodified official hello/SDL sample on Linux or WSL before adapting it.
3. Build a minimal Game Hub package using the official sample's toolchain and packaging flow.
4. Test launch and DualShock 4 input on the console.
5. Identify the actual writable app-data path; test file write/read and queue persistence.
6. Test TCP/HTTP against a controlled LAN endpoint and verify a downloaded test file by size and SHA-256.
7. Only after these pass, port the torrent engine and test with project-owned or otherwise authorized sample content.

## Package and console notes

OpenOrbis packaging requires the generated `eboot.bin` plus package metadata and required system files. Follow the sample's `Makefile` and package layout rather than inventing a GP4 layout. The official SDL2 sample includes `sce_sys` metadata and module files; check the selected v0.5.4 archive for the exact contents expected by that release.

Install and launch testing is a separate gate from a successful host build. Record the console firmware, GoldHEN version, package build commit, exact error text and result for every test. Do not mark firmware compatibility or writable paths as verified until tested on the target.

## References

- OpenOrbis releases: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases
- Official SDL2 sample: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/tree/master/samples/SDL2
- Official homebrew packaging guide: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/docs/MD/Building%20Homebrew.md
