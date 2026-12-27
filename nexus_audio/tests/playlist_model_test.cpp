#include "nexus/playlist_model.hpp"
#include <cassert>

int main() {
    nexus::PlaylistModel p;
    assert(p.active_count() == 3);
    assert(p.select_at(3, 1));
    const auto* selected = p.selected();
    assert(selected && selected->kind == 1);
    assert(p.move_selected(2, 1));
    selected = p.selected();
    assert(selected && selected->start == 5 && selected->track == 2);
    assert(p.resize_selected(2));
    assert(p.selected()->length == 4);
    assert(p.duplicate_selected());
    assert(p.active_count() == 4);
    assert(p.selected()->start == 9 && p.selected()->track == 2);
    assert(p.erase_selected());
    assert(p.active_count() == 3);
    assert(!p.erase_selected());
    assert(p.create(15, 5, 8, 0));
    assert(p.selected()->start == 15 && p.selected()->length == 1);
    assert(!p.create(0, 6, 1, 0));
    return 0;
}
