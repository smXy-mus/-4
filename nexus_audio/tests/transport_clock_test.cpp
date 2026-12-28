#include "nexus/transport_clock.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>

int main() {
    nexus::TransportClock clock(48000, 120);
    assert(!clock.running());
    assert(clock.position_ticks() == 0);
    assert(clock.samples_until_next_tick() == 25);

    // Stopped transport does not advance.
    assert(clock.advance(48000) == 0);
    assert(clock.position_ticks() == 0);

    clock.start();
    assert(clock.advance(24000) == 960); // exactly one quarter note
    assert(clock.position_ticks() == 960);
    assert(clock.samples_until_next_tick() == 25);

    // A render block may end between tick boundaries without losing phase.
    assert(clock.advance(24) == 0);
    assert(clock.samples_until_next_tick() == 1);
    assert(clock.advance(1) == 1);
    assert(clock.position_ticks() == 961);

    // Tempo changes retain fractional tick phase; sample-rate changes reset it.
    assert(clock.set_tempo(123));
    const auto before = clock.position_ticks();
    clock.advance(48000);
    assert(clock.position_ticks() - before == 1968);
    assert(!clock.set_tempo(0));
    assert(!clock.set_tempo(401));
    assert(clock.tempo() == 123);

    assert(!clock.set_sample_rate(0));
    assert(clock.set_sample_rate(44100));
    assert(clock.sample_rate() == 44100);
    assert(clock.samples_until_next_tick() > 0);

    // Stop freezes position; restart continues from the same tick.
    clock.stop();
    const auto stopped_at = clock.position_ticks();
    assert(clock.advance(44100) == 0);
    assert(clock.position_ticks() == stopped_at);
    clock.start();
    assert(clock.advance(44100) == 1968);

    // Arbitrary block sizes accumulate exactly over one minute at 123 BPM.
    nexus::TransportClock exact(48000, 123);
    exact.start();
    for (int i = 0; i < 60; ++i) exact.advance(48000);
    assert(exact.position_ticks() == 123u * nexus::TransportClock::kPpq);

    // Seeking resets sub-tick phase and does not change run state.
    exact.set_position_ticks(7777);
    assert(exact.running());
    assert(exact.position_ticks() == 7777);
    assert(exact.samples_until_next_tick() == 25);

    return 0;
}
