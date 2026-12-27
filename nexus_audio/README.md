# NEXUS AUDIO

Native PS4 DAW project, isolated from PS4 Game Hub on branch `nexus-audio`.

The interface follows the familiar pattern-based workflow of FL Studio while using original NEXUS artwork, labels and code.

## Current UI prototype

Latest verified CI package: commit `bdd6fc0253147d6b5bbf63fd08b62fd5088137de` (OpenOrbis v0.5.4, GitHub Actions run [52183471207](https://github.com/smXy-mus/-4/actions/runs/52183471207)). The PS4 package and FSELF header checks passed. A newer change set is being rebuilt; physical-console launch and controller mapping remain unverified.

- Native SDL2 application shell for PS4.
- Workspace tabs: Playlist, Channel Rack, Piano Roll, Mixer and Browser.
- Transport strip with Play/Stop state, tempo adjustment, pattern selector and metronome toggle (UI state only).
- Clickable Playlist lanes; eight independent 16-step Channel Rack rows; a 12-pitch × 16-step Piano Roll note matrix; selectable Mixer strips and Browser categories.
- Original dark UI palette and built-in bitmap type; no third-party proprietary UI assets.
- Keyboard/mouse input and initial SDL joystick navigation for DualShock 4.
- Audio is deliberately disabled in this pass. No AudioOut initialization is performed.

## Packaging correction

The previous Makefile ran `create-fself` to produce the real `eboot.bin`, then copied the intermediate OELF over it. That replaced the launchable FSELF with the intermediate executable. The current Makefile follows the OpenOrbis SDL2 sample convention: `create-fself` produces `eboot.bin` directly, while OELF remains a separate build artifact. The UI build also links SDL2 and uses the OpenOrbis toolchain's `piglet` runtime modules (`libc.prx`, `libSceFios2.prx` and `right.sprx`).

## Build

With OpenOrbis v0.5.4 installed and `OO_PS4_TOOLCHAIN` set:

```sh
make -C nexus_audio/ps4 clean
make -C nexus_audio/ps4
```

The build requires the OpenOrbis SDL2 headers and static library, plus the toolchain's `piglet` runtime modules. CI verifies the executable/package outputs, but a successful cross-build does not prove launch on physical hardware.

## Controls

- Mouse: click tabs, transport and editor cells.
- Space: toggle UI play state (no sound).
- F1–F5: switch workspaces.
- Left/Right + Enter: step navigation and activation.
- DS4: L1/R1 switch workspaces, Cross activate, Circle stop, Options toggle play, L2/R2 and D-pad navigate steps/focus. Indices follow the OpenOrbis SDL2 sample; physical mapping still needs validation.

## Not implemented yet

- Audio playback, recording, synthesis or AudioOut backend.
- Persistent NXA project editing and save/load.
- Real clip editing, automation lanes, plugin hosting and functional mixer routing.
- Final responsive scaling and complete controller remapping.

## Existing engine

The fixed-capacity 128-track stereo engine and host-side tests remain in `include/`, `src/` and `tests/`. They are not connected to the UI prototype yet.
