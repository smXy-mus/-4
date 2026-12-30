# NEXUS AUDIO beta acceptance plan

This checklist separates implemented source features from evidence that must be collected on a real PS4 Slim (CUH-2208B, firmware 14.05 / GoldHEN). A successful cross-build is not a hardware pass.

## Build and launch
- [ ] Clean host configure/build and all CTest cases pass.
- [ ] OpenOrbis PS4 build completes from a clean checkout.
- [ ] FSELF and PKG are produced and the PKG installs.
- [ ] App launches repeatedly without a crash or black screen.
- [ ] UI remains responsive for a 60-minute session.

## Interface and input
- [ ] Verify the visible software cursor at launch and across every workspace.
- [ ] Verify every transport action with mouse and keyboard: Play, Stop, tempo, metronome, Save, Undo, Redo and Browser.
- [ ] Verify workspace tabs, Playlist tools, Browser navigation, Piano Roll note editing and Mixer controls.
- [ ] Verify workspace title dragging, bottom-right resizing, transformed editing hit targets, context menus, wheel behavior and keyboard shortcuts.
- [ ] Move and resize the workspace to non-default coordinates, including a position above the original canvas top; verify mouse edits still target the correct controls and toolbar drags do not move workspace content.
- [ ] Click outside a moved workspace on all four sides; verify no Playlist/Piano Roll/Browser edits occur through stale coordinates. Click inside its content and verify the window receives focus without accidentally starting a move.
- [ ] Restart after a layout change and verify geometry restores; interrupt or truncate a test layout file and verify the app rejects it without losing the last valid saved layout.
- [ ] Verify DualShock 4 navigation and button mapping on the console.
- [ ] Check that no control appears active while its operation is unavailable.
- [ ] Confirm usable layout at the console's actual display resolution and safe-area settings.

## Project and media
- [ ] Save, exit, relaunch and load a project containing Playlist clips, notes, steps and mixer routing.
- [ ] Verify the 60-second autosave file is written and remains loadable after an interrupted session.
- [ ] Verify startup recovery when the primary project file is absent, and manual recovery with Ctrl+Shift+O.
- [ ] Verify and document that startup currently prefers the primary project over autosave; recovery is not offered as a conflict dialog.
- [ ] Browse a USB drive and import an authorized WAV into the project library.
- [ ] Preview WAV files repeatedly; verify stop, replacement preview and return to pattern playback.
- [ ] Confirm file errors are visible and do not crash the app.

## Audio
- [ ] Confirm AudioOut opens and closes repeatedly.
- [ ] Confirm audible output, correct channel routing and stable 48 kHz playback.
- [ ] Run a 30-minute playback test and record dropouts, underruns and CPU behavior.
- [ ] Verify transport stop/restart and preview-to-pattern handoff.
- [ ] Confirm no render-thread file I/O, allocation or blocking regression.

## Beta blockers still known in source
- Real audio clips are not yet playable in Playlist; Browser import currently copies WAVs to the library and preview auditions them.
- Recording is not implemented.
- The active workspace supports move/resize and saved geometry; simultaneous floating/docked multi-window composition and close controls are not implemented.
- Physical PS4 AudioOut, DS4 mapping and long-run stability have not yet been verified.
- Full plugin hosting, automation and audio export are not beta-complete.

## Beta decision
Do not label a build a public beta until the clean build, install/launch, input, project persistence and audible-output gates above have evidence. Keep unresolved items visible in release notes.


## Synth editing and factory presets
- [ ] Open each Playlist track's synth editor; drag Attack, Decay, Sustain, Release, Filter Cutoff and Resonance controls while a pattern is playing.
- [ ] Browse all 20 factory synth presets with mouse, keyboard arrows and DualShock 4; verify the instrument and parameter values update together.
- [ ] Save/reload NXA v7 and verify each track's instrument and six synth controls persist.

## Processing presets and vocal EQ
- [ ] Open both insert slots on a Playlist track; browse all 52 effects and verify Parametric 3-Band EQ and Vocal Presence EQ are available.
- [ ] Browse all 32 factory processing presets; verify each preset selects the matching effect and all parameter values remain within their declared ranges.
- [ ] Try vocal EQ, De-Esser, compressor, limiter, tube/tape saturation, chorus, plate reverb and delay presets on a test sample.
- [ ] Verify live parameter edits, wet/dry, replace and bypass survive NXA v7 save/reload.

## Playlist WAV clips
- [ ] Import a WAV from Browser with ADD TO PLAYLIST; verify it creates an audio clip on the selected track at the current bar.
- [ ] Verify the real waveform is visible, clip move works, left-edge source trim is non-destructive, right-edge resize changes arrangement duration, and NXA v8 save/reload restores the clip and trim.
- [ ] Start AudioOut and verify decoded WAV clips play in time through the selected Playlist track's insert effects and mixer routing; duplicate/paste an audio clip and verify both instances share the same sample asset.
- [ ] Verify missing/oversized WAV assets fail safely without blocking the audio thread; verify several clips do not exceed the bounded sample memory budget.

## Built-in instruments and effects
- [ ] In Playlist, cycle each of the five track synths and verify all five sound distinct during pattern playback; save/reload NXA and verify instrument choices persist.
- [ ] In Mixer INSERTS, load effects into FX 1 and FX 2, verify all 50 picker entries can be selected, drag parameter and wet/dry sliders, bypass/re-enable, and save/reload NXA v6.
- [ ] Verify two effect slots process the actual track signal in sequence and do not cause audible dropouts or excessive CPU load on the PS4.
