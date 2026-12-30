# NEXUS AUDIO

Native PS4 DAW project on branch `nexus-audio`, built with C++17, OpenOrbis and SDL2. The interface follows a pattern-based workflow inspired by FL Studio while using original NEXUS code, labels and artwork.

## Current native application

- Workspaces: Playlist, Channel Rack, Piano Roll, Mixer and Browser.
- Playlist: 32 fixed-capacity clips across six tracks. Pattern clips are kind 1; kind 0 is currently an empty audio-clip placeholder. Pattern clips schedule Piano Roll notes.
- Channel Rack: eight independent 16-step rows.
- Piano Roll: fixed-capacity 256-note model, draw/move/resize/delete, velocity, transpose, group selection and scrolling.
- Mixer: INSERTS, BUS and FX RETURNS banks; 128 legacy tracks, 32 buses and 16 FX returns. Gain, pan, mute, solo, typed routing and four sends per graph node. The six Playlist tracks expose two selectable built-in effect slots each, with a 52-module picker and editable four-parameter/wet-dry panel with direct mouse slider editing.
- Autosave: writes `/data/nexus_audio/autosave.nxa` every 60 seconds and attempts recovery at startup only when the primary project is missing; Ctrl+Shift+O manually loads the autosave. There is no recovery-choice dialog or rotating generations yet.
- Session undo/redo: 32 snapshots. NXA v8 saves Playlist, Piano Roll, Channel Rack, tempo, metronome, mixer controls, buses, FX returns, graph routes/sends, six track synth selections, six ADSR/filter parameter sets, two built-in effect slots per playable track and non-destructive audio clip source offsets. v1-v7 migrations are supported. Ctrl+S saves and Ctrl+O loads `/data/nexus_audio/current.nxa`.
- The active workspace is now integrated with the bounded window-layout model: drag its title strip to move it, drag the bottom-right grip to resize it, and the workspace drawing plus mouse-edit coordinates scale/translate with the window. The active workspace geometry is saved atomically through `/data/nexus_audio/ui-layout.bin.tmp` to `/data/nexus_audio/ui-layout.bin`; incomplete or trailing-corrupt layout files are rejected at startup. Drag hit-testing follows the actual window bounds even after moving it, and only drags that begin inside the workspace transform their edit coordinates. Workspace clicks outside the visible window are ignored instead of falling through to stale canvas coordinates; clicking inside the content also raises the workspace in the layout z-order. Only one workspace is shown at a time; simultaneous floating/docked panels, close controls and physical-console verification are still open.
- Keyboard/mouse and initial DualShock 4 navigation. A custom high-contrast mouse pointer is drawn above every workspace and context menu, tracks motion and button events, and remains visible independently of the platform cursor. Mouse interaction coverage is still being expanded; physical controller mapping still needs validation.
- The top transport toolbar now exposes working mouse-accessible Save, Undo, Redo and Browser actions. Recording is visibly marked unavailable rather than presented as a working control; actual audio recording is not implemented yet. Workspace navigation also follows a familiar DAW function-key layout: F5 Playlist, F6 Channel Rack, F7 Piano Roll, F8 Browser, F9 Mixer and F10 AudioOut probe.

## Browser and sample library

The Browser is now a real filesystem view, not a static placeholder.

- Project library: `/data/nexus_audio/samples`.
- USB mount points: `/mnt/usb0` and `/mnt/usb1`.
- Fallback location: `/data`.
- Lists folders and WAV files, sorts folders first, and supports folder navigation, selection, mouse wheel, keyboard and DS4 navigation.
- WAV detail panel reads sample rate, channel count, bit depth, duration and file size using a bounded RIFF parser. It validates chunk boundaries, padding, block alignment and supported PCM/float formats before showing metadata.
- Double-click a WAV or press Play Preview to audition it through PS4 AudioOut. Stop Preview ends the sample without closing the output worker.
- Add to Project Library copies the selected WAV into `/data/nexus_audio/samples`.
- WAV preview is converted on the UI/control side to 48 kHz float stereo and transferred to the audio worker through a bounded SPSC queue. The worker consumes predecoded blocks; file I/O and conversion do not happen in the render loop. Preview buffers are capped at 64 MiB.

This is the first functional browser/import/audition stage. It does **not** yet place samples as playable audio clips in the Playlist. Persistent sample paths, drag-and-drop placement, waveforms, trimming, looping and time-stretch are still open. Non-WAV formats such as MP3, FLAC, OGG and AIFF are not currently exposed.

## Audio path

F10 opens/closes the native PS4 AudioOut worker. When the transport is running, the worker renders scheduled Playlist pattern notes through PatternScheduler, the fixed 64-voice five-engine synth with per-track ADSR/filter controls, two selectable built-in insert slots per playable track and the typed mixer graph, then submits 256-frame stereo blocks at 48 kHz. Browser WAV preview temporarily takes priority and returns to the pattern stream when finished. Imported Playlist WAV clips are predecoded on the UI thread, scheduled by bar and mixed into their track before inserts and routing. Clip audio is downmixed to mono for the current mono-track engine; each decoded clip is capped at 16 MiB and the audio worker at 48 MiB total sample memory.

 CI cross-build success proves packaging and executable generation only; audible output and stability still need physical PS4 testing.

