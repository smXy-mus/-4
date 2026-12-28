# NEXUS AUDIO

Native PS4 DAW project, isolated from PS4 Game Hub on branch `nexus-audio`.

The interface follows the familiar pattern-based workflow of FL Studio while using original NEXUS artwork, labels and code.

## Current UI prototype

The latest source is on `nexus-audio`; use only a PKG from a successful [NEXUS AUDIO PS4 UI build](https://github.com/smXy-mus/-4/actions/workflows/nexus-audio-ps4-probe.yml?query=branch%3Anexus-audio). Physical-console launch and controller mapping remain unverified.

- Native SDL2 application shell for PS4.
- Workspace tabs: Playlist, Channel Rack, Piano Roll, Mixer and Browser.
- Transport strip with Play/Stop state, tempo adjustment, pattern selector and metronome toggle (UI state only).
- Playlist with a fixed-capacity 32-clip model: click empty space to create, drag to move, drag the right edge to resize, Ctrl-drag marquee selection, Ctrl+Shift-drag additive marquee, Shift-click toggle selection, Ctrl+A select all, Ctrl+D duplicate selected clips, Delete remove and arrow keys move the selected group; Shift+Left/Right resize the selected group. Channel Rack has eight independent 16-step rows with drag-paint. Piano Roll uses a fixed-capacity 256-note model with draw, move, resize, delete, velocity editing, transpose, group selection/marquee, group edit/duplicate, pitch/time scrolling and Ctrl+wheel zoom. Mixer now has a fixed 128-channel model; the visible page exposes 11 inserts plus Master with editable gain, pan, mute, solo, output routing and one visible send slot. The routing graph rejects feedback cycles. Browser categories remain placeholders.
- Original dark UI palette and built-in bitmap type; no third-party proprietary UI assets.
- Keyboard/mouse input and initial SDL joystick navigation for DualShock 4. A 32-snapshot session-only undo/redo history covers Playlist, Piano Roll, Channel Rack steps, Mixer controls, BPM and metronome state; keyboard Ctrl+Z/Ctrl+Shift+Z (or Ctrl+Y) and DS4 Square/Triangle invoke undo/redo outside the Mixer context. NXA v5 save/load covers Playlist clips, Piano Roll notes, Channel Rack steps, BPM, metronome, all 128 legacy mixer strips, Master gain, legacy routes/sends, plus 32 buses, 16 FX returns and typed routes/four sends for all 176 graph nodes. v1–v4 migrations are covered by fixtures. Ctrl+S saves and Ctrl+O loads `/data/nexus_audio/current.nxa`.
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

- Mouse: click tabs, transport and editor cells; in Playlist click empty timeline space to create a pattern clip, drag selected clips to move them, and drag the right edge to resize. Ctrl-drag a rectangle to select multiple clips; Ctrl+Shift-drag adds to the current selection; Shift-click toggles an individual clip. In Mixer, drag faders for gain, drag the pan strip for balance, click M/S to toggle mute/solo, click OUT to cycle output routing, and click ADD SEND/SEND to create/remove the first send. Keyboard R cycles output and G toggles the first send.
- Space: toggle UI play state (no sound).
- F5: Playlist; F6: Channel Rack; F7: Piano Roll; F8: Browser; F9: Mixer.
- Playlist: Ctrl+N create, Ctrl+A select all, Ctrl+D duplicate selected clips, Delete/Backspace remove, arrows move the selected group, Shift+Left/Right resize the selected group. Piano Roll: click empty cell to draw; drag body to move; drag edge to resize; right-click to delete; Shift-click adds/removes notes; Ctrl-drag selects a marquee; Ctrl+A selects all; Ctrl+D duplicates; Delete removes; arrows move/transpose, Ctrl+Up/Down shifts an octave; Shift+Left/Right resizes; velocity lane supports click/drag. Mouse wheel scrolls pitch, Ctrl+wheel zooms time, Shift+wheel scrolls timeline.
- DS4: L1/R1 switch workspaces, Cross activate, Circle stop, Options toggle play; Options+Cross saves, Options+Circle loads and Options+Square selects all Playlist clips or Piano Roll notes. L2+Cross deletes, R2+Cross duplicates, L2+Up shrinks and R2+Up extends the selected group. In Mixer, D-pad selects a strip, L2/R2 adjust gain, Square toggles mute and Triangle toggles solo. Controller mapping still needs physical validation. Indices follow the OpenOrbis SDL2 sample; physical mapping still needs validation.

## Not implemented yet

- Audio playback, recording, synthesis or the PS4 AudioOut backend.
- Save As, rotating autosave generations, recovery-choice dialog, media references, project portability and persistent undo history. A single recovery snapshot is written every 60 seconds; Ctrl+Shift+O restores it, and startup falls back to it if the primary project is missing. Undo/redo currently exists only as a 32-snapshot in-memory session history.
- Piano Roll copy/paste, quantize, scale highlighting and active snap-grid behavior.
- Playlist marquee/zoom, slice/mute tools and real context menus.
- Actual bus/return audio summing; PS4 UI controls for typed buses/FX returns and track inserts, meters and AudioOut integration. Typed graph state is persisted in NXA v5 but is not yet exposed in the PS4 UI or connected to audio summing. Host-side insert DSP exists but is not yet exposed in the UI. Editor-side output routing and sends are implemented and persisted, but do not yet route sound; Browser file operations, plugin hosting and floating windows remain unimplemented.
- Complete DS4 stick navigation/remapping and physical-console validation.

## Existing engine

The fixed-capacity MixerGraphModel describes typed routes for 128 tracks, 32 buses and 16 FX returns, with four sends per node and cycle rejection across mixed node types. NXA v5 now persists this graph and the bus/FX channel controls, with v4 migration coverage. The PS4 Mixer now exposes paged INSERTS, BUS and FX RETURNS banks. All 32 buses and 16 FX returns have editable gain, pan, mute, solo, typed output and first-send controls through mouse, keyboard and DualShock 4, backed by the same graph model and NXA v5 persistence. The graph remains editor state only and is not connected to realtime audio summing.

The host AudioEngine now has two fixed insert slots per mono track: low-pass, peak-envelope compressor, normalized saturation and a mono feedback delay. The delay uses preallocated per-track memory; the render path works in bounded 1024-frame chunks and preserves DSP state across chunk boundaries. Insert configuration is validated and can be handed to the audio thread through the bounded SPSC command queue. Host tests cover effect response, invalid settings, queued updates and chunk-boundary continuity.

This engine remains separate from the PS4 UI prototype: effects are not yet exposed in the Mixer screen, the Playlist/transport does not feed the engine, and no PS4 AudioOut output is active. The UI build still deliberately runs with audio disabled.


**Clipboard prototype:** Playlist clips and Piano Roll notes support bounded group copy/paste. Keyboard: Ctrl+C / Ctrl+V. DualShock 4: Options+Triangle / L2+Triangle. Clipboard is session-only; controller mapping still requires physical console validation.
