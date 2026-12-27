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

bool AudioEngine::post_track_controls(std::size_t track,
                                      TrackControls controls) noexcept {
    if (track >= kMaxTracks) return false;
    Command command;
    command.type = CommandType::track;
    command.track = static_cast<std::uint8_t>(track);
    controls.gain = sanitize_gain(controls.gain);
    controls.pan = sanitize_pan(controls.pan);
    command.controls = controls;
    return commands_.try_push(command);
}

bool AudioEngine::post_master_gain(float gain) noexcept {
    Command command;
    command.type = CommandType::master;
    command.gain = sanitize_gain(gain);
    return commands_.try_push(command);
}

void AudioEngine::apply_pending_commands() noexcept {
    // Hard upper bound: a producer cannot keep this loop alive indefinitely
    // by posting while the audio thread is draining the queue.
    constexpr std::size_t kMaxCommandsPerBlock = 64;
    Command command;
    for (std::size_t applied = 0;
         applied < kMaxCommandsPerBlock && commands_.try_pop(command);
         ++applied) {
        if (command.type == CommandType::track && command.track < kMaxTracks) {
            tracks_[command.track] = command.controls;
        } else if (command.type == CommandType::master) {
            master_gain_ = command.gain;
        }
    }
}

void AudioEngine::process(const float* const* inputs,
                          float* out_left,
                          float* out_right,
                          std::size_t frame_count) noexcept {
    if (out_left == nullptr || out_right == nullptr || frame_count == 0) return;

    apply_pending_commands();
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
