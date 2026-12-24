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

    std::ranges::copy(coefficients, fft_.input().begin());
    fft_.execute();
    for (const std::complex<float> value : fft_.output().first(main_lobe_half_width(window))) {
        window_spectrum_.push_back(value.real());
    }

    const double tone_magnitude = FULL_SCALE * coherent_gain(coefficients);
    tone_scale_ = static_cast<float>(1.0 / (tone_magnitude * tone_magnitude));
}

std::size_t WelchEstimator::accumulate(std::span<const IqSample> samples) {
    const std::complex<float> dc_offset = kernels::mean(samples);

    std::size_t offset = 0;
    for (; offset + fft_.size() <= samples.size(); offset += hop()) {
        kernels::apply_window(samples.subspan(offset, fft_.size()), window_, fft_.input());
        fft_.execute();
        remove_offset(dc_offset);

        if (detector_ == Detector::average) {
            kernels::add_power(fft_.output(), power_);
        } else {
            kernels::max_power(fft_.output(), power_);
        }
        ++segments_;
    }
    return offset;
}

// A constant offset is transformed into the spectrum of the window, which only has a few bins.
void WelchEstimator::remove_offset(std::complex<float> offset) noexcept {
    const std::span<std::complex<float>> spectrum = fft_.output();
    spectrum[0] -= offset * window_spectrum_[0];
    for (std::size_t bin = 1; bin < window_spectrum_.size(); ++bin) {
        spectrum[bin] -= offset * window_spectrum_[bin];
        spectrum[spectrum.size() - bin] -= offset * window_spectrum_[bin];
    }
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
