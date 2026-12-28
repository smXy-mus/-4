Native UI prototype — implementation notes

Direction
A native SDL2 workspace, visually inspired by the established pattern-based DAW workflow but using original NEXUS styling and implementation. Audio is intentionally disconnected until the UI launch path is validated.

Panels in the first pass
- Persistent transport: Play/Stop UI state, Record placeholder, BPM +/- controls, pattern selector, snap and metronome toggle.
- Playlist: bar ruler, six track lanes and colored pattern/audio clip placeholders.
- Channel Rack: eight channel rows, each with its own independent 16-step pattern state; clicking a cell toggles only that channel/step.
- Piano Roll: twelve pitch lanes × sixteen time cells with independent note toggles per pitch and step, plus a basic velocity-presence visualization.
- Mixer: twelve visible strips including Master, with insert-slot placeholders.
- Browser: project/media categories and a content pane.

Input
Mouse clicks and drag, Space, F1-F5, arrows and Enter. Playlist clips are selected by clicking; clicking empty timeline space creates a pattern clip, and dragging a selected clip moves it across bars and tracks. Ctrl+N creates a clip, Ctrl+D duplicates the selected clip, Delete/Backspace removes it, arrow keys move the selected clip, and Shift+Left/Right resizes it by one bar. Escape cancels an active drag/resize and does not exit the application. SDL joystick polling uses the OpenOrbis SDL2 sample's DualShock 4 button indices: L1/R1 workspace switching, Cross activation, Circle stop, Options play toggle, L2/R2 step movement and D-pad focus/step navigation. Physical-console mapping still needs verification. Validate button indices and screen coordinate mapping on the actual DualShock 4.

Platform/build
Use the OpenOrbis SDL2 port and its upstream link dependencies, including `-lSceAudioOut` required by the SDL2 archive. Runtime modules are taken from the toolchain's `samples/piglet` tree (`libc.prx`, `libSceFios2.prx`, `right.sprx`). create-fself writes the final eboot.bin; the OELF is an intermediate artifact only. Do not copy OELF over eboot.bin.

Playlist model
The Playlist uses a fixed-capacity, allocation-free 32-clip model. It supports clip creation, hit selection, movement, resizing at model level, duplication and deletion. Mouse click creates/selects; keyboard shortcuts operate on the selected clip. DualShock 4 Cross creates/duplicates, D-pad moves the selected clip, and L2/R2 move it horizontally while Playlist is active.\n\nKnown limitations
The transport is UI state only. No audio thread, AudioOut calls, project serializer, audio playback, project persistence and undo/redo, automation or plugin system are active. This prototype must pass CI cross-build and then physical PS4 launch verification before audio work resumes.


Recent interaction increment
- Playlist right-edge drag now resizes the selected clip by snapped bar deltas using the fixed-capacity model's resize operation.
- Shift+Left / Shift+Right resize the selected clip by one bar; plain arrows continue to move it.
- Escape first cancels an active move/resize gesture and only exits when no gesture is active.
- Still pending: Ctrl+wheel zoom, marquee selection, slice/mute tools, right-click context menus, and true undo/redo. Do not treat these as implemented.

- Workspace keys now follow the FL-style layout: F5 Playlist, F6 Channel Rack, F7 Piano Roll, F8 Browser, F9 Mixer. Ctrl+B duplicates the selected Playlist clip as an alternate duplicate shortcut.
- Channel Rack: left-click a step to set its state, then drag horizontally across the same channel row to paint the same on/off state across multiple steps. Releasing the mouse ends the paint gesture.