## Build

With OpenOrbis v0.5.4 installed and `OO_PS4_TOOLCHAIN` set:

```sh
make -C nexus_audio/ps4 clean
make -C nexus_audio/ps4
```

The build requires OpenOrbis SDL2 headers/static library and the toolchain's `piglet` runtime modules. The Makefile keeps the launchable FSELF `eboot.bin` separate from the intermediate OELF.

Use a PKG from a successful [NEXUS AUDIO PS4 UI build](https://github.com/smXy-mus/-4/actions/workflows/nexus-audio-ps4-probe.yml?query=branch%3Anexus-audio). A successful cross-build does not prove launch or audible output on physical hardware.

## Controls

- **Mouse pointer:** persistent software-drawn arrow cursor, rendered as the topmost UI layer in every workspace and over context menus. It follows SDL mouse motion/button coordinates; the pointer is not hidden by workspace changes.
- **Mouse hover feedback:** every shared UI button highlights on hover; Playlist cells, Channel Rack steps, Piano Roll cells, Mixer strips and Browser rows also receive workspace-specific hover outlines. Hover feedback is drawn below context menus and above the workspace content.
- **Space:** toggle transport play state.
- **F5:** Playlist; **F6:** Channel Rack; **F7:** Piano Roll; **F8:** Browser; **F9:** Mixer.
- **F10:** start/stop native AudioOut worker.
- **Workspace window:** drag the panel title strip to move; drag the bottom-right corner grip to resize. The current workspace layout is saved independently of the NXA project.
- **Browser mouse:** double-click a folder to enter; double-click a WAV to preview. Use UP, REFRESH, PROJECT, USB 0, USB 1, Add to Project Library, Play Preview and Stop Preview.
- **Mouse wheel:** Browser selection scrolls only while the pointer is over the file list; Piano Roll pitch/zoom/timeline scrolling responds only while the pointer is over the note grid, using the moved/resized workspace coordinates.
- **Browser keyboard:** Up/Down select; Enter or Right opens a folder or previews a WAV; Backspace, Escape or Left goes to the parent folder; Space previews; PageUp/PageDown scroll by a page; I imports the selected WAV.
- **Browser DS4:** D-pad Up/Down selects; Left or Circle goes up; Right or Cross opens/previews; Triangle previews.
- **Playlist:** Ctrl+N create; Ctrl+A select all; Ctrl+D duplicate; Delete/Backspace remove; arrows move; Shift+Left/Right resize; Ctrl-drag marquee; Ctrl+Shift-drag adds to selection. Click a track's synth label to open its editor. Six mouse-draggable controls expose Attack, Decay, Sustain, Release, Filter Cutoff and Resonance; 20 factory presets cover all five engines. Browser → ADD TO PLAYLIST places a decoded WAV on the focused track at the current bar; real waveform peaks are drawn, left-edge drag trims the source non-destructively, and the right edge changes the arrangement duration. **T** still cycles instruments, and **Shift+T** cycles backward.
- **Piano Roll:** click empty cell to draw; drag body to move; drag edge to resize; right-click delete; Shift-click toggles selection; Ctrl-drag marquee; Ctrl+A select all; Ctrl+D duplicate; arrows move/transpose; Ctrl+Up/Down shifts an octave; Shift+Left/Right resizes; velocity lane supports click/drag. Mouse wheel scrolls pitch, Ctrl+wheel zooms time, Shift+wheel scrolls timeline.
- **Mixer:** drag faders for gain and pan strips for balance; click M/S for mute/solo; click OUT to cycle output. FX 1/FX 2 opens the insert picker/editor; **E** opens the selected slot, arrow keys move through the 52 modules, Enter loads, Escape closes; DualShock 4 D-pad navigates, Cross loads and Circle closes. In Bus/FX banks select S1-S4, toggle sends, Shift-click destination rows, drag send levels; R cycles output, G toggles send, H cycles destination, [ / ] selects send slot, , / . adjusts level.
- **DS4 general:** L1/R1 switch workspaces; Cross activates; Circle stops; Options toggles transport; Options+Cross saves; Options+Circle loads; Square/Triangle undo/redo outside Mixer. Mixer and edit shortcuts are also available as documented in the source. Controller mapping is not physically verified.

## Remaining work

- Playlist audio clip source references and actual sample playback from arrangement.
- Drag-and-drop sample placement, waveform display, trim/loop/time-stretch and project-relative media persistence.
- Save As, rotating autosave generations, recovery-choice dialog and persistent undo history.
- Piano Roll quantize, scale highlighting and active snap-grid behavior.
- Playlist marquee/zoom, complete slice/mute workflows and real context menus.
- Recording, sampler instruments, third-party plugin ABI/hosting, advanced DSP refinements, limiter and full meter UI.
- Complete DS4 stick navigation/remapping and physical-console validation.
- Physical PS4 verification of launch, USB mount paths, WAV audition, pattern playback and long-run AudioOut stability.
