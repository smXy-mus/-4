# Native UI prototype — implementation notes

## Direction
A native SDL2 workspace with an original NEXUS visual language and a FL Studio-inspired pattern workflow. Audio remains disconnected until the UI launch path is validated on the physical console.

## Panels
- Persistent transport: UI-only Play/Stop state, Record placeholder, BPM controls, pattern selector, snap and metronome toggle.
- Playlist: 16-bar visible ruler, six lanes, 32-clip model, Ctrl-drag rectangle multi-selection, Ctrl+Shift additive marquee, Shift-click toggle, Ctrl+A select all, group move/resize/duplicate/delete. Pattern/audio clip blocks remain placeholders without media playback.
- Channel Rack: eight independent 16-step rows; click toggles a step and left-drag paints the same on/off state across a row.
- Piano Roll: 12 visible pitch rows × 16 time steps, fixed-capacity note model with 256 notes, note drawing, selection, body drag, edge resize, right-click deletion, keyboard movement/transposition and a velocity lane.
- Mixer: twelve visible strips including Master; insert slots are placeholders.
- Browser: project/media categories and placeholder content pane.

## Shared input behavior
- Playlist selection is stored in the editor model. Mouse marquee and keyboard group commands operate on the same selected clip set; movement and resizing clamp the group as a unit so relative spacing is preserved.
- Mouse is the primary precision editor: click, drag, edge resize and context-sensitive right-click actions.
- Keyboard uses the same model operations: Space Play/Stop; Ctrl+Z undo; Ctrl+Shift+Z or Ctrl+Y redo; F5 Playlist, F6 Channel Rack, F7 Piano Roll, F8 Browser, F9 Mixer; arrows move selection; Shift+Left/Right resize; Delete/Backspace delete; Ctrl+D duplicates; Escape cancels the current gesture.
- DualShock 4 remains supported: L1/R1 switch workspaces; Cross activates the focused step/note; Options+Square selects all clips/notes in the active editor; L2+Cross deletes selection; R2+Cross duplicates selection; L2+Up and R2+Up shrink/extend selected clips or notes; Square undo; Triangle redo; Circle stops; Options toggles Play; D-pad navigates focus/steps; L2/R2 move selected content horizontally when a selection exists.
- Physical controller indices and screen-coordinate behavior still require verification on the target PS4.

## Piano Roll editing
- Left-click empty grid: create a two-step note at the selected pitch and time.
- Left-drag note body: move in time and pitch. Shift-click adds/removes notes from the current selection; Ctrl-drag draws a selection marquee (Ctrl+Shift-drag adds to the selection).
- Drag near the right edge: resize by snapped step increments.
- Right-click note: delete.
- Delete/Backspace: delete selected notes; Ctrl+A selects all notes; Ctrl+D duplicates the selected group.
- Left/Right: move selected note by one step; Shift+Left/Right: shorten/lengthen by one step.
- Up/Down: transpose by one semitone; Ctrl+Up/Down: transpose by an octave.
- Click/drag the velocity lane: select the first note beginning at that step and set its velocity.
- Mouse wheel: scroll pitch range; Ctrl+wheel: horizontal time zoom; Shift+wheel: horizontal timeline scroll. PageUp/PageDown scroll by one visible 16-step page. Selected-note movement, resizing, transposition, velocity updates, duplication and deletion operate on the whole group.
- Enter or DS4 Cross toggles a note at the focused step and visible pitch row.

## Models and realtime constraints
Playlist and Piano Roll models use fixed-capacity arrays and do not allocate during edits. Piano Roll stores up to 256 notes with start, duration, MIDI pitch, velocity and stable in-model ID. A fixed-capacity 32-snapshot history stores Playlist clips, Piano Roll notes/selections, Channel Rack steps, BPM and metronome state; new edits after undo discard the redo branch. History is still session-only and is not serialized into the NXA project format.

## Platform/build
Use the OpenOrbis SDL2 port and its upstream link dependencies, including `-lSceAudioOut` required by the SDL2 archive. Runtime modules are taken from the toolchain's `samples/piglet` tree (`libc.prx`, `libSceFios2.prx`, `right.sprx`). `create-fself` writes the final `eboot.bin`; OELF is an intermediate artifact only and must never overwrite eboot.bin.

## Known limitations
- No AudioOut backend, audio thread, recording, clip playback or audible transport.
- No project serializer, save/recovery, persistent history or import/export. Undo/redo is bounded to 32 in-memory snapshots and is lost when the app exits.
- Piano Roll multi-select, marquee, group move/resize/transpose, and group duplicate/delete are now present. Copy/paste, quantize, scale highlighting and an active snap-grid selector remain pending.
- Playlist still lacks marquee selection, slice/mute tools, zoom/scroll and real context menus.
- Mixer gestures, Browser file operations, plugin windows and dock/floating window management remain unimplemented.
- No physical PS4 launch or DualShock 4 verification has been completed.

Do not describe a prototype placeholder or a model-level capability as a complete DAW feature.
