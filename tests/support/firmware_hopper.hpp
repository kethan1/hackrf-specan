#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/plan/sweep_plan.hpp"

namespace specan::test {

// Reproduces the order in which sweep_mode() in the HackRF firmware visits its frequencies.
class FirmwareHopper {
  public:
    explicit FirmwareHopper(const HopSequence& hops) : hops_(hops), frequency_hz_(start_of(0)) {}

    std::uint64_t next() {
        const std::uint64_t current = frequency_hz_;
        const bool range_is_done =
            frequency_hz_ + hops_.step_width_hz >= hops_.ranges[range_].stop_mhz * MHZ;

        if (hops_.interleaved && odd_) {
            frequency_hz_ += hops_.step_width_hz / 4;
        } else if (range_is_done) {
            range_ = (range_ + 1) % hops_.ranges.size();
            frequency_hz_ = start_of(range_);
        } else {
            frequency_hz_ += hops_.interleaved ? 3 * hops_.step_width_hz / 4 : hops_.step_width_hz;
        }
        odd_ = !odd_;
        return current;
    }

  private:
    static constexpr std::uint64_t MHZ = 1'000'000;

    [[nodiscard]] std::uint64_t start_of(std::size_t range) const {
        return hops_.ranges[range].start_mhz * MHZ;
    }

    HopSequence hops_;
    std::size_t range_ = 0;
    std::uint64_t frequency_hz_;
    bool odd_ = true;
};

} // namespace specan::test
