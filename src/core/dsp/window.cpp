#include "core/dsp/window.hpp"

#include <cmath>
#include <numbers>
#include <numeric>

namespace specan {
namespace {

std::vector<double> cosine_terms(WindowType type) {
    switch (type) {
    case WindowType::rectangular:
        return {1.0};
    case WindowType::hann:
        return {0.5, 0.5};
    case WindowType::blackman_harris:
        return {0.35875, 0.48829, 0.14128, 0.01168};
    case WindowType::flat_top:
        return {0.21557895, 0.41663158, 0.277263158, 0.083578947, 0.006947368};
    }
    return {1.0};
}

} // namespace

std::vector<double> make_window(WindowType type, std::size_t size) {
    const std::vector<double> terms = cosine_terms(type);
    const double step = 2.0 * std::numbers::pi / static_cast<double>(size);

    std::vector<double> window(size);
    for (std::size_t n = 0; n < size; ++n) {
        double sign = 1.0;
        for (std::size_t k = 0; k < terms.size(); ++k) {
            window[n] += sign * terms[k] * std::cos(step * static_cast<double>(k * n));
            sign = -sign;
        }
    }
    return window;
}

double coherent_gain(const std::vector<double>& window) {
    return std::accumulate(window.begin(), window.end(), 0.0);
}

double noise_bandwidth(const std::vector<double>& window) {
    const double energy = std::inner_product(window.begin(), window.end(), window.begin(), 0.0);
    const double gain = coherent_gain(window);
    return static_cast<double>(window.size()) * energy / (gain * gain);
}

std::size_t main_lobe_half_width(WindowType type) {
    return cosine_terms(type).size();
}

} // namespace specan
