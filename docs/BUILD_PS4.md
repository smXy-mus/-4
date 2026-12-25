# PS4 build investigation
Target: firmware 14.05 with GoldHEN. No console test has been performed.

Use the open-source OpenOrbis PS4 Toolchain: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain
Start from its official samples and release assets, not a Sony SDK. The SDK supplies headers, stubs and tools; use the compiler/runtime versions specified by the selected release. SDL2 sample shows package metadata and linking:
https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/tree/master/samples/SDL2

## Gates
1. Pin a release and install the matching compiler and .NET runtime as required by that release.
2. Build the unmodified hello or SDL sample on Linux/WSL before adapting it.
3. Build a minimal Game Hub package; test launch and controller input on the console.
4. Test writable app storage, free space and TCP/UDP using a controlled local endpoint.
5. Only then port a torrent engine and integrate the catalog/UI.

The host CMake project is not a PS4 package build. Do not treat host tests as console validation. Firmware compatibility and actual writable paths must be checked on the target.
