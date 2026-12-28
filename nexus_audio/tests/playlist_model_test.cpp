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
    nexus::PlaylistModel multi;
    assert(multi.active_count() == 3);
    assert(multi.select_rectangle(0, 5, 0, 1) == 2);
    assert(multi.selected_count() == 2);
    assert(multi.move_selected(2, 1));
    assert(multi.at(0)->start == 2 && multi.at(0)->track == 1);
    assert(multi.at(1)->start == 5 && multi.at(1)->track == 2);
    assert(multi.resize_selected(2));
    assert(multi.at(0)->length == 4 && multi.at(1)->length == 4);
    assert(multi.duplicate_selected());
    assert(multi.active_count() == 5 && multi.selected_count() == 2);
    assert(multi.at(3)->start == 6 && multi.at(3)->track == 1);
    assert(multi.at(4)->start == 9 && multi.at(4)->track == 2);
    assert(multi.erase_selected());
    assert(multi.active_count() == 3 && multi.selected_count() == 0);
    assert(multi.select_rectangle(6, 7, 2, 2) == 2);
    assert(multi.selected_at(6, 2));
    assert(multi.toggle_selection_at(6, 2));
    assert(multi.selected_count() == 1);
    assert(multi.toggle_selection_at(6, 2));
    assert(multi.selected_count() == 2);
    assert(multi.select_rectangle(2, 3, 1, 1, true) == 1);
    assert(multi.selected_count() == 3);

    nexus::PlaylistModel bounds;
    bounds.select_all();
    assert(bounds.erase_selected());
    assert(bounds.create(14, 4, 2, 0));
    assert(bounds.create(15, 5, 1, 1));
    bounds.select_all();
    assert(bounds.move_selected(-100, -100));
    assert(bounds.at(0)->start == 0 && bounds.at(0)->track == 0);
    assert(bounds.at(1)->start == 1 && bounds.at(1)->track == 1);
    assert(bounds.resize_selected(100));
    assert(bounds.at(0)->length == 16 && bounds.at(1)->length == 15);

    nexus::PlaylistModel clipboard_source;
    clipboard_source.select_rectangle(0, 5, 0, 1);
    std::array<nexus::PlaylistModel::Clip, nexus::PlaylistModel::kCapacity> clip_buffer{};
    std::size_t clip_count = 0;
    assert(clipboard_source.copy_selected(clip_buffer, clip_count) && clip_count == 2);
    nexus::PlaylistModel clipboard_target;
    assert(clipboard_target.paste_clips(clip_buffer, clip_count, 8, 3));
    assert(clipboard_target.selected_count() == 2);
    assert(clipboard_target.at(3)->start == 8 && clipboard_target.at(3)->track == 3);
    assert(clipboard_target.at(4)->start == 11 && clipboard_target.at(4)->track == 4);
    auto invalid_clips = clip_buffer;\n    invalid_clips[0].length = 0;\n    assert(!clipboard_target.paste_clips(invalid_clips, clip_count, 0, 0));
    return 0;
}
