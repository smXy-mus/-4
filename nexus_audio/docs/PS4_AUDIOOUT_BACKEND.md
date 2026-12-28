# PS4 AudioOut backend integration contract

## SDK declarations verified

The pinned OpenOrbis SDK exposes the AudioOut API through `<orbis/AudioOut.h>`. The relevant declarations are:

- `sceAudioOutInit()`
- `sceAudioOutOpen(userId, portType, index, length, sampleRate, paramType)`
- `sceAudioOutOutput(handle, const void* buffer)`
- `sceAudioOutGetPortState(handle, void* state)`
- `sceAudioOutGetLastOutputTime(handle, uint64_t* time)`
- `sceAudioOutClose(handle)`

The SDK's `_types/audio_out.h` defines main port type `ORBIS_AUDIO_OUT_PORT_TYPE_MAIN = 0`, float stereo format `ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO = 4`, and signed-16 stereo format `ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO = 1`. The SDK error header defines `ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT = 0x8026000E` and `ORBIS_AUDIO_OUT_ERROR_PORT_FULL = 0x80260005`.

A 48 kHz / 256-frame grain is a reasonable first probe configuration and is used in public OpenOrbis-based implementations, but it is not yet a verified hardware limit or a confirmed stable configuration on the target firmware.

## Required backend shape

Keep AudioOut isolated from SDL event/render code and from the UI thread.

1. Initialize AudioOut once. Treat success and the documented already-initialized result as non-fatal; preserve every other error code.
2. Open one main output port for the system user, index zero, initially requesting 48,000 Hz, 256 frames, float stereo.
3. Allocate and align all output buffers before starting the output worker. The worker must not allocate, lock a UI mutex, access files, or log in its render loop.
4. For each block, render into caller-owned interleaved or planar scratch as required by the chosen adapter, then call `sceAudioOutOutput`. Confirm the exact buffer layout expected by the SDK on hardware before treating the first sound as verified.
5. On shutdown, stop and join the worker before closing the port. Never close a handle while a submission may still be in flight.
6. Record init/open/output/close return codes and block timing outside the real-time render path. Do not silently retry a failed port open forever.

## Engine integration boundary

- UI input edits an immutable editor-side snapshot.
- One serialized control producer publishes validated track/master commands and complete `MixerGraphModel` snapshots through separate bounded SPSC queues.
- `AudioEngine::post_graph_snapshot()` copies a complete graph into a two-item usable queue. The snapshot-driven `process_routed()` overload adopts queued snapshots at a block boundary into audio-thread-owned state; the producer may safely continue editing its own graph after publication.
- The output worker owns its `RoutedWorkspace` and `AudioOutputPipeline`, which invokes the snapshot-driven `AudioEngine::process_routed()` overload; no UI thread mutates the graph instance being read by that worker.
- Queue saturation is explicit (`false`); the caller should coalesce edits and retry on a later control tick rather than block the audio thread.
- The current engine accepts 128 mono float inputs. Until clip scheduling, instrument voices, and decoded media exist, those inputs are silent; a successful AudioOut port alone does not mean the DAW can play a project.
- `AudioOutputPipeline` owns preallocated planar L/R and interleaved float-stereo buffers and combines snapshot-driven graph rendering with conversion for blocks up to 256 frames. Construct it before playback and keep it owned by the output worker; `render()` is the bounded render stage and `data()`/`frames()` expose the completed block to the backend.
- The pipeline intentionally does not create a thread or call AudioOut. The backend still owns worker startup/shutdown, port lifetime and `sceAudioOutOutput`; the SDK's exact buffer layout and blocking behavior require physical verification.
- Keep output gain, clipping protection, and metering explicit. The current renderer can exceed full scale and has no limiter.

## Opt-in hardware tone probe

The PS4 UI build now exposes an explicit diagnostic tone on **F10**. It initializes AudioOut, opens the main port as system user `0xFF` at 48 kHz / 256 frames / float stereo, and starts an SDL-owned worker that submits a low-level 440 Hz stereo sine block. F10 again stops the worker, joins it before closing the handle, and reports init/open/output/close failures in the status line and log. The probe is deliberately independent of the DAW transport: it validates the native output path only and does not imply that Playlist clips or instruments are audible. It is opt-in and does not open an AudioOut port at application startup.

The worker uses fixed stack storage and no allocation in its submission loop. `sceAudioOutOutput` is the pacing call; stop waits for any in-flight grain to return before closing the port. Only one AudioOut port is opened by this probe.

## Hardware acceptance matrix

The following remain unverified until tested on the physical PS4 Slim / firmware 14.05:

- AudioOut init and already-initialized behavior in this app process.
- F10 probe on the physical console: port open, audible 440 Hz stereo output, F10 stop, and clean close.
- Main-port open with 48 kHz / 256-frame / float-stereo settings.
- Whether `sceAudioOutOutput` blocks until the grain is consumed.
- Correct sample interleaving and audible left/right channel mapping.
- Port-state and last-output-time diagnostics.
- Clean stop, close, relaunch, and repeated open/close stability.
- Sustained output without dropouts while the SDL UI remains responsive.

Cross-compilation and symbol linking are not hardware acceptance. Do not mark audible output complete without a physical-console result.

## Sources

- OpenOrbis SDK `include/orbis/AudioOut.h`.
- OpenOrbis SDK `include/orbis/_types/audio_out.h`.
- OpenOrbis SDK `include/orbis/_types/errors.h`.
- OpenOrbis SDL2 sample Makefile links `-lSceAudioOut`.
