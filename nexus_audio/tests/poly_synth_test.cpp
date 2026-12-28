#include "nexus/poly_synth.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>

using Event = nexus::PatternScheduler::Event;
using EventType = nexus::PatternScheduler::EventType;

int main() {
    nexus::PolySynth synth(48000);
    nexus::PatternScheduler::EventBuffer events;
    events.count = 1;
    events.events[0] = Event{0, EventType::note_on, 2, 69, 127, 10, 20};

    assert(synth.render(events, 256));
    assert(synth.active_voice_count() == 1);
    const float* track2 = synth.track_buffer(2);
    assert(track2 != nullptr);
    bool audible = false;
    for (std::size_t i = 0; i < 256; ++i)
        if (std::fabs(track2[i]) > 0.0001f) audible = true;
    assert(audible);
    for (std::size_t track = 0; track < 128; ++track) {
        if (track == 2) continue;
        const float* data = synth.track_buffer(track);
        for (std::size_t i = 0; i < 256; ++i) assert(data[i] == 0.0f);
    }

    // Note-off is matched by track + clip + note identity and releases smoothly.
    events.count = 1;
    events.events[0] = Event{0, EventType::note_off, 2, 69, 0, 10, 20};
    assert(synth.render(events, 256));
    assert(synth.active_voice_count() == 1);
    events.count = 0;
    for (int block = 0; block < 16; ++block)
        assert(synth.render(events, 256));
    assert(synth.active_voice_count() == 0);

    // Independent note IDs can overlap on the same pitch.
    events.count = 2;
    events.events[0] = Event{0, EventType::note_on, 0, 60, 100, 1, 1};
    events.events[1] = Event{0, EventType::note_on, 0, 60, 90, 1, 2};
    assert(synth.render(events, 64));
    assert(synth.active_voice_count() == 2);

    // Fixed polyphony: the 65th simultaneous note steals the oldest voice.
    synth.reset();
    events.count = 65;
    for (std::size_t i = 0; i < events.count; ++i)
        events.events[i] = Event{0, EventType::note_on, 0,
            static_cast<std::uint8_t>(48 + (i % 48)), 100, 3,
            static_cast<std::uint32_t>(i + 1)};
    assert(synth.render(events, 64));
    assert(synth.active_voice_count() == nexus::PolySynth::kMaxVoices);

    // Invalid block size, overflow and out-of-block events fail closed.
    assert(!synth.render(events, 0));
    events.overflow = true;
    assert(!synth.render(events, 64));
    events.overflow = false;
    events.count = 1;
    events.events[0] = Event{64, EventType::note_on, 0, 60, 100, 1, 1};
    assert(!synth.render(events, 64));

    synth.reset();
    assert(synth.active_voice_count() == 0);
    return 0;
}
