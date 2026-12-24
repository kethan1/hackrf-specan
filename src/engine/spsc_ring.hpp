#pragma once

#include <atomic>
#include <bit>
#include <cstddef>
#include <memory>

namespace specan {

// A bounded, wait-free queue between one producer and one consumer thread. Elements are written and
// read in place, so that large ones are neither copied nor allocated.
template <typename T> class SpscRing {
  public:
    // The capacity is rounded up to a power of two.
    explicit SpscRing(std::size_t capacity)
        : mask_(std::bit_ceil(capacity) - 1), slots_(std::make_unique<T[]>(mask_ + 1)) {}

    // Producer: fills the next slot with `write(slot)`, or returns false if the ring is full.
    template <typename Write> bool try_push(Write&& write) {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        if (head - tail_.load(std::memory_order_acquire) > mask_) {
            return false;
        }
        write(slots_[head & mask_]);
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    // Consumer: the oldest element, valid until pop(), or null if the ring is empty.
    [[nodiscard]] const T* front() const noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        return tail == head_.load(std::memory_order_acquire) ? nullptr : &slots_[tail & mask_];
    }

    // Consumer: releases the element returned by front().
    void pop() noexcept {
        tail_.store(tail_.load(std::memory_order_relaxed) + 1, std::memory_order_release);
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return mask_ + 1;
    }

  private:
    static constexpr std::size_t CACHE_LINE = 64;

    std::size_t mask_;
    std::unique_ptr<T[]> slots_;
    alignas(CACHE_LINE) std::atomic<std::size_t> head_ = 0;
    alignas(CACHE_LINE) std::atomic<std::size_t> tail_ = 0;
};

} // namespace specan
