#include "core/dsp/welch.hpp"

#include <algorithm>

#include "core/dsp/kernels.hpp"

namespace specan {
namespace {

constexpr double FULL_SCALE = 128.0;

} // namespace

WelchEstimator::WelchEstimator(std::size_t fft_size, WindowType window, Detector detector)
    : fft_(fft_size), power_(fft_size), detector_(detector) {
    const std::vector<double> coefficients = make_window(window, fft_size);

    window_.reserve(2 * fft_size);
    for (const double coefficient : coefficients) {
        window_.insert(window_.end(), 2, static_cast<float>(coefficient));
    }

    const double tone_magnitude = FULL_SCALE * coherent_gain(coefficients);
    tone_scale_ = static_cast<float>(1.0 / (tone_magnitude * tone_magnitude));
}

std::size_t WelchEstimator::accumulate(std::span<const IqSample> samples) {
    std::size_t offset = 0;

    for (; offset + fft_.size() <= samples.size(); offset += hop()) {
        kernels::apply_window(samples.subspan(offset, fft_.size()), window_, fft_.input());
        fft_.execute();

        if (detector_ == Detector::average) {
            kernels::add_power(fft_.output(), power_);
        } else {
            kernels::max_power(fft_.output(), power_);
        }
        ++segments_;
    }
    return offset;
}

float WelchEstimator::scale() const noexcept {
    if (detector_ == Detector::peak || segments_ == 0) {
        return tone_scale_;
    }
    return tone_scale_ / static_cast<float>(segments_);
}

void WelchEstimator::reset() noexcept {
    std::ranges::fill(power_, 0.0F);
    segments_ = 0;
}

} // namespace specan
