#pragma once

#include "nexus/pattern_scheduler.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nexus {

// Small built-in sine instrument used to validate the event-to-audio path.
// Fixed voice and track-buffer storage; render() performs no allocation.
class PolySynth final {
public:
    static constexpr std::size_t kMaxVoices = 64;
    static constexpr std::size_t kMaxTracks = 128;
    static constexpr std::size_t kMaxFrames = PatternScheduler::kMaxFrames;

    explicit PolySynth(std::uint32_t sample_rate = 48000) noexcept {
        if (sample_rate < 8000 || sample_rate > 192000) sample_rate = 48000;
        sample_rate_ = sample_rate;
        attack_step_ = kSustain / std::max(1.0, sample_rate_ * 0.005);
        for (std::size_t i = 0; i < kWaveSize; ++i)
            wavetable_[i] = std::sin(kTwoPi * static_cast<double>(i) / kWaveSize);
        for (std::size_t pitch = 0; pitch < phase_steps_.size(); ++pitch) {
            const double frequency = 440.0 *
                std::pow(2.0, (static_cast<int>(pitch) - 69) / 12.0);
            phase_steps_[pitch] = frequency * kWaveSize / sample_rate_;
        }
        for (std::size_t track = 0; track < kMaxTracks; ++track)
            input_ptrs_[track] = track_buffers_[track].data();
    }

    bool render(const PatternScheduler::EventBuffer& events,
                std::size_t frame_count) noexcept {
        if (frame_count == 0 || frame_count > kMaxFrames ||
            events.count > events.events.size() || events.overflow) return false;

        std::uint16_t previous_offset = 0;
        for (std::size_t i = 0; i < events.count; ++i) {
            const auto& event = events.events[i];
            if (event.frame_offset >= frame_count || event.track >= kMaxTracks ||
                event.pitch > 127 ||
                (event.type == PatternScheduler::EventType::note_on &&
                 (event.velocity == 0 || event.velocity > 127)) ||
                (i != 0 && event.frame_offset < previous_offset)) return false;
            previous_offset = event.frame_offset;
        }

        for (auto& track : track_buffers_) track.fill(0.0f);
        std::size_t next_event = 0;
        for (std::size_t frame = 0; frame < frame_count; ++frame) {
            while (next_event < events.count &&
                   events.events[next_event].frame_offset == frame) {
                apply_event(events.events[next_event]);
                ++next_event;
            }

            for (Voice& voice : voices_) {
                if (!voice.active) continue;
                if (voice.releasing) {
                    voice.level -= voice.release_step;
                    if (voice.level <= 0.00001) {
                        voice = Voice{};
                        continue;
                    }
                } else if (voice.level < kSustain) {
                    voice.level = std::min(kSustain, voice.level + attack_step_);
                }

                const std::size_t index = static_cast<std::size_t>(voice.phase);
                const std::size_t next = (index + 1) & (kWaveSize - 1);
                const double fraction = voice.phase - static_cast<double>(index);
                const double wave = wavetable_[index] +
                    (wavetable_[next] - wavetable_[index]) * fraction;
                const double sample = wave * voice.level *
                                      voice.velocity_gain * kOutputGain;
                track_buffers_[voice.track][frame] += static_cast<float>(sample);
                voice.phase += voice.phase_step;
                if (voice.phase >= kWaveSize) voice.phase -= kWaveSize;
            }
        }
        return true;
    }

    const float* const* inputs() const noexcept { return input_ptrs_.data(); }
    const float* track_buffer(std::size_t track) const noexcept {
        return track < kMaxTracks ? track_buffers_[track].data() : nullptr;
    }
    std::size_t active_voice_count() const noexcept {
        std::size_t count = 0;
        for (const Voice& voice : voices_) if (voice.active) ++count;
        return count;
    }

    void reset() noexcept {
        for (Voice& voice : voices_) voice = Voice{};
        for (auto& track : track_buffers_) track.fill(0.0f);
        age_counter_ = 0;
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr double kTwoPi = 2.0 * kPi;
    static constexpr std::size_t kWaveSize = 2048;
    static constexpr double kSustain = 0.72;
    static constexpr double kOutputGain = 0.18;
    static constexpr double kReleaseSeconds = 0.08;

    struct Voice {
        bool active = false;
        bool releasing = false;
        std::uint8_t track = 0;
        std::uint8_t pitch = 0;
        std::uint32_t clip_id = 0;
        std::uint32_t note_id = 0;
        std::uint64_t age = 0;
        double phase = 0.0;
        double phase_step = 0.0;
        double level = 0.0;
        double velocity_gain = 0.0;
        double release_step = 0.0;
    };

    void apply_event(const PatternScheduler::Event& event) noexcept {
        if (event.type == PatternScheduler::EventType::note_off) {
            for (Voice& voice : voices_) {
                if (voice.active && voice.track == event.track &&
                    voice.clip_id == event.clip_id && voice.note_id == event.note_id) {
                    voice.releasing = true;
                    voice.release_step = std::max(
                        0.000001, voice.level /
                        std::max(1.0, sample_rate_ * kReleaseSeconds));
                }
            }
            return;
        }

        Voice* target = nullptr;
        for (Voice& voice : voices_) if (!voice.active) {
            target = &voice;
            break;
        }
        if (target == nullptr) {
            target = &voices_[0];
            for (Voice& voice : voices_)
                if (voice.age < target->age) target = &voice;
        }

        *target = Voice{};
        target->active = true;
        target->track = event.track;
        target->pitch = event.pitch;
        target->clip_id = event.clip_id;
        target->note_id = event.note_id;
        target->age = ++age_counter_;
        target->phase_step = phase_steps_[event.pitch];
        target->velocity_gain = static_cast<double>(event.velocity) / 127.0;
    }

    std::uint32_t sample_rate_ = 48000;
    double attack_step_ = 0.0006;
    std::uint64_t age_counter_ = 0;
    std::array<Voice, kMaxVoices> voices_{};
    std::array<double, kWaveSize> wavetable_{};
    std::array<double, 128> phase_steps_{};
    std::array<std::array<float, kMaxFrames>, kMaxTracks> track_buffers_{};
    std::array<const float*, kMaxTracks> input_ptrs_{};
};

} // namespace nexus
