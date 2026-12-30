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
        bool selected = false;
        bool muted = false;
        std::uint32_t source_offset_frames = 0;
    };

    PlaylistModel() noexcept {
        create(0, 0, 2, 0);
        create(3, 1, 2, 1);
        create(6, 2, 2, 0);
        selected_ = 0;
        clips_[0].selected = true;
    }

    bool create(std::uint16_t start, std::uint8_t track,
                std::uint16_t length = 2, std::uint8_t kind = 0) noexcept {
        if (track >= 6 || kind > 1 || length == 0) return false;
        for (std::size_t i = 0; i < clips_.size(); ++i) {
            if (!clips_[i].active) {
                clear_selection();
                Clip& c = clips_[i];
                c.start = static_cast<std::uint16_t>(std::min<unsigned>(start, 15));
                c.length = static_cast<std::uint16_t>(std::min<unsigned>(length, 16u-c.start));
                c.track = track; c.kind = kind; c.id = next_id_++; c.active = true; c.selected = true; c.muted = false; c.source_offset_frames=0;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    bool select_at(std::uint16_t bar, std::uint8_t track) noexcept {
        clear_selection();
        for (std::size_t i = 0; i < clips_.size(); ++i) {
            const Clip& c = clips_[i];
            if (c.active && c.track == track && bar >= c.start && bar < c.start+c.length) {
                clips_[i].selected = true;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    bool selected_at(std::uint16_t bar, std::uint8_t track) const noexcept {
        for (const Clip& clip : clips_)
            if (clip.active && clip.selected && clip.track == track &&
                bar >= clip.start && bar < static_cast<unsigned>(clip.start) + clip.length)
                return true;
        return false;
    }

    bool toggle_selection_at(std::uint16_t bar, std::uint8_t track) noexcept {
        for (std::size_t i = 0; i < clips_.size(); ++i) {
            Clip& c = clips_[i];
            if (!c.active || c.track != track || bar < c.start ||
                bar >= static_cast<unsigned>(c.start) + c.length) continue;
            c.selected = !c.selected;
            if (c.selected) selected_ = static_cast<int>(i);
            else if (selected_ == static_cast<int>(i)) choose_primary();
            return true;
        }
        return false;
    }

    std::size_t select_rectangle(std::uint16_t first_bar, std::uint16_t end_bar,
                                 std::uint8_t first_track, std::uint8_t last_track,
                                 bool additive = false) noexcept {
        if (!additive) clear_selection();
        const int begin = std::clamp<int>(first_bar, 0, 16);
        const int end = std::clamp<int>(end_bar, begin, 16);
        const int top = std::min<int>(first_track, last_track);
        const int bottom = std::max<int>(first_track, last_track);
        std::size_t count = 0;
        for (std::size_t i = 0; i < clips_.size(); ++i) {
            Clip& c = clips_[i];
            if (c.active && c.track >= top && c.track <= bottom &&
                static_cast<int>(c.start) < end &&
                static_cast<int>(c.start) + c.length > begin) {
                c.selected = true;
                selected_ = static_cast<int>(i);
                ++count;
            }
        }
        return count;
    }

    void select_all() noexcept {
        clear_selection();
        for (std::size_t i = 0; i < clips_.size(); ++i) if (clips_[i].active) {
            clips_[i].selected = true;
            if (selected_ < 0) selected_ = static_cast<int>(i);
        }
    }

    void clear_selection() noexcept {
        for (Clip& c : clips_) c.selected = false;
        selected_ = -1;
    }

    bool move_selected(int bars, int tracks) noexcept {
        if (selected_count() == 0) return false;
        int min_start = 16, max_end = 0, min_track = 5, max_track = 0;
        for (const Clip& c : clips_) if (c.active && c.selected) {
            min_start = std::min(min_start, static_cast<int>(c.start));
            max_end = std::max(max_end, static_cast<int>(c.start) + c.length);
            min_track = std::min(min_track, static_cast<int>(c.track));
            max_track = std::max(max_track, static_cast<int>(c.track));
        }
        const int bar_delta = std::clamp(bars, -min_start, 16 - max_end);
        const int track_delta = std::clamp(tracks, -min_track, 5 - max_track);
        for (Clip& c : clips_) if (c.active && c.selected) {
            c.start = static_cast<std::uint16_t>(static_cast<int>(c.start) + bar_delta);
            c.track = static_cast<std::uint8_t>(static_cast<int>(c.track) + track_delta);
        }
        return true;
    }

    bool trim_selected_left(int bars,std::uint32_t source_frames_per_bar) noexcept {
        if(selected_count()==0||source_frames_per_bar==0)return false;
        int minimum_delta=-15,maximum_delta=15;
        for(const Clip& clip:clips_)if(clip.active&&clip.selected){
            minimum_delta=std::max(minimum_delta,-static_cast<int>(clip.start));
            maximum_delta=std::min(maximum_delta,static_cast<int>(clip.length)-1);
            if(source_frames_per_bar>0){
                const std::uint64_t maxForward=static_cast<std::uint64_t>(UINT32_MAX-clip.source_offset_frames)/source_frames_per_bar;
                maximum_delta=std::min(maximum_delta,static_cast<int>(std::min<std::uint64_t>(maxForward,15)));
            }
            const std::uint64_t maxBackward=clip.source_offset_frames/source_frames_per_bar;
            minimum_delta=std::max(minimum_delta,-static_cast<int>(std::min<std::uint64_t>(maxBackward,15)));
        }
        const int delta=std::clamp(bars,minimum_delta,maximum_delta);
        if(delta==0)return false;
        for(Clip& clip:clips_)if(clip.active&&clip.selected){
            clip.start=static_cast<std::uint16_t>(static_cast<int>(clip.start)+delta);
            clip.length=static_cast<std::uint16_t>(static_cast<int>(clip.length)-delta);
            const std::int64_t offset=static_cast<std::int64_t>(clip.source_offset_frames)+
                static_cast<std::int64_t>(delta)*source_frames_per_bar;
            clip.source_offset_frames=static_cast<std::uint32_t>(std::max<std::int64_t>(0,offset));
        }
        return true;
    }

    bool resize_selected(int bars) noexcept {
        if (selected_count() == 0) return false;
        int min_delta = -15, max_delta = 16;
        for (const Clip& c : clips_) if (c.active && c.selected) {
            min_delta = std::max(min_delta, 1 - static_cast<int>(c.length));
            max_delta = std::min(max_delta, 16 - static_cast<int>(c.start) - c.length);
        }
        const int delta = std::clamp(bars, min_delta, max_delta);
        for (Clip& c : clips_) if (c.active && c.selected)
            c.length = static_cast<std::uint16_t>(static_cast<int>(c.length) + delta);
        return true;
    }

    // Split every selected clip crossing the requested bar. The operation is
    // transactional: capacity is checked before any clip is modified.
    bool slice_selected_at(std::uint16_t bar) noexcept {
        std::size_t split_count = 0, free_count = 0;
        for (const Clip& clip : clips_) {
            if (!clip.active) ++free_count;
            else if (clip.selected && bar > clip.start &&
                     bar < static_cast<unsigned>(clip.start) + clip.length) ++split_count;
        }
        if (split_count == 0 || free_count < split_count) return false;
        std::array<Clip, kCapacity> right_halves{};
        std::size_t next = 0;
        for (Clip& clip : clips_) if (clip.active && clip.selected &&
            bar > clip.start && bar < static_cast<unsigned>(clip.start) + clip.length) {
            Clip right = clip;
            const auto old_end = static_cast<unsigned>(clip.start) + clip.length;
            clip.length = static_cast<std::uint16_t>(bar - clip.start);
            right.start = bar;
            right.length = static_cast<std::uint16_t>(old_end - bar);
            right.id = next_id_++;
            right.selected = true;
            right_halves[next++] = right;
        }
        // Preserve the pre-existing selection, including selected clips that did not cross the cut.
        for (std::size_t n = 0; n < split_count; ++n) {
            for (std::size_t i = 0; i < clips_.size(); ++i) if (!clips_[i].active) {
                clips_[i] = right_halves[n];
                clips_[i].active = true;
                clips_[i].selected = true;
                break;
            }
        }
        choose_primary();
        return true;
    }

    bool toggle_mute_selected() noexcept {
        bool any = false, all_muted = true;
        for (const Clip& clip : clips_) if (clip.active && clip.selected) {
            any = true;
            all_muted = all_muted && clip.muted;
        }
        if (!any) return false;
        const bool next_muted = !all_muted;
        for (Clip& clip : clips_) if (clip.active && clip.selected) clip.muted = next_muted;
        return true;
    }

    bool erase_selected() noexcept {
        if (selected_count() == 0) return false;
        for (Clip& c : clips_) if (c.active && c.selected) {
            c.active = false;
            c.selected = false;
        }
        selected_ = -1;
        return true;
    }

    bool duplicate_selected() noexcept {
        std::array<Clip, kCapacity> originals{};
        std::size_t count = 0, free_slots = 0;
        for (const Clip& c : clips_) {
            if (c.active && c.selected) originals[count++] = c;
            if (!c.active) ++free_slots;
        }
        if (count == 0 || free_slots < count) return false;
        clear_selection();
        int last = -1;
        for (std::size_t n = 0; n < count; ++n) {
            for (std::size_t i = 0; i < clips_.size(); ++i) if (!clips_[i].active) {
                Clip copy = originals[n];
                copy.start = static_cast<std::uint16_t>(std::min<int>(
                    15, static_cast<int>(copy.start) + copy.length));
                copy.length = static_cast<std::uint16_t>(
                    std::min<int>(copy.length, 16 - copy.start));
                if(copy.kind!=0)copy.id = next_id_++;
                copy.active = true;
                copy.selected = true;
                clips_[i] = copy;
                last = static_cast<int>(i);
                break;
            }
        }
        selected_ = last;
        return true;
    }

    bool copy_selected(std::array<Clip, kCapacity>& out, std::size_t& count) const noexcept {
        count = 0;
        for (const Clip& c : clips_) if (c.active && c.selected) {
            Clip copy = c;
            copy.selected = false;
            out[count++] = copy;
        }
        return count != 0;
    }

    bool paste_clips(const std::array<Clip, kCapacity>& source, std::size_t count,
                     std::uint16_t target_start, std::uint8_t target_track) noexcept {
        if (count == 0 || count > kCapacity || target_track >= 6) return false;
        std::size_t free_slots = 0;
        int min_start = 16, max_end = 0, min_track = 5, max_track = 0;
        for (const Clip& c : clips_) if (!c.active) ++free_slots;
        for (std::size_t i = 0; i < count; ++i) {
            const Clip& c = source[i];
            if (!c.active || c.start >= 16 || c.length == 0 ||
                c.length > 16 - c.start || c.track >= 6 || c.kind > 1) return false;
            min_start = std::min(min_start, static_cast<int>(c.start));
            max_end = std::max(max_end, static_cast<int>(c.start) + c.length);
            min_track = std::min(min_track, static_cast<int>(c.track));
            max_track = std::max(max_track, static_cast<int>(c.track));
        }
        if (free_slots < count) return false;
        const int start_delta = std::clamp<int>(static_cast<int>(target_start) - min_start,
                                                -min_start, 16 - max_end);
        const int track_delta = std::clamp<int>(static_cast<int>(target_track) - min_track,
                                                -min_track, 5 - max_track);
        clear_selection();
        std::size_t next = 0;
        for (Clip& destination : clips_) if (!destination.active && next < count) {
            Clip copy = source[next++];
            copy.start = static_cast<std::uint16_t>(static_cast<int>(copy.start) + start_delta);
            copy.track = static_cast<std::uint8_t>(static_cast<int>(copy.track) + track_delta);
            if(copy.kind!=0)copy.id = next_id_++;
            copy.active = true;
            copy.selected = true;
            destination = copy;
            selected_ = static_cast<int>(&destination - clips_.data());
        }
        return next == count;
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
        for (Clip& clip : clips_) clip.selected = false;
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
    std::size_t selected_count() const noexcept {
        std::size_t n = 0;
        for (const Clip& c : clips_) if (c.active && c.selected) ++n;
        return n;
    }

    std::size_t active_count() const noexcept {
        std::size_t n=0; for (const Clip& c: clips_) if (c.active) ++n; return n;
    }

private:
    void choose_primary() noexcept {
        selected_ = -1;
        for (std::size_t i = 0; i < clips_.size(); ++i)
            if (clips_[i].active && clips_[i].selected) {
                selected_ = static_cast<int>(i);
                break;
            }
    }
    std::array<Clip, kCapacity> clips_{};
    int selected_ = -1;
    std::uint32_t next_id_ = 1;
};
} // namespace nexus
