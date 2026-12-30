# NEXUS AUDIO — curated factory sound sources

This file tracks external sound libraries selected for the NEXUS AUDIO factory-content bundle. **A source listed here is not automatically bundled in the PKG.** Each pack must be downloaded, checked, normalized/indexed, and its license retained before it is shipped.

## Import constraints

- Current project Browser and Playlist import path is WAV-focused. Prefer PCM WAV; do not put FLAC-only packs into the shipped library until a decoder is added.
- Keep source archives outside the application package during development. The console's project library is `/data/nexus_audio/samples`; USB storage is also supported by the Browser.
- Keep original filenames and a per-pack manifest. Do not redistribute packs whose terms only permit use in finished music but prohibit redistribution of the raw samples.
- Target: modular factory library, with a small starter set in the PKG and larger optional packs installed from USB. Avoid bloating every update with hundreds of megabytes.
- For every imported file, record source pack, author, source URL, license identifier, original sample rate/bit depth, and any conversion performed.

## Vetted candidates

| Pack | Contents | Format / size | License | Decision |
|---|---|---:|---|---|
| [Electronic Drum Hits — sample.cloud](https://sample.cloud/packs/electronic-drum-hits) | 129 electronic one-shots: 808/909 kicks, snares, claps, hats, toms and percussion | WAV; 29.8 MB | CC0 1.0 | **Priority A** — broad electronic starter kit |
| [Lo-fi Drum Hits — sample.cloud](https://sample.cloud/packs/lo-fi-drum-hits) | 24 dusty one-shots: kicks, snares, hats, claps, rimshots, shakers and rides | WAV; 6.7 MB | CC0 1.0 | **Priority A** — lo-fi / boom-bap colour |
| [Audio Tools Sample Pack](https://audiotools.com.ar/samplepack/) | 522 samples, 75 tempo/key-labelled loops, 102 effected versions, 53 MIDI files | WAV 24-bit / 44.1 kHz; 643 MB full pack | CC0 | **Priority B** — excellent broad synth/EDM source; import selected per-instrument packs first |
| [Smashed Glass One-Shots — Signature Sounds](https://signaturesounds.squarespace.com/store/p/smashed-glass-one-shots-free-download-cc0-wav-sample-pack-) | 14 experimental impact/percussion one-shots | WAV 44.1 kHz / 16-bit; about 3 MB | CC0 | **Priority B** — industrial / glitch FX |
| [Jungle Drum Hits — sample.cloud](https://sample.cloud/packs/jungle-drum-hits) | 40 jungle/DnB kicks, snares, ghost snares, hats, cymbals and rimshots | WAV; 13.6 MB | CC0 1.0 | **Priority A** — fast breakbeat percussion |
| [Drum and Bass Full Loops — sample.cloud](https://sample.cloud/packs/drum-and-bass-full-loops) | 38 full arrangement loops with drums, bass, chords and melody | WAV; 106.1 MB | CC0 1.0 | **Priority B** — tempo-labelled reference loops |
| [Hits, Fills and Stabs — sample.cloud](https://sample.cloud/packs/freesound-hits-fills-and-stabs) | 17 orchestral hits, fanfares, fills, scratches, synth stabs and sub drops | WAV; 7.3 MB | CC0 1.0 | **Priority B** — transitions and one-shot FX |
| [Phazite Sounds](https://github.com/august-byrne/phazite-sounds) | 85 drums, 808s, loops, effects and foley | FLAC 44.1 kHz; about 9 MB | CC0 1.0 | **Hold** — convert only after verifying the console decoder/conversion workflow; not a direct WAV import candidate |

## Selection notes

- The Electronic Drum Hits, Lo-fi Drum Hits and Jungle Drum Hits packs are a compact, immediately useful first batch for beat-making and are explicitly marked CC0. The Hits, Fills and Stabs pack adds transitions and short FX.
- Audio Tools is the strongest larger source for synth-oriented material: its pack page identifies the files as original sounds made with its own plugins and CC0. The full 643 MB archive is too large to blindly include; choose instrument subsets and keep the optional-library model.
- Phazite Sounds is CC0, but its FLAC format does not match the current WAV-only browser/import path. Do not silently rename FLAC files as WAV.
- CC0 sources are preferred. CC-BY may be accepted only when exact attribution is retained in the in-app credits and the source pack's redistribution terms permit the intended packaging. Exclude CC-BY-NC and unclear/no-redistribution packs.

## Starter bundle proposal

Keep the first embedded sound bank deliberately small (roughly 20–40 MB): electronic drum one-shots, lo-fi one-shots, a curated jungle/DnB subset, and selected transition FX. Treat full-song/full-arrangement loops as optional content so the installed application does not balloon. A later optional expansion can carry the larger 100+ MB loop collections.

## Required processing before inclusion

1. Download the original archive from the source page and retain its license/readme.
2. Verify archive integrity and inspect every file; reject unexpected executables, scripts, duplicate files, and unsupported formats.
3. Build a manifest with category, duration, sample rate, channels, peak/RMS, BPM/key where supplied, and license provenance.
4. Convert only when needed to PCM WAV supported by the current engine; preserve source originals outside the shipped package. Do not normalize destructively by default.
5. Listen-check representative samples and ensure loop files have clean boundaries.
6. Run the PS4 package build and test Browser preview, import, Playlist playback, memory limits, and USB fallback on hardware.

## Current status

- Source research: initial shortlist complete.
- Binary packs: **not yet downloaded or committed**.
- In-app factory browser categories, pack install flow, and sample-pack metadata index: pending.
- No claim is made that any listed sound is currently present in the PKG.
