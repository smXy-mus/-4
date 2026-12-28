# UX specification — FL-inspired workflow

## Design principle

Use the pattern-based workflow and familiar panel roles of FL Studio as the interaction reference. Build an original NEXUS visual language: dark neutral surfaces, restrained accent colors, clear selection states, readable labels, scalable density and original icons.

Do not reproduce FL Studio logos, artwork, proprietary assets, exact skins or source code.

## Main workspace

### 1. Top transport and command bar

Persistent top strip:
- Project menu: New, Open, Save, Save As, Export.
- Undo / Redo.
- Tempo and time signature.
- Play, Stop, Record.
- Pattern selector and pattern length.
- Snap/grid selector.
- Metronome and loop toggle.
- Audio status indicator (device, sample rate, buffer, xruns).

Transport controls must remain reachable regardless of active editor window.

### 2. Channel Rack

A dockable panel for generators and patterns:
- Channel list with name, color, mute/solo and instrument slot.
- Step grid with configurable steps per pattern.
- Pattern selection and duplication.
- Per-channel quick controls.
- Drag/drop ordering and context menu.
- Clear distinction between pattern data and Playlist placement.

### 3. Playlist / Arrangement

The primary timeline:
- Horizontal time ruler with bars/beats.
- Track lanes and clip blocks.
- Audio clips, pattern clips and automation clips use distinct visual treatments.
- Zoom, horizontal/vertical scroll, snap and selection tools.
- Clip move, duplicate, resize, split and mute.
- Track grouping and color labels.
- Arrangement markers and loop region.

### 4. Piano Roll

A dedicated MIDI editor:
- Piano keyboard on the left; time grid to the right.
- Note draw, select, move, resize and delete.
- Velocity lane; later: pan, modulation and expression lanes.
- Quantize, snap, scale highlighting and note-length tools.
- Pattern-local editing with clear indication of the active pattern.
- Keyboard shortcuts must not trigger transport while text fields are being edited.

### 5. Mixer

A dockable mixer:
- 128 logical insert slots as the project target.
- 32 bus targets and 16 FX channels as planned architecture.
- Master strip always visible in the default mixer layout.
- Per-strip gain, pan, mute, solo, meter, insert chain and routing.
- Sends are explicit routes; avoid hidden routing.
- CPU meter and overload indicator.
- First prototype may render a smaller visible subset while preserving stable track IDs.

Current prototype status:
- Legacy INSERTS bank: 11 visible strips plus Master, backed by the 128-channel MixerModel.
- BUS bank: all 32 typed buses across three pages; FX RETURNS bank: all 16 typed returns across two pages.
- Bus/FX strips expose gain, pan, mute, solo, typed output destination and the first send slot. The Master strip is a reference/output destination.
- Mouse: select INSERTS/BUS/FX RETURNS, page with < and >, drag gain/pan, toggle M/S, click OUT to cycle valid typed destinations, click ADD SEND/SEND to toggle send slot 1.
- Keyboard: Up/Down navigates the active bank (including paging); Left/Right adjusts gain; Shift+Left/Right adjusts pan; R cycles output and G toggles send slot 1.
- DualShock 4: D-pad navigates strips/pages; L2/R2 adjust gain; Left/Right adjust pan; Cross cycles output; L2+Square toggles send slot 1; Square toggles mute; Triangle toggles solo; Options+L1/R1 changes bank. Physical controller mapping remains unverified.
- MixerGraphModel validates typed destinations and rejects self-routes and feedback cycles. NXA v5 persists graph routing and bus/return controls; v1–v4 migrations are covered by fixtures.
- All controls edit project state only. The audio backend is not connected, so routing and sends do not yet affect audible output; meters, realtime bus summing and actual FX-return processing remain pending.

### 6. Browser

A dockable asset browser:
- Project, audio files, samples, presets, plugins and recent files.
- Search, folder tree, preview and drag-to-Playlist/Channel Rack.
- File decoding and waveform generation occur off the audio thread.
- Missing media must be reported and relinkable; never silently replace user media.

