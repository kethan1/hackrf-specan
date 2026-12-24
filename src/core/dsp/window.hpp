#pragma once

#include <cstddef>
#include <vector>

namespace specan {

enum class WindowType {
    rectangular,
    hann,
    blackman_harris,
    flat_top,
};

[[nodiscard]] std::vector<double> make_window(WindowType type, std::size_t size);

// Sum of the coefficients: the magnitude a unit tone has in its FFT bin.
[[nodiscard]] double coherent_gain(const std::vector<double>& window);

// Width in bins of the ideal filter that would pass the same noise power.
[[nodiscard]] double noise_bandwidth(const std::vector<double>& window);

// The bins on each side of a tone that it spreads into, including its own.
[[nodiscard]] std::size_t main_lobe_half_width(WindowType type);

} // namespace specan
