# Mixer model

**Status:** Fixed-capacity editor model implemented and host-tested. It is not yet connected to audible PS4 playback.

- 128 channel strips, each with linear gain (0.0–2.0), pan (-1.0–+1.0), mute and solo.
- Master linear gain (0.0–2.0).
- Solo behavior: when any channel is soloed, only soloed, non-muted channels are considered audible.
- All operations are bounded, fixed-storage and allocation-free.
- Invalid channel indices, non-finite values and out-of-range gain/pan values are rejected.
- Pan is stored as a parameter; the eventual audio backend must apply a documented pan law.
- This is editor state only. No signal routing, buses, inserts, sends, meters, automation or persistence are claimed yet.
- The PS4 UI integration and NXA serialization are subsequent steps; until then these values do not affect sound.
