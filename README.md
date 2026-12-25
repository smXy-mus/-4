# PS4 Game Hub
Native homebrew catalog and download client planned for PS4 14.05 with GoldHEN.

See [roadmap](docs/ROADMAP.md). Current code is a portable C++ queue model, not a working PS4 app or torrent engine. It does not download files yet.

Host build and tests (CMake and a C++17 compiler):
```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```
Next: PS4 toolchain and packaging prototype, console validation, catalog adapters and actual download engines. Only use content you are authorized to distribute or download.
