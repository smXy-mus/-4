#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace nexus {

// Integer-rational transport clock. Position is expressed in MIDI-style PPQ
// ticks (960 per quarter note); no floating-point accumulation occurs.
class TransportClock final {
public:
    static constexpr std::uint32_t kPpq = 960;
    static constexpr std::uint16_t kMinBpm = 20;
    static constexpr std::uint16_t kMaxBpm = 400;
    static constexpr std::uint32_t kMinSampleRate = 8000;
    static constexpr std::uint32_t kMaxSampleRate = 192000;

    explicit TransportClock(std::uint32_t sample_rate = 48000,
                            std::uint16_t bpm = 120) noexcept {
        set_sample_rate(sample_rate);
        set_tempo(bpm);
    }

    bool set_tempo(std::uint16_t bpm) noexcept {
        if (bpm < kMinBpm || bpm > kMaxBpm) return false;
        bpm_ = bpm;
        return true;
    }

    bool set_sample_rate(std::uint32_t sample_rate) noexcept {
        if (sample_rate < kMinSampleRate || sample_rate > kMaxSampleRate)
            return false;
        sample_rate_ = sample_rate;
        phase_ = 0;
        return true;
    }

    void start() noexcept { running_ = true; }
    void stop() noexcept { running_ = false; }
    bool running() const noexcept { return running_; }

    void set_position_ticks(std::uint64_t ticks) noexcept {
        tick_position_ = ticks;
        phase_ = 0;
    }

    std::uint64_t position_ticks() const noexcept { return tick_position_; }
    std::uint64_t phase_numerator() const noexcept { return phase_; }

    // Converts an absolute musical tick boundary to the first sample offset
    // at or after it, relative to the current transport state. Saturates when
    // the requested distance cannot be represented.
    std::uint64_t samples_until_tick(std::uint64_t absolute_tick) const noexcept {
        if (absolute_tick <= tick_position_) return 0;
        const std::uint64_t delta = absolute_tick - tick_position_;
        const std::uint64_t scale = denominator();
        if (delta > std::numeric_limits<std::uint64_t>::max() / scale)
            return std::numeric_limits<std::uint64_t>::max();
        const std::uint64_t required = delta * scale - phase_;
        const std::uint64_t numerator = ticks_per_minute_numerator();
        return required / numerator + (required % numerator != 0 ? 1u : 0u);
    }
    std::uint16_t tempo() const noexcept { return bpm_; }
    std::uint32_t sample_rate() const noexcept { return sample_rate_; }

    // Number of whole samples until the next tick boundary. The result is
    // suitable for splitting a render block before dispatching tick events.
    std::uint64_t samples_until_next_tick() const noexcept {
        const std::uint64_t numerator = ticks_per_minute_numerator();
        const std::uint64_t remaining = denominator() - phase_;
        return (remaining + numerator - 1) / numerator;
    }

    // Advances by frames and returns the number of whole ticks crossed.
    // Large requests are chunked to keep intermediate multiplication bounded.
    std::uint64_t advance(std::size_t frames) noexcept {
        if (!running_ || frames == 0) return 0;
        const std::uint64_t before = tick_position_;
        const std::uint64_t numerator = ticks_per_minute_numerator();
        constexpr std::size_t kChunk = 4096;
        while (frames != 0) {
            const std::size_t chunk = std::min(frames, kChunk);
            const std::uint64_t accumulated =
                phase_ + static_cast<std::uint64_t>(chunk) * numerator;
            const std::uint64_t ticks = accumulated / denominator();
            phase_ = accumulated % denominator();
            if (ticks > std::numeric_limits<std::uint64_t>::max() - tick_position_)
                tick_position_ = std::numeric_limits<std::uint64_t>::max();
            else
                tick_position_ += ticks;
            frames -= chunk;
        }
        return tick_position_ - before;
    }

private:
    std::uint64_t ticks_per_minute_numerator() const noexcept {
        return static_cast<std::uint64_t>(bpm_) * kPpq;
    }

    std::uint64_t denominator() const noexcept {
        return static_cast<std::uint64_t>(sample_rate_) * 60u;
    }

    std::uint32_t sample_rate_ = 48000;
    std::uint16_t bpm_ = 120;
    std::uint64_t tick_position_ = 0;
    std::uint64_t phase_ = 0;
    bool running_ = false;
};

} // namespace nexus
