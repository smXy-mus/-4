#include "nexus/pattern_playback_pipeline.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>

int main() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::RoutedWorkspace workspace;
    nexus::PatternPlaybackPipeline playback(engine, workspace);
    nexus::PlaylistModel playlist;
    nexus::PianoRollModel piano;
    nexus::TransportClock clock(48000, 120);

    // Default Playlist has a pattern clip at bar 3, track 1.
    assert(playback.set_instrument(1,nexus::PolySynth::Instrument::fm_bell));
    assert(playback.instrument(1)==nexus::PolySynth::Instrument::fm_bell);
    assert(piano.create(0, 69, 1, 120));
    clock.set_position_ticks(3u * nexus::PatternScheduler::kTicksPerBar - 1);
    clock.start();
    assert(playback.render(playlist, piano, clock, 256));
    assert(playback.frames() == 256);
    assert(playback.channels() == 2);
    assert(playback.active_voices() == 1);

    const float* stereo = playback.data();
    bool audible = false;
    for (std::size_t i = 0; i < playback.frames() * 2; ++i)
        if (std::fabs(stereo[i]) > 0.00001f) audible = true;
    assert(audible);

    // A block without new events keeps the voice sounding until its scheduled
    // note-off; advancing the clock reaches the note boundary.
    clock.advance(256);
    assert(playback.render(playlist, piano, clock, 256));
    assert(playback.active_voices() == 1);

    // A seek into the middle of a note resets stale voices and restores the
    // currently active note exactly once at the new block start.
    clock.set_position_ticks(3u * nexus::PatternScheduler::kTicksPerBar + 100);
    assert(playback.render(playlist, piano, clock, 256));
    assert(playback.last_events().count == 1);
    assert(playback.last_events().events[0].type ==
           nexus::PatternScheduler::EventType::note_on);
    assert(playback.last_events().events[0].frame_offset == 0);
    assert(playback.active_voices() == 1);

    // Seeking to the note end clears stale voices and emits the matching off.
    clock.set_position_ticks(3u * nexus::PatternScheduler::kTicksPerBar + 240);
    assert(playback.render(playlist, piano, clock, 256));
    assert(playback.last_events().count == 1);
    assert(playback.last_events().events[0].type ==
           nexus::PatternScheduler::EventType::note_off);
    assert(playback.active_voices() == 0);

    // Decoded mono sample clips are mixed into their Playlist track before
    // insert processing and typed graph routing.
    playback.reset_instrument();
    clock.set_position_ticks(0);clock.start();
    std::array<float,256> sample{};sample.fill(0.125f);
    std::array<const float*,6> sampleInputs{};sampleInputs[2]=sample.data();
    assert(playback.render(playlist,piano,clock,256,sampleInputs.data()));
    const float* sampleOutput=playback.data();
    bool sampleAudible=false;
    for(std::size_t i=0;i<playback.frames()*2;++i)if(std::fabs(sampleOutput[i])>0.01f)sampleAudible=true;
    assert(sampleAudible);

    // Stopped transport produces silence after instrument reset.
    playback.reset_instrument();
    clock.stop();
    assert(playback.render(playlist, piano, clock, 256));
    assert(playback.active_voices() == 0);
    return 0;
}
