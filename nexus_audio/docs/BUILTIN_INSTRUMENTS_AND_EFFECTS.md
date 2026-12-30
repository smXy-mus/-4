# NEXUS AUDIO built-in instruments and effects

This document distinguishes the available modules from the remaining DSP work. The current release target is a self-contained native PS4 application; no cloud processing or external plugin downloads are required.

## Five built-in synth engines

Each of the six Playlist tracks can select one instrument. Click the instrument label in the left side of a Playlist lane to open its editor. The editor exposes 18 draggable controls: amp ADSR, filter cutoff/resonance, oscillator A/B waveform, oscillator blend, detune, unison width, pulse width, sub level, FM index, noise, LFO rate/depth and filter-envelope amount. Twenty factory presets are provided; PREV/NEXT, keyboard arrows and DualShock D-pad browse and apply them. Focus a Playlist track and press **T** (Shift+T cycles backward) to cycle the engine directly.

| Instrument | Synthesis approach | Current implementation |
|---|---|---|
| ANALOG | Saw/square oscillator mix into a one-pole subtractive filter | Working |
| FM BELL | Sine carrier with phase-modulated sine operator | Working |
| WAVETABLE | Interpolated additive harmonic table | Working |
| PLUCK | Harmonic string-like excitation with a decaying envelope | Working |
| CHIP | Pulse/square and triangle oscillator blend | Working |

The voice engine has 64 fixed voices, per-track instrument assignment, note-on/off identity, bounded voice stealing and fixed buffers. Instrument selection is passed to the AudioOut worker in immutable snapshots. The five render modes are host-tested for distinct output. All 18 per-track synth controls are passed to the AudioOut worker and saved in NXA v9; NXA v1-v8 projects migrate with default oscillator settings. The oscillator lab now has five selectable shapes (sine, saw, pulse, triangle, wavetable), dual-oscillator blending, detune/unison spread, sub oscillator, FM amount, noise and LFO/filter-envelope modulation. Saw and pulse edges use PolyBLEP correction to reduce discontinuity aliasing; LFO depth modulates pitch and filter rather than adding a separate tone. Modulation routing is still fixed rather than a user-patchable matrix, and user-preset save/recall remains open.

## Fifty-two built-in effects

Each of the six playable Playlist tracks has two insert slots. In Mixer → INSERTS, choose **FX 1** or **FX 2** to open the 52-module picker. Select a module to open its parameter editor. Four module parameters and a separate wet/dry control can be adjusted by dragging their sliders or using the minus/plus controls. Thirty-two named factory processing presets include vocal EQ, vocal presence, de-essing, compression, limiting, tube/tape saturation, chorus, reverb, slapback and tempo-style delay settings. PREV/NEXT applies a preset to the current insert. Existing modules can be replaced or bypassed. Keyboard arrows navigate the picker and Enter loads the highlighted module; Escape closes it. DualShock 4 D-pad navigates, Cross loads and Circle closes.

### Utility and dynamics

1. Utility Gain
2. Stereo Balance
3. Stereo Width
4. DC Filter
5. Noise Gate
6. Downward Expander
7. Studio Compressor
8. Brickwall Limiter
9. Transient Shaper
10. De-Esser

### Filters and modulation

11. Clean Low Pass
12. Clean High Pass
13. Band Pass
14. Notch Filter
15. Ladder Filter
16. Formant Filter
17. Analog Phaser
18. Jet Flanger
19. Ensemble Chorus
20. Optical Tremolo
21. Pitch Vibrato
22. Auto Pan
23. Ring Modulator
24. Rotary Speaker

### Delay and reverb

25. Tape Echo
26. Ping Pong Delay
27. Slapback Echo
28. Multi Tap Delay
29. Granular Echo
30. Spring Reverb
31. Plate Reverb
32. Room Reverb
33. Concert Hall
34. Shimmer Reverb
35. Convolution Space

### Distortion and creative

36. Overdrive
37. Soft Clipper
38. Hard Clipper
39. Tube Saturation
40. Tape Saturation
41. Bit Crusher
42. Sample Reducer
43. Wavefolder
44. Custom Waveshaper
45. Stereo Exciter
46. Transient Gate
47. Auto Filter
48. Auto Wah
49. Frequency Shifter
50. Spectral Freeze

## DSP maturity and limits

The 52 entries have stable IDs, names, categories, four parameter descriptors and bounded parameter ranges. The current real-time host maps these entries onto a smaller set of shared DSP algorithm families; they are 52 selectable modules, not 50 unrelated research-grade DSP implementations.

- The built-in runtime supports utility gain/balance/width, DC blocking, gate/compression/limiting/transient shaping, one-pole filtering, band/notch filtering, modulation, bounded delay/reverb, saturation, bit crushing, sample hold and wavefolding families.
- Chorus/flanger/rotary/vibrato and several reverb/delay products currently share simplified implementations and need individual refinement.
- Convolution Space has no impulse-response file loader yet.
- Frequency Shifter currently uses a ring-modulation approximation, not a full analytic frequency shifter.
- Spectral Freeze currently uses a bounded time-domain hold approximation, not an FFT phase-vocoder freeze.
- Long multi-second stereo delay buffers, tempo sync, automation, sidechain routing, oversampling and per-plugin preset management remain open.
- The current effect delay state is fixed-capacity and intentionally short to bound PS4 memory use.

## Real-time and persistence contract

- Two fixed insert slots per playable Playlist track.
- Plugin selection, four parameter values, enabled state and wet/dry mix are passed to the audio thread through the existing bounded SPSC command queue.
- Effect processing uses fixed storage and does not allocate or lock in the render path.
- Both the legacy mono mixer path and typed Track/Bus/FX graph path process the insert slots.
- Host tests verify catalogue size/unique IDs, parameter validation, dry mix, gain effect output, queue updates and zero allocations in both mixer paths.
- NXA v9 stores six track instrument selections, 18 synth controls per track, two effect slot configurations per track and each audio clip's non-destructive source offset. NXA v1-v8 projects migrate with default oscillator controls where needed.

Third-party plugin binaries, VST compatibility, dynamic loading and crash isolation are deliberately separate future work. This built-in system does not claim to load arbitrary desktop plugins.
