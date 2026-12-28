# NEXUS AUDIO

Native PS4 DAW project, isolated from PS4 Game Hub on branch `nexus-audio`.

The interface follows the familiar pattern-based workflow of FL Studio while using original NEXUS artwork, labels and code.

## Current UI prototype

The latest source is on `nexus-audio`; use only a PKG from a successful [NEXUS AUDIO PS4 UI build](https://github.com/smXy-mus/-4/actions/workflows/nexus-audio-ps4-probe.yml?query=branch%3Anexus-audio). Physical-console launch and controller mapping remain unverified.

- Native SDL2 application shell for PS4.
- Workspace tabs: Playlist, Channel Rack, Piano Roll, Mixer and Browser.
- Transport strip with Play/Stop state, tempo adjustment, pattern selector and metronome toggle (UI state only).
- Playlist with a fixed-capacity 32-clip model: click empty space to create, drag to move, drag the right edge to resize, Ctrl-drag marquee selection, Ctrl+Shift-drag additive marquee, Shift-click toggle selection, Ctrl+A select all, Ctrl+D duplicate selected clips, Delete remove and arrow keys move the selected group; Shift+Left/Right resize the selected group. Channel Rack has eight independent 16-step rows with drag-paint. Piano Roll uses a fixed-capacity 256-note model with draw, move, resize, delete, velocity editing, transpose, group selection/marquee, group edit/duplicate, pitch/time scrolling and Ctrl+wheel zoom. Mixer has INSERTS, BUS and FX RETURNS banks: 11 legacy inserts plus Master, all 32 buses and all 16 FX returns across pages. Bus/FX strips expose gain, pan, mute, solo, typed output routing and four independently selectable sends with editable levels/destinations. The graph rejects feedback cycles. Browser is now a real filesystem view: project samples at `/data/nexus_audio/samples`, USB mount points `/mnt/usb0` and `/mnt/usb1`, and `/data` fallback. It lists folders and WAV files, supports folder navigation, mouse wheel, keyboard and DS4 selection, displays WAV sample rate/channels/bit depth/duration, previews WAV through AudioOut, stops preview independently, and copies selected USB WAVs into the project sample library.
- Original dark UI palette and built-in bitmap type; no third-party proprietary UI assets.
- Keyboard/mouse input and initial SDL joystick navigation for DualShock 4. A 32-snapshot session-only undo/redo history covers Playlist, Piano Roll, Channel Rack steps, Mixer controls, BPM and metronome state; keyboard Ctrl+Z/Ctrl+Shift+Z (or Ctrl+Y) and DS4 Square/Triangle invoke undo/redo outside the Mixer context. NXA v5 save/load covers Playlist clips, Piano Roll notes, Channel Rack steps, BPM, metronome, all 128 legacy mixer strips, Master gain, legacy routes/sends, plus 32 buses, 16 FX returns and typed routes/four sends for all 176 graph nodes. v1–v4 migrations are covered by fixtures. Ctrl+S saves and Ctrl+O loads `/data/nexus_audio/current.nxa`.
- F10 starts/stops the native PS4 AudioOut worker. Pattern clips are rendered by the scheduler/synth/mixer path when the UI transport is running. Browser WAV preview is decoded on the control side, converted to 48 kHz float stereo and transferred to the worker through a bounded queue. The worker submits 256-frame output blocks. Physical-console audible output is not yet verified.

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

- Mouse: click tabs, transport and editor cells; in Playlist click empty timeline space to create a pattern clip, drag selected clips to move them, and drag the right edge to resize. Ctrl-drag a rectangle to select multiple clips; Ctrl+Shift-drag adds to the current selection; Shift-click toggles an individual clip. In Mixer, drag faders for gain, drag the pan strip for balance, click M/S to toggle mute/solo, click OUT to cycle output routing. In Bus/FX banks select S1–S4, toggle the selected send, Shift-click its row to cycle destination, and drag its level bar. In Browser, double-click a folder to enter it, double-click a WAV to preview, use UP/REFRESH/PROJECT/USB 0/USB 1, Add to Project Library and Play/Stop Preview. Keyboard R cycles output, G toggles the selected send, H cycles its destination, `[` / `]` selects slots and `,` / `.` adjusts level.
- Space: toggle UI play state (no sound).
- F5: Playlist; F6: Channel Rack; F7: Piano Roll; F10: Browser; F9: Mixer.
- Playlist: Ctrl+N create, Ctrl+A select all, Ctrl+D duplicate selected clips, Delete/Backspace remove, arrows move the selected group, Shift+Left/Right resize the selected group. Piano Roll: click empty cell to draw; drag body to move; drag edge to resize; right-click to delete; Shift-click adds/removes notes; Ctrl-drag selects a marquee; Ctrl+A selects all; Ctrl+D duplicates; Delete removes; arrows move/transpose, Ctrl+Up/Down shifts an octave; Shift+Left/Right resizes; velocity lane supports click/drag. Mouse wheel scrolls pitch, Ctrl+wheel zooms time, Shift+wheel scrolls timeline.
- DS4: L1/R1 switch workspaces, Cross activate, Circle stop, Options toggle play; in Browser use D-pad Up/Down to select, Left/Circle to go up, Right/Cross to open/preview and Triangle to preview; Options+Cross saves, Options+Circle loads and Options+Square selects all Playlist clips or Piano Roll notes. L2+Cross deletes, R2+Cross duplicates, L2+Up shrinks and R2+Up extends the selected group. In Mixer, D-pad selects a strip, L2/R2 adjust gain, L2+Left/Right selects send slot, R2+Left/Right adjusts its level, R2+Square cycles its destination, Square toggles mute and Triangle toggles solo. Controller mapping still needs physical validation. Indices follow the OpenOrbis SDL2 sample; physical mapping still needs validation.

## Not implemented yet

- Playlist audio clip source references, drag-and-drop sample placement, waveform display, sample trim/loop/time-stretch, recording and full sampler/instrument hosting.
- Save As, rotating autosave generations, recovery-choice dialog, persistent media references/project portability and persistent undo history. A single recovery snapshot is written every 60 seconds; Ctrl+Shift+O restores it, and startup falls back to it if the primary project is missing. Undo/redo currently exists only as a 32-snapshot in-memory session history.
- Piano Roll copy/paste, quantize, scale highlighting and active snap-grid behavior.
- Playlist marquee/zoom, slice/mute tools and real context menus.
- PS4 UI-to-engine integration, PS4 AudioOut, audible playback/recording and meters. The host AudioEngine now has a tested `process_routed()` path for Track/Bus/FX summing and all four sends, but the PS4 UI still does not call it. Host-side insert DSP and graph processing are not connected to AudioOut. Browser file operations, plugin hosting and floating windows remain unimplemented.
- Complete DS4 stick navigation/remapping and physical-console validation.

## Existing engine

The fixed-capacity MixerGraphModel describes typed routes for 128 tracks, 32 buses and 16 FX returns, with four sends per node and cycle rejection across mixed node types. NXA v5 persists this graph and the bus/FX channel controls, with v4 migration coverage. The PS4 Mixer exposes paged INSERTS, BUS and FX RETURNS banks. All 32 buses and 16 FX returns have editable gain, pan, mute, solo, typed output and four send slots through mouse, keyboard and DualShock 4.

The host AudioEngine exposes `process_routed()`, which topologically processes Track/Bus/FX graph routes, applies track and bus/return gain/pan/mute, handles all four send slots and sums to stereo Master. It uses caller-owned fixed workspace and bounded 256-frame chunks; host tests cover Track → Bus routing, parallel sends, delay continuity across chunks and zero allocations in the render path. Bus/FX solo is still editor state only.

The engine remains separate from the PS4 UI prototype: effects and graph processing are not yet exposed to the UI's audio path, the Playlist/transport does not feed the engine, and no PS4 AudioOut output is active. The UI build deliberately runs with audio disabled.

**Clipboard prototype:** Playlist clips and Piano Roll notes support bounded group copy/paste. Keyboard: Ctrl+C / Ctrl+V. DualShock 4: Options+Triangle / L2+Triangle. Clipboard is session-only; controller mapping still requires physical console validation.

### PS4 audio output diagnostic

On a PS4 build, press **F10** to start or stop a quiet 440 Hz AudioOut test tone. This is a hardware-path diagnostic, not DAW playback; Playlist and Piano Roll content are not yet connected to audible rendering. The port is opened only while the probe is active.
