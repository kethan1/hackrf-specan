#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace specan {

// Hands the newest value from one writer thread to one reader thread. Neither ever waits, and
// values that the reader is too slow for are skipped.
template <typename T> class TripleBuffer {
  public:
    // Writer: holds some earlier value until it is overwritten.
    [[nodiscard]] T& back() noexcept {
        return slots_[back_];
    }
    // Writer: makes the contents of back() the newest value.
    void publish() noexcept {
        back_ = middle_.exchange(back_ | FRESH, std::memory_order_acq_rel) & INDEX;
    }

    // Reader: the value of the last successful update().
    [[nodiscard]] const T& front() const noexcept {
        return slots_[front_];
    }
    // Reader: moves on to the newest value. Returns false if there is none since the last call.
    bool update() noexcept {
        if ((middle_.load(std::memory_order_relaxed) & FRESH) == 0) {
            return false;
        }
        front_ = middle_.exchange(front_, std::memory_order_acq_rel) & INDEX;
        return true;
    }

  private:
    static constexpr std::uint8_t INDEX = 0b011;
    static constexpr std::uint8_t FRESH = 0b100;

    std::array<T, 3> slots_{};
    std::uint8_t back_ = 0;
    std::uint8_t front_ = 1;
    std::atomic<std::uint8_t> middle_ = 2;
};

} // namespace specan
