#include "nexus/pattern_scheduler.hpp"

#include <cassert>
#include <cstdint>

int main() {
    nexus::PlaylistModel playlist;
    nexus::PianoRollModel piano;
    nexus::TransportClock clock(48000, 120);
    nexus::PatternScheduler::EventBuffer events;

    // The constructor's second clip is a pattern at bar 3, track 1.
    const std::uint64_t pattern_start = 3u * nexus::PatternScheduler::kTicksPerBar;
    assert(piano.create(0, 60, 1, 100));

    clock.set_position_ticks(pattern_start - 1);
    clock.start();
    assert(nexus::PatternScheduler::collect(playlist, piano, clock, 256, events));
    assert(events.count == 1);
    assert(events.events[0].type == nexus::PatternScheduler::EventType::note_on);
    assert(events.events[0].frame_offset == 25);
    assert(events.events[0].track == 1);
    assert(events.events[0].pitch == 60);
    assert(events.events[0].velocity == 100);

    // Starting playback while the note is already in progress restores the
    // note-on at offset zero and schedules its note-off at the exact sample.
    clock.set_position_ticks(pattern_start + 230);
    assert(nexus::PatternScheduler::collect(playlist, piano, clock, 250, events));
    assert(events.count == 1);
    assert(events.events[0].type == nexus::PatternScheduler::EventType::note_on);
    assert(events.events[0].frame_offset == 0);
    clock.advance(250);
    assert(nexus::PatternScheduler::collect(playlist, piano, clock, 256, events));
    assert(events.count == 1);
    assert(events.events[0].type == nexus::PatternScheduler::EventType::note_off);
    assert(events.events[0].frame_offset == 0);

    // A muted pattern clip emits no events.
    assert(playlist.select_at(3, 1));
    assert(playlist.toggle_mute_selected());
    clock.set_position_ticks(pattern_start);
    assert(nexus::PatternScheduler::collect(playlist, piano, clock, 256, events));
    assert(events.count == 0);

    // Stopped transport never schedules events; invalid blocks are rejected.
    clock.stop();
    assert(nexus::PatternScheduler::collect(playlist, piano, clock, 256, events));
    assert(events.count == 0);
    assert(!nexus::PatternScheduler::collect(playlist, piano, clock, 0, events));
    assert(!nexus::PatternScheduler::collect(playlist, piano, clock, 257, events));

    // Event ordering puts note-offs before note-ons at a shared sample offset.
    nexus::PlaylistModel second_playlist;
    nexus::PianoRollModel second_piano;
    assert(second_piano.create(0, 64, 1, 90));
    assert(second_piano.create(1, 64, 1, 80));
    clock.start();
    clock.set_position_ticks(pattern_start + 240);
    assert(nexus::PatternScheduler::collect(second_playlist, second_piano, clock, 256, events));
    assert(events.count == 2);
    assert(events.events[0].frame_offset == 0);
    assert(events.events[0].type == nexus::PatternScheduler::EventType::note_off);
    assert(events.events[1].frame_offset == 0);
    assert(events.events[1].type == nexus::PatternScheduler::EventType::note_on);

    return 0;
}