## Window management

- Playlist is the default central workspace.
- Channel Rack, Piano Roll, Mixer and Browser can be docked or floated.
- Windows remember size, position, visibility and z-order in workspace preferences.
- Provide safe defaults for TV viewing distance and 1080p output.
- Avoid excessive tiny controls; support scaling and a compact/comfortable density setting.
- Prevent floating windows from being positioned fully off-screen.

## Keyboard and mouse

The desktop workflow should support common DAW conventions:
- Space: Play/Stop.
- Ctrl+Z / Ctrl+Shift+Z: Undo/Redo.
- Ctrl+S: Save.
- Ctrl+N: New project.
- Delete: Delete selected clips/notes after selection context is resolved.
- Escape: close transient menus or cancel the current tool.
- Mouse wheel: vertical scroll; Ctrl+wheel may zoom where appropriate.
- Shortcuts are context-aware and discoverable in menus.

The exact shortcut table must be finalized in a machine-readable input map before implementation.

## DualShock 4

Controller is a navigation/transport surface, not a forced replacement for mouse precision:
- D-pad: navigate focus and step-grid cells.
- Left stick: navigate/scroll current editor.
- Right stick: timeline or piano-roll horizontal/vertical navigation when editor focus is active.
- Cross: activate/select.
- Circle: back/cancel.
- Square: context action / delete only when explicitly selected and confirmed by context.
- Triangle: toggle primary workspace panel or open contextual tools.
- L1/R1: switch tabs, patterns or mixer bank.
- L2/R2: fine parameter adjustment; modifier behavior is context-aware.
- Options: application menu.
- Touchpad click: optional pointer mode if the hardware/input layer supports it.

Every controller action must have a visible focus indicator. Destructive operations require undo and must not be bound to an ambiguous single press.

## Accessibility and safety of editing

- Never rely on color alone to communicate mute, solo, clipping or selection.
- Provide readable contrast and adjustable UI scale.
- Show a clear unsaved-changes state.
- Autosave must not block audio.
- Undo should cover destructive edits and plugin parameter changes.


## FL-style input map (NEXUS implementation contract)

The goal is workflow compatibility, not copying FL Studio assets or code. Mouse-first editing must remain available in every editor; keyboard shortcuts and DualShock 4 must operate on the same commands and selection model.

### Global keyboard
- Space: Play/Stop.
- Ctrl+Z: Undo; Ctrl+Shift+Z or Ctrl+Y: Redo.
- Ctrl+S: Save; Ctrl+Shift+S: Save As.
- Ctrl+N: New project; Ctrl+O: Open project.
- Ctrl+A: Select all in the active editor.
- Ctrl+C / Ctrl+V: Copy / Paste selection.
- Ctrl+D: Duplicate selection.
- Delete / Backspace: Delete selection.
- Escape: cancel drag/tool or close the topmost transient menu; do not quit the application.
- F5: Playlist; F6: Channel Rack; F7: Piano Roll; F9: Mixer; F8: Plugin/Browser panel.
- Mouse wheel: scroll; Ctrl+wheel: horizontal zoom in timeline editors; Shift+wheel: horizontal scroll where supported.

### Playlist mouse and keyboard
- Left click: select clip; click empty lane: place the active pattern clip.
- Left drag clip body: move; Shift-drag: duplicate while moving.
- Drag left/right clip edge: resize; use snap setting.
- Ctrl+left drag on empty space: selection marquee.
- Right click: context menu (cut/copy/paste/duplicate/delete, clip type and properties).
- Middle drag or Space+left drag: pan timeline.
- Wheel: vertical scroll; Ctrl+wheel: zoom around pointer; Shift+wheel: horizontal scroll.
- C: slice tool; P: draw tool; E: select tool; M: mute tool. Tool selection is visible.
- Ctrl+B: duplicate selection; Ctrl+L: route selected pattern/clip to the focused track only when routing is supported.

