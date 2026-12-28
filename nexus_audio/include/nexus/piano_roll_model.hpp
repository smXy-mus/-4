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
    };

    bool create(std::uint16_t start, std::uint8_t pitch,
                std::uint16_t length = 1, std::uint8_t velocity = 100) noexcept {
        if (pitch > 127 || length == 0) return false;
        const auto safe_start = static_cast<std::uint16_t>(
            std::min<unsigned>(start, kTimelineSteps - 1));
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            if (!notes_[i].active) {
                Note& n = notes_[i];
                n.start = safe_start;
                n.length = static_cast<std::uint16_t>(
                    std::min<unsigned>(length, kTimelineSteps - safe_start));
                n.pitch = pitch;
                n.velocity = velocity;
                n.id = next_id_++;
                n.active = true;
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }

    bool select_at(std::uint16_t step, std::uint8_t pitch) noexcept {
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            const Note& n = notes_[i];
            if (n.active && n.pitch == pitch && step >= n.start &&
                step < static_cast<unsigned>(n.start) + n.length) {
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        selected_ = -1;
        return false;
    }

    bool select_start(std::uint16_t step) noexcept {
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            if (notes_[i].active && notes_[i].start == step) {
                selected_ = static_cast<int>(i);
                return true;
            }
        }
        selected_ = -1;
        return false;
    }

    bool move_selected(int steps, int semitones) noexcept {
        Note* n = selected();
        if (!n) return false;
        const int start = std::clamp(static_cast<int>(n->start) + steps, 0,
            static_cast<int>(kTimelineSteps) - static_cast<int>(n->length));
        const int pitch = std::clamp(static_cast<int>(n->pitch) + semitones, 0, 127);
        n->start = static_cast<std::uint16_t>(start);
        n->pitch = static_cast<std::uint8_t>(pitch);
        return true;
    }

    bool resize_selected(int steps) noexcept {
        Note* n = selected();
        if (!n) return false;
        const int length = std::clamp(static_cast<int>(n->length) + steps, 1,
            static_cast<int>(kTimelineSteps) - static_cast<int>(n->start));
        n->length = static_cast<std::uint16_t>(length);
        return true;
    }

    bool transpose_selected(int semitones) noexcept {
        Note* n = selected();
        if (!n) return false;
        n->pitch = static_cast<std::uint8_t>(
            std::clamp(static_cast<int>(n->pitch) + semitones, 0, 127));
        return true;
    }

    bool set_velocity_selected(int velocity) noexcept {
        Note* n = selected();
        if (!n) return false;
        n->velocity = static_cast<std::uint8_t>(std::clamp(velocity, 1, 127));
        return true;
    }

    bool erase_selected() noexcept {
        Note* n = selected();
        if (!n) return false;
        n->active = false;
        selected_ = -1;
        return true;
    }

    bool duplicate_selected() noexcept {
        const Note* original = selected();
        if (!original) return false;
        const Note copy = *original;
        const auto next = static_cast<std::uint16_t>(std::min<int>(
            static_cast<int>(kTimelineSteps) - 1,
            static_cast<int>(copy.start) + copy.length));
        return create(next, copy.pitch, copy.length, copy.velocity);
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

    std::size_t active_count() const noexcept {
        std::size_t count = 0;
        for (const Note& n : notes_) if (n.active) ++count;
        return count;
    }

private:
    std::array<Note, kCapacity> notes_{};
    int selected_ = -1;
    std::uint32_t next_id_ = 1;
};
} // namespace nexus
