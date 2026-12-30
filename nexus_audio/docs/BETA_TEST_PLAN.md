# NEXUS AUDIO beta acceptance plan

This checklist separates host/CI evidence from acceptance that still requires a real PS4 Slim (CUH-2208B, firmware 14.05 / GoldHEN). A successful cross-build is not a hardware pass.

## Build and launch
- [ ] Clean host configure/build and all CTest cases pass on the release commit.
- [ ] OpenOrbis PS4 build completes from a clean checkout.
- [ ] FSELF and PKG are produced, verified and installed.
- [ ] App launches repeatedly without crash or black screen.
- [ ] UI remains responsive for a 60-minute session.

## Interface, windows and input
- [ ] Verify the visible software cursor at launch and across all five workspaces.
- [ ] Verify Playlist, Channel Rack, Piano Roll and Mixer are visible as independent windows; open Browser through F8/tab.
- [ ] Move, resize, close and reopen each window; verify z-order, focus and saved geometry after restart.
- [ ] Verify that scaled mouse clicks, slider drags, wheel scrolling and context menus target the correct window after resizing and moving it.
- [ ] Verify window close controls do not start title dragging; verify tabs and F5–F9 reopen hidden windows.
- [ ] Verify transport, Playlist tools, Browser navigation, Piano Roll editing, Mixer inserts and synth editor with mouse and keyboard.
- [ ] Verify DualShock 4 navigation and button mapping on console.
- [ ] Confirm usable layout at the console's actual display resolution and safe-area settings.

## Project and media
- [ ] Save, exit, relaunch and load a project containing clips, notes, steps, mixer routing, insert effects and all 18 synth controls.
- [ ] Verify NXA v9 save/load and source compatibility for v1–v8 fixtures.
- [ ] Verify 60-second autosave and manual recovery with Ctrl+Shift+O.
- [ ] Browse USB storage and import an authorized WAV into the project library.
- [ ] Add a WAV to Playlist; verify waveform, clip move, non-destructive left-edge trim, right-edge arrangement resize, duplicate/paste and project reload.
- [ ] Verify missing, malformed and oversized WAV assets fail safely and do not block the audio thread.

## Synths and processing
- [ ] Open the oscillator lab on each Playlist track and edit all 18 controls while a pattern plays.
- [ ] Verify OSC A/B waveform selection (sine, saw, pulse, triangle, wavetable), blend, detune, unison, pulse width, sub, FM, noise, LFO and filter envelope have audible effects.
- [ ] Browse all 20 factory synth presets with mouse, keyboard and DualShock 4; verify NXA v9 retains edited values.
- [ ] Verify all five synth engines produce distinct output; listen for aliasing and modulation artifacts at high notes.
- [ ] Load both insert slots, browse all 52 modules and 32 processing presets, edit parameters/wet-dry and verify bypass/replace.
- [ ] Test EQ, Vocal Presence, De-Esser, compressor, limiter, saturation, chorus, reverb and delay under realistic playback load.

## Audio
- [ ] Confirm AudioOut opens and closes repeatedly.
- [ ] Confirm audible output, correct channel routing and stable 48 kHz playback.
- [ ] Verify pattern notes and imported WAV clips play in time through track inserts and mixer routing.
- [ ] Verify WAV clips are currently downmixed to mono; stereo Playlist input and time-stretch are not implemented.
- [ ] Run a 30-minute playback test and record dropouts, underruns, CPU behavior and memory use.
- [ ] Confirm no render-thread file I/O, heap allocation or blocking regression.

## Known limits before beta
- Physical PS4 install/launch, actual AudioOut output, window behavior, DS4 mapping and long-run stability have not yet been verified.
- Recording, automation lanes, user-patchable modulation matrix and user synth-preset save/recall are not implemented.
- Several advanced effects still share simplified DSP families; convolution IR loading, analytic frequency shifting, FFT spectral freeze, oversampling and sidechain processing remain open.
- Playlist clips are mono in the current track engine; stereo source routing, streaming decode and time-stretch remain open.
- Save As, rotating autosave generations, recovery-choice dialog and persistent undo history remain open.

## Beta decision

Do not label a build a public beta until clean build, install/launch, multi-window input, project persistence and audible-output gates above have evidence. Keep unresolved items visible in release notes.
