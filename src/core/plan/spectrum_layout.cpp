#include "core/plan/spectrum_layout.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace specan {

double SpectrumLayout::frequency_at(double bin) const noexcept {
    const auto above = std::ranges::upper_bound(
        bands, bin, {}, [](const Band& band) { return static_cast<double>(band.first_bin) - 0.5; });
    const Band& band = above == bands.begin() ? bands.front() : *std::prev(above);
    return band.start_hz + (bin - band.first_bin) * bin_width_hz;
}

std::uint32_t SpectrumLayout::bin_at(double frequency_hz) const noexcept {
    std::uint32_t nearest = 0;
    double smallest_error = std::numeric_limits<double>::max();

    for (const Band& band : bands) {
        const double offset = std::round((frequency_hz - band.start_hz) / bin_width_hz);
        const double index = std::clamp(offset, 0.0, double(band.bin_count - 1));
        const double error = std::abs(band.start_hz + index * bin_width_hz - frequency_hz);
        if (error < smallest_error) {
            smallest_error = error;
            nearest = band.first_bin + static_cast<std::uint32_t>(index);
        }
    }
    return nearest;
}

bool SpectrumLayout::covers_same_bands(const SpectrumLayout& other) const noexcept {
    const double tolerance = bin_width_hz + other.bin_width_hz;
    return std::ranges::equal(bands, other.bands, [&](const Band& a, const Band& b) {
        const double a_width = a.bin_count * bin_width_hz;
        const double b_width = b.bin_count * other.bin_width_hz;
        return std::abs(a.start_hz - b.start_hz) <= tolerance &&
               std::abs(a_width - b_width) <= tolerance;
    });
}

} // namespace specan
