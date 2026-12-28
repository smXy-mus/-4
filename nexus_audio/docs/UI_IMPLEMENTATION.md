# Native UI prototype — implementation status

## Product direction

NEXUS AUDIO is a native PS4 homebrew DAW prototype with an original dark interface and a workflow inspired by pattern-based desktop DAWs. It is not a browser wrapper. The current build is an editor/UI prototype: the transport and mixer are visual/editor state only, and the host audio engine is not connected to the UI.

## Workspaces

- **Playlist:** 16-bar visible ruler, six lanes, fixed-capacity 32-clip model. Pattern and audio clip blocks are placeholders; there is no media playback. Ctrl-drag draws a rectangle selection, Ctrl+Shift-drag adds to it, Shift-click toggles individual clips, and Ctrl+A selects all. Selected clips can be moved/resized as a group, duplicated, deleted, sliced at the current Playlist bar, and muted/unmuted as a group. The visible Playlist toolbar provides Select, Draw, Slice and Mute tools; E/P/C/M select the corresponding tool. In Slice mode, click inside a clip at the cut bar; in Mute mode, click a clip to toggle it. The right-click menu exposes Copy, Paste, Duplicate, Delete, Slice and group Mute. Slice checks free capacity before modifying anything; muted clips are visibly darkened and labeled MUTED.
- **Channel Rack:** eight rows with independent 16-step boolean patterns. Click toggles a step; left-drag paints the same state across steps in the active row.
- **Piano Roll:** fixed-capacity 256-note model. The view shows 12 pitch rows and 16 timeline steps. Empty-cell click creates a note; body drag moves it; right-edge drag resizes it; right-click opens a contextual edit menu with Copy, Paste, Duplicate and Delete actions. Ctrl-drag marquee, Ctrl+Shift additive marquee, Shift-click toggle selection, group move/resize/transpose/velocity, duplicate and delete are supported. Note velocity is constrained to the valid 1–127 range both when creating/editing notes and when importing project state. Keyboard arrows edit selected notes; Ctrl+Up/Down transposes by an octave; Shift+Left/Right resizes; PageUp/PageDown scroll by 16 steps.
- **Mixer:** INSERTS, BUS and FX RETURNS banks. Inserts show 11 legacy channels plus Master. Bus and FX banks page through all 32 buses and 16 FX returns plus a Master reference strip. Bus/FX gain, pan, mute, solo, typed output destination and first send slot can be edited. Routing is saved in NXA v5 but does not affect sound while the audio backend remains disconnected.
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

- L1/R1 switch workspaces; while Mixer is active, Options+L1/Options+R1 cycle the INSERTS/BUS/FX RETURNS bank.
- Cross activates the focused editor item; in Mixer it cycles the selected strip's valid output destination. Circle stops the UI transport; Options toggles the UI Play state.
- D-pad navigates focus or the selected content; in Bus/FX banks it also crosses page boundaries. L2/R2 adjust Mixer gain when Mixer is active; otherwise they move selected content horizontally.
- Options+Cross saves; Options+Circle loads.
- Options+Square selects all in Playlist/Piano Roll.
- L2+Cross deletes; R2+Cross duplicates.
- L2+Up / R2+Up shrink or extend selected clips/notes.
- Square toggles Mixer mute; Triangle toggles Mixer solo. Outside Mixer, Square undo and Triangle redo. L2+Square toggles the first Mixer send while Mixer is active.

## Project persistence

The current NXA v5 binary project stores up to 32 Playlist clips, 256 Piano Roll notes, 8×16 Channel Rack steps, BPM/metronome, Master gain, 128 legacy mixer strips, 32 buses, 16 FX returns, typed output destinations and four typed send slots per graph node. The 16-byte NXAP header includes version, payload size and CRC32. New saves use v5; v1–v4 migrations are covered by fixtures. v4 projects migrate with buses and FX returns at unity/center, unmuted/unsoloed, routed to Master with empty sends. Serialization is explicit little-endian and decoding validates into a temporary candidate. Save writes a sibling temporary file then renames it into place. The app loads the main project on startup, falls back to autosave if needed, and writes a recovery snapshot every 60 seconds; Ctrl+Shift+O restores it.

Known persistence limits: no Save As, media references, insert/plugin/automation state, persistent undo history or fsync durability guarantee.

## History and realtime constraints

A fixed-capacity 32-snapshot in-memory history covers Playlist, Piano Roll, Channel Rack steps, legacy Mixer state, typed Bus/FX graph controls and routing, Mixer bank/page selection, BPM and metronome state. Undo history is session-only. The editor models use fixed-capacity storage; audio callback allocation behavior is not applicable yet because no audio callback is connected to this UI.

## Platform and package

The PS4 package is built with the pinned OpenOrbis toolchain and SDL2 port. OELF is an intermediate artifact; `create-fself` generates the final `eboot.bin`. The final eboot is checked for FSELF magic before packaging. The current UI build is a software-rendered SDL surface at a fixed 1920×1080 logical size; adaptive resolution/scaling has not been implemented.

