#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace nexus {
class PlaylistModel {
public:
    static constexpr std::size_t kCapacity = 32;
    struct Clip {
        std::uint16_t start = 0;
        std::uint16_t length = 2;
        std::uint8_t track = 0;
        std::uint8_t kind = 0;
        std::uint32_t id = 0;
        bool active = false;
    };

    PlaylistModel() noexcept {
        create(0, 0, 2, 0);
        create(3, 1, 2, 1);
        create(6, 2, 2, 0);
        selected_ = 0;
    }

    bool create(std::uint16_t start, std::uint8_t track,
                std::uint16_t length = 2, std::uint8_t kind = 0) noexcept {
        if (track >= 6 || kind > 1 || length == 0) return false;
        for (std::size_t i = 0; i < clips_.size(); ++i) {
            if (!clips_[i].active) {
                Clip& c = clips_[i];
                c.start = static_cast<std::uint16_t>(std::min<unsigned>(start, 15));
                c.length = static_cast<std::uint16_t>(std::min<unsigned>(length, 16u-c.start));
                c.track = track; c.kind = kind; c.id = next_id_++; c.active = true;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    bool select_at(std::uint16_t bar, std::uint8_t track) noexcept {
        for (std::size_t i = 0; i < clips_.size(); ++i) {
            const Clip& c = clips_[i];
            if (c.active && c.track == track && bar >= c.start && bar < c.start+c.length) {
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        selected_ = -1;
        return false;
    }

    bool move_selected(int bars, int tracks) noexcept {
        Clip* c = selected();
        if (!c) return false;
        const int start = std::clamp(static_cast<int>(c->start)+bars, 0, 16-static_cast<int>(c->length));
        const int track = std::clamp(static_cast<int>(c->track)+tracks, 0, 5);
        c->start = static_cast<std::uint16_t>(start);
        c->track = static_cast<std::uint8_t>(track);
        return true;
    }

    bool resize_selected(int bars) noexcept {
        Clip* c = selected();
        if (!c) return false;
        c->length = static_cast<std::uint16_t>(std::clamp(static_cast<int>(c->length)+bars, 1, 16-static_cast<int>(c->start)));
        return true;
    }

    bool erase_selected() noexcept {
        Clip* c = selected();
        if (!c) return false;
        c->active = false;
        selected_ = -1;
        return true;
    }

    bool duplicate_selected() noexcept {
        const Clip* original = selected();
        if (!original) return false;
        const Clip copy = *original;
        return create(static_cast<std::uint16_t>(std::min<int>(15, copy.start+copy.length)),
                      copy.track, copy.length, copy.kind);
    }

    void export_state(std::array<Clip, kCapacity>& out) const noexcept { out = clips_; }
    bool import_state(const std::array<Clip, kCapacity>& in) noexcept {
        std::uint32_t max_id = 0;
        for (const Clip& c : in) if (c.active) {
            if (c.track >= 6 || c.kind > 1 || c.length == 0 ||
                c.start >= 16 || c.length > 16-c.start || c.id == 0) return false;
            max_id = std::max(max_id, c.id);
        }
        clips_ = in;
        selected_ = -1;
        next_id_ = max_id == UINT32_MAX ? 1 : max_id + 1;
        return true;
    }

    const Clip* at(std::size_t index) const noexcept {
        return index < clips_.size() && clips_[index].active ? &clips_[index] : nullptr;
    }
    Clip* selected() noexcept {
        return selected_ >= 0 ? &clips_[static_cast<std::size_t>(selected_)] : nullptr;
    }
    const Clip* selected() const noexcept {
        return selected_ >= 0 ? &clips_[static_cast<std::size_t>(selected_)] : nullptr;
    }
    int selected_index() const noexcept { return selected_; }
    std::size_t active_count() const noexcept {
        std::size_t n=0; for (const Clip& c: clips_) if (c.active) ++n; return n;
    }

private:
    std::array<Clip, kCapacity> clips_{};
    int selected_ = -1;
    std::uint32_t next_id_ = 1;
};
} // namespace nexus
