# NEXUS AUDIO

Native PS4 DAW project on branch `nexus-audio`, built with C++17, OpenOrbis and SDL2. The interface is being restyled toward a classic FL-style desktop workstation: warm charcoal surfaces, orange selection accents, a large Playlist, compact Channel Rack, Piano Roll and vertical Mixer. It does not bundle FL Studio branding or proprietary assets.

## Current native application

- **Independent workspaces:** Playlist, Channel Rack, Piano Roll, Mixer and Browser are separate resizable/movable windows with z-order. Playlist, Rack, Piano and Mixer are visible by default; Browser opens on demand. Drag a title bar to move, bottom-right grip to resize, X to hide, and F5–F9 or the top tabs to reopen/focus. Geometry persists in `/data/nexus_audio/ui-layout.bin`.
- **Mouse:** software cursor is always rendered above the interface. Window hit-testing follows z-order; click, drag, resize, slider editing, hover feedback and wheel input use each window's scaled coordinates.
- **Playlist:** 32 fixed-capacity clips across six tracks. Pattern clips schedule Piano Roll notes. Browser WAV import places decoded audio clips on the focused track at the current bar; waveforms are displayed, left-edge trim is non-destructive, and right-edge drag changes arrangement duration.
- **Channel Rack:** eight independent 16-step rows.
- **Piano Roll:** fixed-capacity 256-note model, draw/move/resize/delete, velocity, transpose, group selection and scrolling.
- **Mixer:** 128 legacy tracks, 32 buses and 16 FX returns; gain, pan, mute, solo, typed routing and four sends per graph node. Six Playlist tracks expose two built-in insert slots each, a 52-module picker, four-parameter/wet-dry editor and 44 factory processing presets.
- **Synths:** five built-in engines, 32 factory presets (including hardstyle/rawstyle, hard techno and trance-oriented patches) and an 18-control oscillator lab per Playlist track. The Synth Lab has per-track SAVE/LOAD user-preset buttons; files are stored under `/data/nexus_audio/presets/track_NN.nxp`. Controls include ADSR, filter cutoff/resonance, OSC A/B shapes, blend, detune, unison, pulse width, sub level, FM amount, noise and LFO rate/depth. Saw and pulse use PolyBLEP edge correction; FM and modulation run in the fixed-voice audio renderer.
- **Project format:** NXA v9 stores Playlist/Piano/Rack/mixer state, synth selection and oscillator settings, insert effect state and non-destructive clip source offsets. Versions 1–8 migrate with defaults for newer fields.
- **Autosave:** writes `/data/nexus_audio/autosave.nxa` every 60 seconds and attempts recovery when the primary project is missing; Ctrl+Shift+O manually loads autosave. There is no recovery-choice dialog or rotating generations yet.
- **Undo/redo:** 32 session snapshots. Ctrl+S saves and Ctrl+O loads `/data/nexus_audio/current.nxa`.

## Browser and sample library

- Project library: `/data/nexus_audio/samples`.
- USB mount points: `/mnt/usb0` and `/mnt/usb1`; fallback: `/data`.
- Lists folders and WAV files; supports folder navigation, selection, mouse wheel, keyboard and DS4 navigation.
- WAV detail panel reads sample rate, channel count, bit depth, duration and file size using a bounded RIFF parser.
- Double-click a WAV or press Play Preview to audition it through PS4 AudioOut. Add to Project Library copies the WAV into the project sample library.
- WAV preview and Playlist clip decoding happen on the UI/control side. The audio worker receives bounded predecoded sample data through a fixed queue; no file I/O or decode work occurs in the render loop.

## Audio path and known limits

When transport is running, the AudioOut worker schedules Playlist pattern notes and imported WAV clips, renders the fixed 64-voice five-engine synth, applies two selectable insert slots per playable track and processes the current mixer routing graph. Output target is 48 kHz float stereo in 256-frame blocks. Browser preview temporarily takes priority and returns to pattern playback when stopped.

Playlist audio clips currently downmix to mono for the existing mono-track engine. Each decoded clip is capped at 16 MiB and the worker's total sample memory is capped at 48 MiB. Stereo source routing and time-stretch are not implemented. Several of the 52 effects share simplified DSP families; they are selectable modules, not 52 unrelated studio-grade algorithms. Modulation routing is fixed rather than a patchable matrix. Recording, sampler instruments, third-party VST hosting, automation lanes, Save As and persistent undo history remain open work.

A successful CI cross-build proves compilation, FSELF verification and packaging only. **Audible output, window behavior, controller mapping and stability still require physical PS4 testing.**

## Build

With OpenOrbis v0.5.4 installed and `OO_PS4_TOOLCHAIN` set:

```sh
make -C nexus_audio/ps4 clean
make -C nexus_audio/ps4
```

Use a PKG from a successful [NEXUS AUDIO PS4 UI build](https://github.com/smXy-mus/-4/actions/workflows/nexus-audio-ps4-probe.yml?query=branch%3Anexus-audio).

## Controls

- **F5** Playlist, **F6** Channel Rack, **F7** Piano Roll, **F8** Browser, **F9** Mixer; top tabs also focus/reopen windows.
- **F10** starts/stops the native AudioOut worker.
- **Window:** title bar drag moves; bottom-right grip resizes; X hides; tabs/function keys reopen.
- **Space** toggles transport; Ctrl+S saves; Ctrl+O loads; Ctrl+Z / Ctrl+Y undo/redo.
- **Playlist:** click a track's synth label to open Synth / Oscillator Lab. Drag any slider; use +/- for fine changes. OSC shapes: 0 Sine, 1 Saw, 2 Pulse, 3 Triangle, 4 Wavetable. PREV/NEXT browses factory synth presets. **T** cycles engines, **Shift+T** cycles backward. Browser → ADD TO PLAYLIST places WAV on the focused track.
- **Browser:** double-click folder to enter, double-click WAV to preview; Up/Down select; Enter/Right opens or previews; Backspace/Escape/Left goes to parent; I imports selected WAV.
- **Mixer:** FX 1/FX 2 opens insert picker/editor; E opens selected slot; arrow keys navigate 52 modules; Enter loads; Escape closes. Drag effect sliders or use +/-; PREV/NEXT applies processing presets.
- **Piano Roll:** click empty cell to draw; drag body to move and edge to resize; right-click delete; Shift-click toggles selection; Ctrl-drag marquee; Ctrl+A select all; Ctrl+D duplicate; arrows move/transpose; Ctrl+Up/Down shifts octave; Shift+Left/Right resizes.
- **DS4:** L1/R1 switches workspaces; Cross activates; Circle stops; Options toggles transport; Options+Cross saves; Options+Circle loads; Square/Triangle undo/redo outside Mixer. Physical controller mapping is not verified.

## Remaining work

- Parameter automation lanes and a patchable modulation matrix.
- User synth-preset named banks / multiple slots per track and deeper oscillator/FM ratio controls.
- Unique, refined DSP implementations for advanced effects; oversampling, sidechain and long stereo delay/reverb.
- Stereo Playlist sample playback, streaming decode and time-stretch.
- Recording, MIDI import/export, quantize/scale highlighting and complete snap behavior.
- Save As, rotating autosave generations, recovery-choice dialog and persistent undo.
- Full DualShock stick navigation/remapping and physical-console acceptance tests.