## Explicitly not implemented

- AudioOut backend integrated with the DAW engine; audible playback, recording, metering or latency handling. Host-side insert DSP exists separately, but the UI does not configure or invoke it.
- Audio clip decoding/playback, WAV import/export, MIDI file import/export or project media management.
- Mixer signal processing from the UI, actual audio routing/summing, instruments or plugin loading. The separate host AudioEngine has two insert slots per track (low-pass, compressor, saturation and delay), but these effects are not exposed in the PS4 UI or connected to AudioOut. The Mixer does expose editable Bus and FX Return project state, but it is not connected to realtime audio.
- Piano Roll quantize, scale highlighting and an active snap-grid selector.
- Playlist zoom/scroll.
- Advanced mixer gestures (numeric entry and meters), Browser file operations, plugin windows, floating/dockable panels and full window management.
- Physical PS4 launch validation, actual DS4 mapping verification, and end-to-end keyboard/mouse/controller acceptance tests.

A successful cross-build proves that the package was produced and its executable format checks passed. It does not prove that the app launches or that controls work on physical hardware.


## Clipboard (fixed-capacity prototype)

Playlist and Piano Roll models now expose fixed-capacity copy/paste operations. Copy compacts the current selection into bounded arrays; paste preserves relative time/track or time/pitch offsets, assigns fresh IDs, selects the pasted group, validates all source records, and rejects insufficient destination capacity without partial insertion. In the native UI prototype, Ctrl+C/Ctrl+V operate in the active Playlist or Piano Roll. DualShock 4 uses Options+Triangle to copy and L2+Triangle to paste. Clipboard contents are session-only and are not written into the NXA project file. Physical controller behavior remains unverified.


## Context menus

Playlist and Piano Roll right-click open an in-app contextual menu with Copy, Paste, Duplicate and Delete. The menu can be dismissed with Escape or by clicking outside it. Copy/Paste use the same fixed-capacity session clipboard as Ctrl+C/Ctrl+V. Menu actions operate on the current selection; right-clicking an unselected clip/note makes it the current target. This menu is implemented in the UI source but still requires physical PS4 mouse testing.


## Playlist slicing

The Playlist model supports transactional slicing of all selected clips that cross a chosen bar. Each crossing clip becomes left and right segments with preserved track/type and a fresh ID for the right segment. Existing selection is retained across the split. The operation first counts required free slots; if capacity is insufficient, no clip is modified. In the UI prototype, choose the `SLICE` toolbar tool (or press `C`) and click inside the selected clip at the desired cut bar; the context menu also offers an immediate `SLICE` command at the bar under the pointer. Audio remains offline, so this edits arrangement metadata only and does not split media files.


## Playlist mute

Playlist clips carry a mute flag in the editor model. `M` selects the visible Mute tool; clicking a clip toggles that clip. The context menu's Mute action toggles the selected group: if every selected clip is already muted, it unmutes the group, otherwise it mutes the group. Muted clips are labeled `MUTED` as well as rendered with a subdued fill, so the state is not conveyed by color alone. This is currently arrangement metadata only; it does not silence playback because the audio engine is not connected. DualShock 4 currently uses `L2 + Square` for the group action (the physical mapping remains unverified). NXA v5 persists this flag; v1 projects load with mute disabled.


## Mixer controls (current native UI prototype)

- INSERTS bank: 11 visible legacy insert channels plus Master, backed by the 128-channel MixerModel.
- BUS bank: all 32 typed buses across three pages (11 visible slots per page).
- FX RETURNS bank: all 16 typed FX returns across two pages.
- Bus/FX strips expose gain, pan, mute, solo, typed output destination and four selectable send slots. The Master strip is a reference/output destination, not a graph node.
- Mouse: click bank tabs/page arrows; drag gain, pan and the selected send level; click M/S; click OUT to cycle valid typed destinations; click the send row to enable/disable the selected slot; Shift-click the send row to cycle its destination; click S1–S4 to select a slot; drag its level bar to set 0–100%.
- Keyboard: Up/Down moves focus; Left/Right adjusts gain; Shift+Left/Right adjusts pan; R cycles typed output; G toggles the selected send; `[` / `]` selects send slot 1–4; `,` / `.` decreases/increases send level; H cycles the selected send destination.
- DualShock 4: D-pad moves focus across bank pages; L2/R2 adjust gain; Left/Right adjusts pan; Cross cycles output; L2+Square toggles the selected send; L2+Left/Right selects send slot; R2+Left/Right adjusts send level; R2+Square cycles the selected send destination; Square toggles mute; Triangle toggles solo. Options+L1/R1 changes bank. Physical controller mapping remains unverified.
- All Bus/FX controls operate on the same MixerGraphModel used by NXA v5 serialization and participate in the bounded in-memory undo snapshot. Four sends are independently stored and editable; graph validation rejects invalid destinations, self-routes and feedback cycles.
- These controls edit project state only. The current prototype remains AUDIO OFFLINE; typed routing does not yet affect audible output or meters.
