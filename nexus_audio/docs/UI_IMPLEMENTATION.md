# Native UI prototype — implementation status

## Product direction

NEXUS AUDIO is a native PS4 homebrew DAW prototype with an original dark interface and a workflow inspired by pattern-based desktop DAWs. It is not a browser wrapper. The current build is an editor/UI prototype: the transport and mixer are visual/editor state only, and the audio engine is not connected to the UI.

## Workspaces

- **Playlist:** 16-bar visible ruler, six lanes, fixed-capacity 32-clip model. Pattern and audio clip blocks are placeholders; there is no media playback. Ctrl-drag draws a rectangle selection, Ctrl+Shift-drag adds to it, Shift-click toggles individual clips, and Ctrl+A selects all. Selected clips can be moved/resized as a group, duplicated, deleted, sliced at the current Playlist bar, and muted/unmuted as a group. The visible Playlist toolbar provides Select, Draw, Slice and Mute tools; E/P/C/M select the corresponding tool. In Slice mode, click inside a clip at the cut bar; in Mute mode, click a clip to toggle it. The right-click menu exposes Copy, Paste, Duplicate, Delete, Slice and group Mute. Slice checks free capacity before modifying anything; muted clips are visibly darkened and labeled MUTED.
- **Channel Rack:** eight rows with independent 16-step boolean patterns. Click toggles a step; left-drag paints the same state across steps in the active row.
- **Piano Roll:** fixed-capacity 256-note model. The view shows 12 pitch rows and 16 timeline steps. Empty-cell click creates a note; body drag moves it; right-edge drag resizes it; right-click opens a contextual edit menu with Copy, Paste, Duplicate and Delete actions. Ctrl-drag marquee, Ctrl+Shift additive marquee, Shift-click toggle selection, group move/resize/transpose/velocity, duplicate and delete are supported. Note velocity is constrained to the valid 1–127 range both when creating/editing notes and when importing project state. Keyboard arrows edit selected notes; Ctrl+Up/Down transposes by an octave; Shift+Left/Right resizes; PageUp/PageDown scroll by 16 steps.
- **Mixer:** twelve visual strips including Master. Faders, inserts, routing and effects are not connected to audio.
- **Browser:** eight category rows and a placeholder content area. File browsing/import is not implemented.

## Input

### Keyboard and mouse

- Space toggles the UI Play state; the Stop button and Escape stop/cancel their respective UI action (Escape cancels active gestures and does not quit).
- Ctrl+S saves the current project; Ctrl+O loads it; Ctrl+Shift+O attempts autosave recovery.
- Ctrl+Z undo; Ctrl+Shift+Z or Ctrl+Y redo.
- Ctrl+A selects all clips/notes in Playlist or Piano Roll; Ctrl+D duplicates the selected group; Delete/Backspace deletes it.
- Ctrl+N creates a Playlist clip. Ctrl+B duplicates the Playlist selection.
- F5 Playlist, F6 Channel Rack, F7 Piano Roll, F8 Browser, F9 Mixer.
- Playlist and Piano Roll use pointer hit-testing and drag gestures for editing. The Piano Roll mouse wheel changes pitch range; Ctrl+wheel changes horizontal cell width; Shift+wheel scrolls the timeline.
- Channel Rack mouse drag paints steps in one row.

### DualShock 4

The code polls SDL joystick button indices based on the OpenOrbis SDL2 sample mapping. The physical mapping has not yet been confirmed on a console.

- L1/R1 switch workspaces.
- Cross activates the focused editor item; Circle stops the UI transport; Options toggles the UI Play state.
- D-pad navigates focus or the selected content; L2/R2 move selected content horizontally.
- Options+Cross saves; Options+Circle loads.
- Options+Square selects all in Playlist/Piano Roll.
- L2+Cross deletes; R2+Cross duplicates.
- L2+Up / R2+Up shrink or extend selected clips/notes.
- Square undo; Triangle redo.

## Project persistence

The current NXA v2 binary project file stores:
- up to 32 Playlist clips, including mute state;
- up to 256 Piano Roll notes;
- all 8×16 Channel Rack step flags;
- BPM and metronome state.

The file uses a 16-byte header with NXAP magic, version, payload size and CRC32. New saves use v2; the loader remains backward-compatible with v1 files and defaults their clip mute state to off. Serialization is explicit little-endian; loading validates into a temporary candidate before replacing editor state. Saving writes a sibling temporary file and renames it into place. The app loads the main project on startup, attempts autosave recovery if no valid main project exists, and writes an autosave at 60-second intervals. Ctrl+Shift+O also attempts autosave recovery.

