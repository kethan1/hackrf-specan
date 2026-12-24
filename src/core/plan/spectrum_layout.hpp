#pragma once

#include <cstdint>
#include <vector>

namespace specan {

// A contiguous stretch of spectrum. Frequencies refer to bin centers.
struct Band {
    double start_hz;
    std::uint32_t first_bin;
    std::uint32_t bin_count;
};

// The bins of a spectrum and what they stand for, whether it was just received or recorded.
struct SpectrumLayout {
    double bin_width_hz = 0.0;
    std::uint32_t bin_count = 0;
    // The bins on each side of a carrier that it spreads into, including its own.
    std::uint32_t carrier_half_width = 1;
    std::vector<Band> bands;

    [[nodiscard]] double frequency_at(double bin) const noexcept;
    // The bin nearest to a frequency, clamped to the closest band.
    [[nodiscard]] std::uint32_t bin_at(double frequency_hz) const noexcept;
    // Whether both cover the same spectrum, if only with different bins.
    [[nodiscard]] bool covers_same_bands(const SpectrumLayout& other) const noexcept;
};

} // namespace specan
