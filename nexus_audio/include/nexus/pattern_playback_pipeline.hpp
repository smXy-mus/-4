#pragma once

#include "nexus/audio_output_pipeline.hpp"
#include "nexus/pattern_scheduler.hpp"
#include "nexus/poly_synth.hpp"

#include <cstddef>
#include <cstdint>

namespace nexus {

// Host-testable end-to-end software path:
// Playlist/Piano Roll -> sample-offset events -> poly synth -> mixer output.
// The caller owns immutable model snapshots and the routed mixer workspace.
class PatternPlaybackPipeline final {
public:
    PatternPlaybackPipeline(AudioEngine& engine,
                            AudioEngine::RoutedWorkspace& workspace,
                            std::uint32_t sample_rate = 48000) noexcept
        : synth_(sample_rate), output_(engine, workspace) {}

    bool render(const PlaylistModel& playlist,
                const PianoRollModel& piano_roll,
                const TransportClock& clock,
                std::size_t frames) noexcept {
        if (!PatternScheduler::collect(playlist, piano_roll, clock, frames, events_))
            return false;
        if (!synth_.render(events_, frames)) return false;
        return output_.render(synth_.inputs(), frames);
    }

    const float* data() const noexcept { return output_.data(); }
    std::size_t frames() const noexcept { return output_.frames(); }
    static constexpr std::size_t channels() noexcept {
        return AudioOutputPipeline::channels();
    }
    std::size_t active_voices() const noexcept {
        return synth_.active_voice_count();
    }
    const PatternScheduler::EventBuffer& last_events() const noexcept {
        return events_;
    }
    void reset_instrument() noexcept { synth_.reset(); }

private:
    PatternScheduler::EventBuffer events_{};
    PolySynth synth_;
    AudioOutputPipeline output_;
};

} // namespace nexus
