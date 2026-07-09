#pragma once

#include "fengchi/common/market_data.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <new>
#include <type_traits>

namespace fengchi {

// Lock-free single-producer single-consumer ring buffer.
//
// - Capacity must be a power of two and >= 2.
// - One thread may call enqueue; a different thread may call try_dequeue.
// - All memory is pre-allocated; enqueue/dequeue do not allocate.
// - One slot is reserved to distinguish full from empty, so the effective
//   capacity is `Capacity - 1`.
template <typename T, std::size_t Capacity> class SpscRing {
    static_assert(std::has_single_bit(Capacity), "Capacity must be a power of two");
    static_assert(Capacity >= 2, "Capacity must be at least 2");

  public:
    using value_type                       = T;
    static constexpr std::size_t kCapacity = Capacity;
    static constexpr std::size_t kMask     = Capacity - 1;

    SpscRing() = default;

    // Non-copyable, non-movable: the ring owns in-flight objects and the
    // producer/consumer threads are pinned to its address.
    SpscRing(const SpscRing&)            = delete;
    SpscRing& operator=(const SpscRing&) = delete;
    SpscRing(SpscRing&&)                 = delete;
    SpscRing& operator=(SpscRing&&)      = delete;

    // Try to enqueue an item. Returns false if the ring is full.
    [[nodiscard]] bool enqueue(const T& item) {
        const std::size_t h    = head_.load(std::memory_order_relaxed);
        const std::size_t t    = tail_.load(std::memory_order_acquire);
        const std::size_t next = (h + 1) & kMask;
        if (next == t) {
            return false; // full
        }
        buffer_[h & kMask] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    // Try to dequeue an item. Returns false if the ring is empty.
    [[nodiscard]] bool try_dequeue(T& item) {
        const std::size_t t = tail_.load(std::memory_order_relaxed);
        const std::size_t h = head_.load(std::memory_order_acquire);
        if (t == h) {
            return false; // empty
        }
        item = std::move(buffer_[t & kMask]);
        tail_.store((t + 1) & kMask, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool empty() const noexcept {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    [[nodiscard]] bool full() const noexcept {
        const std::size_t h = head_.load(std::memory_order_acquire);
        const std::size_t t = tail_.load(std::memory_order_acquire);
        return ((h + 1) & kMask) == t;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        const std::size_t h = head_.load(std::memory_order_acquire);
        const std::size_t t = tail_.load(std::memory_order_acquire);
        return (h - t) & kMask;
    }

    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return kCapacity; }

    [[nodiscard]] static constexpr std::size_t effective_capacity() noexcept { return kCapacity - 1; }

  private:
    alignas(64) std::array<T, Capacity> buffer_;

    // Written only by the producer, read by both producer and consumer.
    alignas(64) std::atomic<std::size_t> head_{0};

    // Written only by the consumer, read by both producer and consumer.
    alignas(64) std::atomic<std::size_t> tail_{0};
};

} // namespace fengchi
