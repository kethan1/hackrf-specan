#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "core/plan/spectrum_layout.hpp"

namespace specan {

// Removes carriers that the HackRF produces by itself.
//
// Spurs of the synthesizer move when the tuner does. With SweepConfig::reject_spurs, every other
// sweep places the tuner differently, so a narrow peak that the other sweeps lack is a spur. Wider
// bursts are kept even if they only show up once. Harmonics of the 20 MHz clock do not move, but
// their frequencies are known.
class SpurFilter {
  public:
    explicit SpurFilter(const SpectrumLayout& layout);

    // The result stays valid until the next call.
    [[nodiscard]] std::span<const float> apply(std::uint32_t first_bin,
                                               std::span<const float> power);
    void end_sweep() noexcept;

  private:
    void remove_moving_peaks(std::span<const float> reference) noexcept;
    void remove_clock_harmonics(std::uint32_t first_bin) noexcept;

    std::uint32_t carrier_half_width_;
    std::vector<std::uint32_t> clock_bins_;
    // The average of the sweeps with each placement of the tuner.
    std::array<std::vector<float>, 2> averages_;
    std::size_t placement_ = 0;
    std::vector<float> result_;
};

} // namespace specan
