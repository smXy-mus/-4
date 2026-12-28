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
    assert(piano.selected()->velocity == 1);
    assert(piano.transpose_selected(20));
    assert(piano.selected()->pitch == 127);
    assert(piano.move_selected(4, -127));
    assert(piano.selected()->start == 255 && piano.selected()->pitch == 0);
    assert(!piano.create(0, 128, 1, 100));
    assert(!piano.create(0, 60, 0, 100));

    nexus::PianoRollModel multi;
    assert(multi.create(2, 60, 2, 80));
    assert(multi.create(5, 64, 3, 90));
    assert(multi.selected_count() == 1);
    assert(multi.toggle_selection_at(2, 60));
    assert(multi.selected_count() == 2);
    assert(multi.move_selected(1, 2));
    assert(multi.at(0)->start == 3 && multi.at(0)->pitch == 62);
    assert(multi.at(1)->start == 6 && multi.at(1)->pitch == 66);
    assert(multi.resize_selected(1));
    assert(multi.at(0)->length == 3 && multi.at(1)->length == 4);
    assert(multi.transpose_selected(-1));
    assert(multi.at(0)->pitch == 61 && multi.at(1)->pitch == 65);
    assert(multi.set_velocity_selected(64));
    assert(multi.at(0)->velocity == 64 && multi.at(1)->velocity == 64);
    assert(multi.select_rectangle(2, 10, 60, 66));
    assert(multi.selected_count() == 2);
    assert(multi.duplicate_selected());
    assert(multi.active_count() == 4 && multi.selected_count() == 2);
    assert(multi.erase_selected());
    assert(multi.active_count() == 2);
    multi.select_all();
    assert(multi.selected_count() == 2);
    assert(multi.erase_selected());
    assert(multi.active_count() == 0);

    // Every note produced by the editor must survive model serialization.
    std::array<nexus::PianoRollModel::Note, nexus::PianoRollModel::kCapacity> saved{};
    piano.export_state(saved);
    nexus::PianoRollModel restored;
    assert(restored.import_state(saved));
    assert(restored.active_count() == piano.active_count());
    assert(restored.at(1) && restored.at(1)->velocity == 1);

    // A corrupted zero-velocity note must be rejected transactionally.
    auto invalid = saved;
    invalid[1].velocity = 0;
    assert(!restored.import_state(invalid));
    assert(restored.at(1) && restored.at(1)->velocity == 1);

    nexus::PianoRollModel clipboard_source;
    assert(clipboard_source.create(3, 60, 2, 90));
    assert(clipboard_source.create(7, 65, 3, 70));
    clipboard_source.select_all();
    std::array<nexus::PianoRollModel::Note, nexus::PianoRollModel::kCapacity> note_buffer{};
    std::size_t note_count = 0;
    assert(clipboard_source.copy_selected(note_buffer, note_count) && note_count == 2);
    nexus::PianoRollModel clipboard_target;
    assert(clipboard_target.paste_notes(note_buffer, note_count, 20, 72));
    assert(clipboard_target.selected_count() == 2);
    assert(clipboard_target.at(0)->start == 20 && clipboard_target.at(0)->pitch == 72);
    assert(clipboard_target.at(1)->start == 24 && clipboard_target.at(1)->pitch == 77);
    assert(clipboard_target.at(0)->velocity == 90 && clipboard_target.at(1)->velocity == 70);
    auto invalid_notes = note_buffer;\n    invalid_notes[0].velocity = 0;\n    assert(!clipboard_target.paste_notes(invalid_notes, note_count, 0, 60));
    return 0;
}
