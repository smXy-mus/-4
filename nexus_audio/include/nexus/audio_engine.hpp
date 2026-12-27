#pragma once

#include <array>
#include <cstddef>

namespace nexus {

class AudioEngine final {
public:
    static constexpr std::size_t kMaxTracks = 128;

    struct TrackControls {
        float gain = 1.0f;
        // -1.0 = full left, 0.0 = centre, +1.0 = full right.
        // This is balance panning for a mono input, not stereo-width control.
        float pan = 0.0f;
        bool muted = false;
        bool solo = false;
    };

    AudioEngine() noexcept = default;

    // Control-thread API. Do not call concurrently with process(); a future
    // command-queue boundary will transfer UI changes safely to the audio thread.
    bool set_track_controls(std::size_t track, TrackControls controls) noexcept;
    bool get_track_controls(std::size_t track, TrackControls& controls) const noexcept;
    void set_master_gain(float gain) noexcept;
    float master_gain() const noexcept { return master_gain_; }

    // Mixes up to 128 mono float32 input streams into interleaved-by-channel
    // stereo output arrays. inputs[track] may be null for a silent track.
    // The caller owns all buffers; this function performs no allocation,
    // locking, file I/O, logging, or waiting.
    //
    // out_left and out_right must be valid when frame_count > 0. Input and
    // output buffers must not overlap. If either output pointer is null,
    // the function returns without processing.
    void process(const float* const* inputs,
                 float* out_left,
                 float* out_right,
                 std::size_t frame_count) const noexcept;

private:
    static float sanitize_gain(float value) noexcept;
    static float sanitize_pan(float value) noexcept;

    std::array<TrackControls, kMaxTracks> tracks_{};
    float master_gain_ = 1.0f;
};

} // namespace nexus
