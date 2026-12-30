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
                std::size_t frames,
                const float* const* sample_inputs=nullptr) noexcept {
        const bool contiguous = has_expected_clock_ && clock.running() &&
            expected_clock_.running() &&
            clock.position_ticks() == expected_clock_.position_ticks() &&
            clock.phase_numerator() == expected_clock_.phase_numerator() &&
            clock.tempo() == expected_clock_.tempo() &&
            clock.sample_rate() == expected_clock_.sample_rate();
        if (!contiguous) synth_.reset();
        if (!PatternScheduler::collect(playlist, piano_roll, clock, frames,
                                       events_, !contiguous)) return false;
        if (!synth_.render(events_, frames)) return false;
        if(sample_inputs)for(std::size_t track=0;track<6;++track)
            if(sample_inputs[track]&&!synth_.add_track_audio(track,sample_inputs[track],frames))return false;
        if (!output_.render(synth_.inputs(), frames)) return false;
        expected_clock_ = clock;
        expected_clock_.advance(frames);
        has_expected_clock_ = true;
        return true;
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
    bool set_instrument(std::size_t track,PolySynth::Instrument instrument) noexcept {
        return synth_.set_instrument(track,instrument);
    }
    PolySynth::Instrument instrument(std::size_t track) const noexcept {
        return synth_.instrument(track);
    }
    bool set_synth_parameters(std::size_t track,PolySynth::Parameters parameters) noexcept {return synth_.set_parameters(track,parameters);}
    PolySynth::Parameters synth_parameters(std::size_t track) const noexcept {return synth_.parameters(track);}
    void reset_instrument() noexcept { synth_.reset(); }

private:
    PatternScheduler::EventBuffer events_{};
    TransportClock expected_clock_{};
    bool has_expected_clock_ = false;
    PolySynth synth_;
    AudioOutputPipeline output_;
};

} // namespace nexus
