#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace nexus {

// Single-producer/single-consumer queue. One slot is reserved to distinguish
// full from empty, so usable capacity is Capacity - 1. The producer and
// consumer must each be confined to one thread.
template <typename T, std::size_t Capacity>
class SpscQueue final {
    static_assert(Capacity >= 2, "SPSC queue capacity must be at least two");
    static_assert(std::is_trivially_copyable<T>::value,
                  "SPSC queue items must be trivially copyable");
    static_assert(std::atomic<std::size_t>::is_always_lock_free,
                  "Audio command queue requires lock-free size_t atomics");

public:
    bool try_push(const T& item) noexcept {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t next = increment(head);
        if (next == tail_.load(std::memory_order_acquire)) return false;
        storage_[head] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool try_pop(T& item) noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) return false;
        item = storage_[tail];
        tail_.store(increment(tail), std::memory_order_release);
        return true;
    }

    static constexpr std::size_t usable_capacity() noexcept {
        return Capacity - 1;
    }

private:
    static constexpr std::size_t increment(std::size_t index) noexcept {
        return (index + 1u) % Capacity;
    }

    std::array<T, Capacity> storage_{};
    alignas(64) std::atomic<std::size_t> head_{0};
    alignas(64) std::atomic<std::size_t> tail_{0};
};

} // namespace nexus
