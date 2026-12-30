#pragma once

#include "nexus/spsc_queue.hpp"
#include "nexus/dsp_chain.hpp"
#include "nexus/builtin_plugin_runtime.hpp"
#include "nexus/mixer_graph.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace nexus {

class AudioEngine final {
public:
    struct MasterMeter {
        float peak_left = 0.0f;
        float peak_right = 0.0f;
        float rms_left = 0.0f;
        float rms_right = 0.0f;
        std::uint32_t clipped_samples = 0;
        std::uint64_t blocks = 0;
    };
    static constexpr std::size_t kMaxTracks = 128;
    static constexpr std::size_t kMaxProcessFrames = 1024;

    // Caller-owned fixed workspace for the typed Track/Bus/FX graph renderer.
    // 176 nodes x stereo x 256 frames; allocate during setup, never in process.
    static constexpr std::size_t kMaxRoutedFrames = 256;
    struct RoutedWorkspace {
        std::array<std::array<float,kMaxRoutedFrames>,MixerGraphModel::kNodes> left{};
        std::array<std::array<float,kMaxRoutedFrames>,MixerGraphModel::kNodes> right{};
        std::array<std::uint16_t,MixerGraphModel::kNodes> order{};
        std::array<std::uint16_t,MixerGraphModel::kNodes> indegree{};
        std::array<std::uint16_t,MixerGraphModel::kNodes> queue{};
    };

    struct TrackControls {
        float gain = 1.0f;
        // -1.0 = full left, 0.0 = centre, +1.0 = full right.
        // This is balance panning for a mono input, not stereo-width control.
        float pan = 0.0f;
        bool muted = false;
        bool solo = false;
        DspChain::Configuration inserts{};
        struct PluginSlot {
            bool enabled=false;
            BuiltinPluginId id=BuiltinPluginId::gain;
            std::array<float,4> parameters{};
            float mix=1.0f;
        };
        std::array<PluginSlot,2> plugins{};
    };

    AudioEngine() noexcept = default;

    // Setup/test API. Call only while the engine is stopped.
    bool set_track_controls(std::size_t track, TrackControls controls) noexcept;
    bool get_track_controls(std::size_t track, TrackControls& controls) const noexcept;
    void set_master_gain(float gain) noexcept;
    float master_gain() const noexcept { return master_gain_; }

    // Lock-free telemetry snapshot; values describe the latest completed block.
    MasterMeter master_meter() const noexcept;

    // Real-time handoff API. Exactly one control thread may post commands;
    // process() is the sole consumer. False means the bounded queue is full.
    bool post_track_controls(std::size_t track, TrackControls controls) noexcept;
    bool post_master_gain(float gain) noexcept;
    // Publish a complete immutable routing snapshot from the single control
    // producer. The audio thread adopts the newest queued snapshot at block
    // boundaries; false means the bounded snapshot queue is full.
    bool post_graph_snapshot(const MixerGraphModel& graph) noexcept;

    // Mixes 128 mono float32 inputs into two caller-owned stereo output arrays.
    // inputs[track] may be null for a silent track. No allocation, locks, file
    // I/O, logging or waiting occurs here. Pending control commands are applied
    // at the start of the next processed block.
    //
    // out_left and out_right must be valid when frame_count > 0. Input and
    // output buffers must not overlap. If either output pointer is null,
    // the function returns without processing or consuming commands.
    void process(const float* const* inputs,
                 float* out_left,
                 float* out_right,
                 std::size_t frame_count) noexcept;

    // Renders the typed Track/Bus/FX-return graph. The workspace must be
    // exclusively owned by this audio stream and allocated before playback.
    // The graph is an immutable snapshot for the duration of this call; publish
    // edits through a serialized/double-buffered control boundary, never mutate
    // the same graph concurrently from the UI thread.
    // Graph routing is topologically ordered once per call; node scratch is
    // processed in bounded 256-frame chunks with no allocation or locking.
    // Snapshot-driven overload: the audio stream owns the active graph and
    // adopts queued UI snapshots without sharing mutable graph memory.
    void process_routed(const float* const* inputs,
                        float* out_left,
                        float* out_right,
                        std::size_t frame_count,
                        RoutedWorkspace& workspace) noexcept;

    void process_routed(const float* const* inputs,
                        const MixerGraphModel& graph,
                        float* out_left,
                        float* out_right,
                        std::size_t frame_count,
                        RoutedWorkspace& workspace) noexcept;

private:
    enum class CommandType : std::uint8_t { track, master };
    struct Command {
        CommandType type = CommandType::master;
        std::uint8_t track = 0;
        TrackControls controls{};
        float gain = 1.0f;
    };

    static float sanitize_gain(float value) noexcept;
    static float sanitize_pan(float value) noexcept;
    void apply_pending_commands() noexcept;
    void apply_track_controls(std::size_t track, const TrackControls& controls) noexcept;
    static bool valid_plugin_slot(const TrackControls::PluginSlot& slot) noexcept;
    static bool same_plugins(const TrackControls& a,const TrackControls& b) noexcept;

    std::array<TrackControls, kMaxTracks> tracks_{};
    std::array<DspChain, kMaxTracks> dsp_{};
    std::array<std::array<BuiltinPluginInstance,2>,kMaxTracks> plugins_{};
    float master_gain_ = 1.0f;
    SpscQueue<Command, 256> commands_{};
    SpscQueue<MixerGraphModel, 3> graph_snapshots_{};
    MixerGraphModel active_graph_{};
    std::atomic<float> meter_peak_left_{0.0f};
    std::atomic<float> meter_peak_right_{0.0f};
    std::atomic<float> meter_rms_left_{0.0f};
    std::atomic<float> meter_rms_right_{0.0f};
    std::atomic<std::uint32_t> meter_clipped_samples_{0};
    std::atomic<std::uint64_t> meter_blocks_{0};
    void publish_master_meter(const float* left, const float* right,
                              std::size_t frames) noexcept;
};

} // namespace nexus
