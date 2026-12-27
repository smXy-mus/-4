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
