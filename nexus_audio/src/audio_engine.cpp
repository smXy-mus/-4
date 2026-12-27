#include "nexus/audio_engine.hpp"

#include <algorithm>
#include <cmath>

namespace nexus {

float AudioEngine::sanitize_gain(float value) noexcept {
    if (!std::isfinite(value)) return 0.0f;
    return std::max(0.0f, std::min(value, 4.0f));
}

float AudioEngine::sanitize_pan(float value) noexcept {
    if (!std::isfinite(value)) return 0.0f;
    return std::max(-1.0f, std::min(value, 1.0f));
}

bool AudioEngine::set_track_controls(std::size_t track,
                                     TrackControls controls) noexcept {
    if (track >= kMaxTracks) return false;
    controls.gain = sanitize_gain(controls.gain);
    controls.pan = sanitize_pan(controls.pan);
    tracks_[track] = controls;
    return true;
}

bool AudioEngine::get_track_controls(std::size_t track,
                                     TrackControls& controls) const noexcept {
    if (track >= kMaxTracks) return false;
    controls = tracks_[track];
    return true;
}

void AudioEngine::set_master_gain(float gain) noexcept {
    master_gain_ = sanitize_gain(gain);
}

void AudioEngine::process(const float* const* inputs,
                          float* out_left,
                          float* out_right,
                          std::size_t frame_count) const noexcept {
    if (out_left == nullptr || out_right == nullptr || frame_count == 0) return;

    std::fill_n(out_left, frame_count, 0.0f);
    std::fill_n(out_right, frame_count, 0.0f);
    if (inputs == nullptr) return;

    bool any_solo = false;
    for (const auto& track : tracks_) {
        any_solo = any_solo || track.solo;
    }

    for (std::size_t track_index = 0; track_index < kMaxTracks; ++track_index) {
        const auto& controls = tracks_[track_index];
        const float* source = inputs[track_index];
        if (source == nullptr || controls.muted || (any_solo && !controls.solo)) {
            continue;
        }

        const float left_gain = controls.gain *
            (controls.pan > 0.0f ? 1.0f - controls.pan : 1.0f);
        const float right_gain = controls.gain *
            (controls.pan < 0.0f ? 1.0f + controls.pan : 1.0f);

        for (std::size_t frame = 0; frame < frame_count; ++frame) {
            const float sample = source[frame];
            out_left[frame] += sample * left_gain;
            out_right[frame] += sample * right_gain;
        }
    }

    if (master_gain_ != 1.0f) {
        for (std::size_t frame = 0; frame < frame_count; ++frame) {
            out_left[frame] *= master_gain_;
            out_right[frame] *= master_gain_;
        }
    }
}

} // namespace nexus
