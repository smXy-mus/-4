#pragma once
#include <array>
#include <cstddef>

namespace nexus {

// Fixed-capacity snapshot history. push() truncates the redo branch.
// T must be copy-assignable; no heap allocation occurs in push/undo/redo.
template <typename T, std::size_t Capacity>
class FixedHistory {
    static_assert(Capacity >= 2, "History needs at least two slots");
public:
    bool push(const T& value) noexcept {
        if (count_ == 0) {
            entries_[0] = value;
            count_ = 1;
            cursor_ = 0;
            return true;
        }
        if (cursor_ + 1 < count_) count_ = cursor_ + 1;
        if (count_ == Capacity) {
            for (std::size_t i = 1; i < count_; ++i) entries_[i - 1] = entries_[i];
            --count_;
            if (cursor_ > 0) --cursor_;
        }
        entries_[count_] = value;
        cursor_ = count_;
        ++count_;
        return true;
    }

    bool undo(T& out) noexcept {
        if (!can_undo()) return false;
        out = entries_[--cursor_];
        return true;
    }

    bool redo(T& out) noexcept {
        if (!can_redo()) return false;
        out = entries_[++cursor_];
        return true;
    }

    bool can_undo() const noexcept { return count_ > 0 && cursor_ > 0; }
    bool can_redo() const noexcept { return count_ > 0 && cursor_ + 1 < count_; }
    std::size_t size() const noexcept { return count_; }
    std::size_t cursor() const noexcept { return cursor_; }

private:
    std::array<T, Capacity> entries_{};
    std::size_t count_ = 0;
    std::size_t cursor_ = 0;
};

} // namespace nexus
