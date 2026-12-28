#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace nexus {
class PianoRollModel {
public:
    static constexpr std::size_t kCapacity = 256;
    static constexpr std::uint16_t kTimelineSteps = 256;

    struct Note {
        std::uint16_t start = 0;
        std::uint16_t length = 1;
        std::uint8_t pitch = 60;
        std::uint8_t velocity = 100;
        std::uint32_t id = 0;
        bool active = false;
        bool selected = false;
    };

    bool create(std::uint16_t start, std::uint8_t pitch,
                std::uint16_t length = 1, std::uint8_t velocity = 100) noexcept {
        if (pitch > 127 || length == 0) return false;
        const auto safe_start = static_cast<std::uint16_t>(
            std::min<unsigned>(start, kTimelineSteps - 1));
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            if (!notes_[i].active) {
                clear_selection();
                Note& n = notes_[i];
                n.start = safe_start;
                n.length = static_cast<std::uint16_t>(
                    std::min<unsigned>(length, kTimelineSteps - safe_start));
                n.pitch = pitch;
                n.velocity = static_cast<std::uint8_t>(std::clamp<int>(velocity, 1, 127));
                n.id = next_id_++;
                n.active = true;
                n.selected = true;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    bool select_at(std::uint16_t step, std::uint8_t pitch) noexcept {
        clear_selection();
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            Note& n = notes_[i];
            if (n.active && n.pitch == pitch && step >= n.start &&
                step < static_cast<unsigned>(n.start) + n.length) {
                n.selected = true;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    bool selected_at(std::uint16_t step, std::uint8_t pitch) const noexcept {
        for (const Note& n : notes_)
            if (n.active && n.selected && n.pitch == pitch && step >= n.start &&
                step < static_cast<unsigned>(n.start) + n.length) return true;
        return false;
    }

    bool toggle_selection_at(std::uint16_t step, std::uint8_t pitch) noexcept {
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            Note& n = notes_[i];
            if (!n.active || n.pitch != pitch || step < n.start ||
                step >= static_cast<unsigned>(n.start) + n.length) continue;
            n.selected = !n.selected;
            if (n.selected) selected_ = static_cast<int>(i);
            else if (selected_ == static_cast<int>(i)) choose_primary();
            return true;
        }
        return false;
    }

    std::size_t select_rectangle(std::uint16_t start_step, std::uint16_t end_step,
                                 std::uint8_t low_pitch, std::uint8_t high_pitch,
                                 bool additive = false) noexcept {
        if (!additive) clear_selection();
        const int begin = std::clamp(static_cast<int>(start_step), 0,
                                     static_cast<int>(kTimelineSteps));
        const int end = std::clamp(static_cast<int>(end_step), begin,
                                   static_cast<int>(kTimelineSteps));
        const int low = std::min<int>(low_pitch, high_pitch);
        const int high = std::max<int>(low_pitch, high_pitch);
        std::size_t count = 0;
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            Note& n = notes_[i];
            const int note_end = static_cast<int>(n.start) + n.length;
            if (n.active && n.pitch >= low && n.pitch <= high &&
                static_cast<int>(n.start) < end && note_end > begin) {
                n.selected = true;
                selected_ = static_cast<int>(i);
                ++count;
            }
        }
        return count;
    }

    bool select_start(std::uint16_t step) noexcept {
        clear_selection();
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            Note& n = notes_[i];
            if (n.active && n.start == step) {
                n.selected = true;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    void select_all() noexcept {
        clear_selection();
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            if (notes_[i].active) {
                notes_[i].selected = true;
                if (selected_ < 0) selected_ = static_cast<int>(i);
            }
        }
    }

    void clear_selection() noexcept {
        for (Note& n : notes_) n.selected = false;
        selected_ = -1;
    }

    bool move_selected(int steps, int semitones) noexcept {
        if (selected_count() == 0) return false;
        int min_start = static_cast<int>(kTimelineSteps);
        int max_end = 0;
        int min_pitch = 127;
        int max_pitch = 0;
        for (const Note& n : notes_) if (n.active && n.selected) {
            min_start = std::min(min_start, static_cast<int>(n.start));
            max_end = std::max(max_end, static_cast<int>(n.start) + n.length);
            min_pitch = std::min(min_pitch, static_cast<int>(n.pitch));
            max_pitch = std::max(max_pitch, static_cast<int>(n.pitch));
        }
        const int step_delta = std::clamp(steps, -min_start,
                                          static_cast<int>(kTimelineSteps) - max_end);
        const int pitch_delta = std::clamp(semitones, -min_pitch, 127 - max_pitch);
        for (Note& n : notes_) if (n.active && n.selected) {
            n.start = static_cast<std::uint16_t>(static_cast<int>(n.start) + step_delta);
            n.pitch = static_cast<std::uint8_t>(static_cast<int>(n.pitch) + pitch_delta);
        }
        return true;
    }

    bool resize_selected(int steps) noexcept {
        if (selected_count() == 0) return false;
        int min_delta = -static_cast<int>(kTimelineSteps);
        int max_delta = static_cast<int>(kTimelineSteps);
        for (const Note& n : notes_) if (n.active && n.selected) {
            min_delta = std::max(min_delta, 1 - static_cast<int>(n.length));
            max_delta = std::min(max_delta,
                static_cast<int>(kTimelineSteps) - static_cast<int>(n.start) - n.length);
        }
        const int delta = std::clamp(steps, min_delta, max_delta);
        for (Note& n : notes_) if (n.active && n.selected)
            n.length = static_cast<std::uint16_t>(static_cast<int>(n.length) + delta);
        return true;
    }

    bool transpose_selected(int semitones) noexcept {
        if (selected_count() == 0) return false;
        int min_pitch = 127, max_pitch = 0;
        for (const Note& n : notes_) if (n.active && n.selected) {
            min_pitch = std::min(min_pitch, static_cast<int>(n.pitch));
            max_pitch = std::max(max_pitch, static_cast<int>(n.pitch));
        }
        const int delta = std::clamp(semitones, -min_pitch, 127 - max_pitch);
        for (Note& n : notes_) if (n.active && n.selected)
            n.pitch = static_cast<std::uint8_t>(static_cast<int>(n.pitch) + delta);
        return true;
    }

    bool set_velocity_selected(int velocity) noexcept {
        if (selected_count() == 0) return false;
        const auto value = static_cast<std::uint8_t>(std::clamp(velocity, 1, 127));
        for (Note& n : notes_) if (n.active && n.selected) n.velocity = value;
        return true;
    }

    bool erase_selected() noexcept {
        if (selected_count() == 0) return false;
        for (Note& n : notes_) if (n.active && n.selected) {
            n.active = false;
            n.selected = false;
        }
        selected_ = -1;
        return true;
    }

    bool duplicate_selected() noexcept {
        std::array<Note, kCapacity> originals{};
        std::size_t count = 0, free_slots = 0;
        for (const Note& n : notes_) {
            if (n.active && n.selected) originals[count++] = n;
            if (!n.active) ++free_slots;
        }
        if (count == 0 || free_slots < count) return false;
        clear_selection();
        int last = -1;
        for (std::size_t c = 0; c < count; ++c) {
            for (std::size_t i = 0; i < notes_.size(); ++i) {
                if (notes_[i].active) continue;
                Note copy = originals[c];
                copy.start = static_cast<std::uint16_t>(std::min<int>(
                    static_cast<int>(kTimelineSteps) - 1,
                    static_cast<int>(copy.start) + copy.length));
                copy.length = static_cast<std::uint16_t>(std::min<int>(
                    copy.length, static_cast<int>(kTimelineSteps) - copy.start));
                copy.id = next_id_++;
                copy.active = true;
                copy.selected = true;
                notes_[i] = copy;
                last = static_cast<int>(i);
                break;
            }
        }
        selected_ = last;
        return true;
    }

    bool copy_selected(std::array<Note, kCapacity>& out, std::size_t& count) const noexcept {
        count = 0;
        for (const Note& n : notes_) if (n.active && n.selected) {
            Note copy = n;
            copy.selected = false;
            out[count++] = copy;
        }
        return count != 0;
    }

    bool paste_notes(const std::array<Note, kCapacity>& source, std::size_t count,
                     std::uint16_t target_start, std::uint8_t target_pitch) noexcept {
        if (count == 0 || count > kCapacity || target_pitch > 127) return false;
        std::size_t free_slots = 0;
        int min_start = static_cast<int>(kTimelineSteps), max_end = 0;
        int min_pitch = 127, max_pitch = 0;
        for (const Note& n : notes_) if (!n.active) ++free_slots;
        for (std::size_t i = 0; i < count; ++i) {
            const Note& n = source[i];
            if (!n.active || n.start >= kTimelineSteps || n.length == 0 ||
                n.length > kTimelineSteps - n.start || n.pitch > 127 ||
                n.velocity == 0 || n.velocity > 127) return false;
            min_start = std::min(min_start, static_cast<int>(n.start));
            max_end = std::max(max_end, static_cast<int>(n.start) + n.length);
            min_pitch = std::min(min_pitch, static_cast<int>(n.pitch));
            max_pitch = std::max(max_pitch, static_cast<int>(n.pitch));
        }
        if (free_slots < count) return false;
        const int start_delta = std::clamp<int>(static_cast<int>(target_start) - min_start,
            -min_start, static_cast<int>(kTimelineSteps) - max_end);
        const int pitch_delta = std::clamp<int>(static_cast<int>(target_pitch) - min_pitch,
                                                -min_pitch, 127 - max_pitch);
        clear_selection();
        std::size_t next = 0;
        for (Note& destination : notes_) if (!destination.active && next < count) {
            Note copy = source[next++];
            copy.start = static_cast<std::uint16_t>(static_cast<int>(copy.start) + start_delta);
            copy.pitch = static_cast<std::uint8_t>(static_cast<int>(copy.pitch) + pitch_delta);
            copy.id = next_id_++;
            copy.active = true;
            copy.selected = true;
            destination = copy;
            selected_ = static_cast<int>(&destination - notes_.data());
        }
        return next == count;
    }

    void export_state(std::array<Note, kCapacity>& out) const noexcept { out = notes_; }
    bool import_state(const std::array<Note, kCapacity>& in) noexcept {
        std::uint32_t max_id = 0;
        for (const Note& n : in) if (n.active) {
            if (n.start >= kTimelineSteps || n.length == 0 ||
                n.length > kTimelineSteps - n.start || n.pitch > 127 ||
                n.velocity == 0 || n.velocity > 127 || n.id == 0) return false;
            max_id = std::max(max_id, n.id);
        }
        notes_ = in;
        clear_selection();
        next_id_ = max_id == UINT32_MAX ? 1 : max_id + 1;
        return true;
    }

    const Note* at(std::size_t index) const noexcept {
        return index < notes_.size() && notes_[index].active ? &notes_[index] : nullptr;
    }
    Note* selected() noexcept {
        return selected_ >= 0 ? &notes_[static_cast<std::size_t>(selected_)] : nullptr;
    }
    const Note* selected() const noexcept {
        return selected_ >= 0 ? &notes_[static_cast<std::size_t>(selected_)] : nullptr;
    }
    int selected_index() const noexcept { return selected_; }

    std::size_t selected_count() const noexcept {
        std::size_t count = 0;
        for (const Note& n : notes_) if (n.active && n.selected) ++count;
        return count;
    }
    std::size_t active_count() const noexcept {
        std::size_t count = 0;
        for (const Note& n : notes_) if (n.active) ++count;
        return count;
    }

private:
    void choose_primary() noexcept {
        selected_ = -1;
        for (std::size_t i = 0; i < notes_.size(); ++i)
            if (notes_[i].active && notes_[i].selected) {
                selected_ = static_cast<int>(i);
                break;
            }
    }

    std::array<Note, kCapacity> notes_{};
    int selected_ = -1;
    std::uint32_t next_id_ = 1;
};
} // namespace nexus
