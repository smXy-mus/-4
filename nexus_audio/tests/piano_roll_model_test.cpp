#include "nexus/piano_roll_model.hpp"
#include <cassert>

int main() {
    nexus::PianoRollModel piano;
    assert(piano.active_count() == 0);
    assert(piano.create(4, 72, 2, 96));
    assert(piano.active_count() == 1);
    assert(piano.selected() && piano.selected()->start == 4);
    assert(piano.selected()->pitch == 72 && piano.selected()->velocity == 96);

    assert(piano.select_at(5, 72));
    assert(piano.move_selected(3, -2));
    assert(piano.selected()->start == 7 && piano.selected()->pitch == 70);
    assert(piano.resize_selected(2));
    assert(piano.selected()->length == 4);
    assert(piano.set_velocity_selected(140));
    assert(piano.selected()->velocity == 127);
    assert(piano.select_start(7));
    assert(piano.selected()->start == 7 && piano.selected()->velocity == 127);
    assert(piano.duplicate_selected());
    assert(piano.active_count() == 2);
    assert(piano.selected()->start == 11);
    assert(piano.selected()->pitch == 70 && piano.selected()->length == 4);
    assert(piano.erase_selected());
    assert(piano.active_count() == 1);

    assert(piano.create(255, 127, 8, 0));
    assert(piano.selected()->start == 255);
    assert(piano.selected()->length == 1);
    assert(piano.selected()->velocity == 0);
    assert(piano.transpose_selected(20));
    assert(piano.selected()->pitch == 127);
    assert(piano.move_selected(4, -127));
    assert(piano.selected()->start == 255 && piano.selected()->pitch == 0);
    assert(!piano.create(0, 128, 1, 100));
    assert(!piano.create(0, 60, 0, 100));
    return 0;
}
