#pragma once

#include "nexus/spsc_queue.hpp"
#include "nexus/dsp_chain.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nexus {

class AudioEngine final {
public:
    static constexpr std::size_t kMaxTracks = 128;
    static constexpr std::size_t kMaxProcessFrames = 1024;

    struct TrackControls {
        float gain = 1.0f;
        // -1.0 = full left, 0.0 = centre, +1.0 = full right.
        // This is balance panning for a mono input, not stereo-width control.
        float pan = 0.0f;
        bool muted = false;
        bool solo = false;
        DspChain::Configuration inserts{};
    };

    AudioEngine() noexcept = default;

    // Setup/test API. Call only while the engine is stopped.
    bool set_track_controls(std::size_t track, TrackControls controls) noexcept;
    bool get_track_controls(std::size_t track, TrackControls& controls) const noexcept;
    void set_master_gain(float gain) noexcept;
    float master_gain() const noexcept { return master_gain_; }

    // Real-time handoff API. Exactly one control thread may post commands;
    // process() is the sole consumer. False means the bounded queue is full.
    bool post_track_controls(std::size_t track, TrackControls controls) noexcept;
    bool post_master_gain(float gain) noexcept;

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

    std::array<TrackControls, kMaxTracks> tracks_{};
    std::array<DspChain, kMaxTracks> dsp_{};
    float master_gain_ = 1.0f;
    SpscQueue<Command, 256> commands_{};
};

} // namespace nexus