Known persistence limits: no Save As dialog, no media references, no track routing/plugin/automation state, no persistent undo history, and no fsync durability guarantee for the file/directory rename sequence.

## History and realtime constraints

A fixed-capacity 32-snapshot in-memory history covers Playlist, Piano Roll, Channel Rack steps, BPM and metronome state. Undo history is session-only. The editor models use fixed-capacity storage; audio callback allocation behavior is not applicable yet because no audio callback is connected to this UI.

## Platform and package

The PS4 package is built with the pinned OpenOrbis toolchain and SDL2 port. OELF is an intermediate artifact; `create-fself` generates the final `eboot.bin`. The final eboot is checked for FSELF magic before packaging. The current UI build is a software-rendered SDL surface at a fixed 1920×1080 logical size; adaptive resolution/scaling has not been implemented.

## Explicitly not implemented

- AudioOut backend integrated with the DAW engine; audible playback, recording, metering or latency handling.
- Audio clip decoding/playback, WAV import/export, MIDI file import/export or project media management.
- Real mixer faders, routing, sends, inserts, effects, instruments or plugin loading.
- Piano Roll quantize, scale highlighting and an active snap-grid selector.
- Playlist zoom/scroll.
- Mixer gestures, Browser file operations, plugin windows, floating/dockable panels and full window management.
- Physical PS4 launch validation, actual DS4 mapping verification, and end-to-end keyboard/mouse/controller acceptance tests.

A successful cross-build proves that the package was produced and its executable format checks passed. It does not prove that the app launches or that controls work on physical hardware.


## Clipboard (fixed-capacity prototype)

Playlist and Piano Roll models now expose fixed-capacity copy/paste operations. Copy compacts the current selection into bounded arrays; paste preserves relative time/track or time/pitch offsets, assigns fresh IDs, selects the pasted group, validates all source records, and rejects insufficient destination capacity without partial insertion. In the native UI prototype, Ctrl+C/Ctrl+V operate in the active Playlist or Piano Roll. DualShock 4 uses Options+Triangle to copy and L2+Triangle to paste. Clipboard contents are session-only and are not written into the NXA project file. Physical controller behavior remains unverified.


## Context menus

Playlist and Piano Roll right-click open an in-app contextual menu with Copy, Paste, Duplicate and Delete. The menu can be dismissed with Escape or by clicking outside it. Copy/Paste use the same fixed-capacity session clipboard as Ctrl+C/Ctrl+V. Menu actions operate on the current selection; right-clicking an unselected clip/note makes it the current target. This menu is implemented in the UI source but still requires physical PS4 mouse testing.


## Playlist slicing

The Playlist model supports transactional slicing of all selected clips that cross a chosen bar. Each crossing clip becomes left and right segments with preserved track/type and a fresh ID for the right segment. Existing selection is retained across the split. The operation first counts required free slots; if capacity is insufficient, no clip is modified. In the UI prototype, choose the `SLICE` toolbar tool (or press `C`) and click inside the selected clip at the desired cut bar; the context menu also offers an immediate `SLICE` command at the bar under the pointer. Audio remains offline, so this edits arrangement metadata only and does not split media files.


## Playlist mute

Playlist clips carry a mute flag in the editor model. `M` selects the visible Mute tool; clicking a clip toggles that clip. The context menu's Mute action toggles the selected group: if every selected clip is already muted, it unmutes the group, otherwise it mutes the group. Muted clips are labeled `MUTED` as well as rendered with a subdued fill, so the state is not conveyed by color alone. This is currently arrangement metadata only; it does not silence playback because the audio engine is not connected. DualShock 4 currently uses `L2 + Square` for the group action (the physical mapping remains unverified). NXA v2 persists this flag and v1 projects load with mute disabled.


## Mixer controls (current native UI prototype)

- Mixer state is held in a fixed-capacity 128-channel model with gain, pan, mute and solo plus a Master gain.
- The visible 12-strip page currently exposes 11 insert channels and Master. The model and project format reserve 128 channels.
- Mouse: drag the vertical fader area to change gain; drag the pan strip to change balance; M/S buttons toggle mute and solo.
- Keyboard: focus a strip with Up/Down; Left/Right adjust gain; Shift+Left/Right adjust pan.
- DualShock 4: D-pad changes strip focus; L2/R2 adjust focused gain; Square toggles mute; Triangle toggles solo. Physical controller mapping remains unverified.
- Mixer controls participate in the bounded in-memory undo snapshot.
- NXA v3 saves/restores all 128 channels and Master gain; v1/v2 migration defaults mixer values.
- These are editor controls only. The current prototype remains AUDIO OFFLINE; the mixer does not yet affect audible output, routing or meters.