### Piano Roll
- Left click empty grid: draw note; left drag note body: move.
- Drag note edge: resize; right click note: delete.
- Ctrl+left drag: marquee selection; Shift-click: add/remove from selection.
- Ctrl+Up/Down: transpose selection by octave; Up/Down: transpose by semitone.
- Alt+Q: quantize selection; Ctrl+A/C/V: select/copy/paste.
- Mouse wheel: vertical pitch scroll; Ctrl+wheel: horizontal zoom; Shift+wheel: horizontal scroll.
- Velocity lane uses the same selection and drag model as notes.

### Channel Rack and Mixer
- Channel Rack: click step to toggle; drag across steps paints the current on/off state; right click opens channel/step context menu.
- Mixer: click fader/knob and drag; Shift-drag fine adjustment; double-click numeric value to enter exact value; right click opens parameter menu. In Bus/FX banks, select send slot with `[` / `]`, toggle it with `G`, cycle its destination with `H`, and adjust its level with `,` / `.`. Mouse selects S1–S4, drags the send-level bar and Shift-clicks the send row to cycle destination.
- Browser: double-click to open; drag supported assets into compatible destinations; right click opens file actions.

### DualShock 4 mapping
- D-pad / left stick: move focus; left stick also scrolls the active panel.
- Right stick: timeline or Piano Roll navigation/zoom when that editor is active.
- Cross: activate or begin the focused edit.
- Circle: cancel/back.
- Square: Undo the last editor snapshot.
- Triangle: Redo the next editor snapshot.
- L1/R1: switch workspace tabs or pattern/mixer bank according to focus.
- L2/R2: fine adjustment or timeline step movement according to the active editor.
- Mixer Bus/FX sends: L2+Left/Right selects send slot 1–4; R2+Left/Right adjusts the selected send level; R2+Square cycles the selected send destination. L2+Square toggles the selected send slot.
- Options + Cross: save the current project; Options + Circle: load the fixed project slot. Options alone toggles the UI Play state in the current prototype. Touchpad pointer mode remains a future input-layer feature.
- Every action must display a focus/selection indicator. Controller input must not remove keyboard/mouse functionality.

### Implementation order and acceptance
1. Shared command/selection model so mouse, keyboard and controller call the same edit operations.
2. Playlist selection, marquee, move, duplicate, resize, slice, mute, snap and zoom.
3. Piano Roll note selection, move, resize, quantize and velocity editing.
4. Context menus, Browser drag/drop, Mixer parameter and basic routing gestures.
5. Undo/redo and project persistence must cover all destructive edits.
6. Host tests for command behavior and CI cross-build; physical DualShock 4 and keyboard/mouse checks on PS4 remain separate required validation gates.

Current implementation status: Playlist clip move, right-edge resize, transactional slicing and grouped mute, Channel Rack drag-paint, and Piano Roll note draw/select/move/resize/delete/transpose/velocity editing, multi-selection, marquee selection, group editing, basic pitch/time scrolling and horizontal zoom are implemented in the prototype. Playlist zoom/scroll, Piano Roll quantize, scale highlighting and active snap-grid behavior, mixer gestures, Browser drag/drop, DS4 stick navigation and physical input verification remain pending. Playlist and Piano Roll context menus are implemented in the prototype. NXA v5 persists legacy mixer routing, typed Track/Bus/FX Return graph routing and bus/return channel controls, with v1–v4 migration fixtures and v1 clip-mute compatibility. Session-only undo/redo now uses a bounded 32-snapshot history; the history is not saved with the project. The prototype is not yet a complete DAW. Do not describe pending items as implemented until code and tests demonstrate them.


### Clipboard behavior
- Ctrl+C copies the active Playlist clip selection or Piano Roll note selection.
- Ctrl+V pastes the copied group after the current primary selection while preserving relative spacing and track/pitch intervals; with no anchor, it pastes from the editor origin.
- DualShock 4: Options+Triangle copies; L2+Triangle pastes.
- Clipboard is bounded, session-only, and rejects malformed records or insufficient capacity without partial insertion.
