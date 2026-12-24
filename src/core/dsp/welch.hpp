#pragma once

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

#include "core/dsp/fft.hpp"
#include "core/dsp/iq_sample.hpp"
#include "core/dsp/window.hpp"

namespace specan {

enum class Detector {
    average,
    peak,
};

// Estimates a power spectrum from half-overlapped FFT segments (Welch's method).
class WelchEstimator {
  public:
    WelchEstimator(std::size_t fft_size, WindowType window, Detector detector);

    // Adds every whole segment in `samples`, without their DC offset, which would look like a
    // carrier at the center frequency. Returns where the next segment starts.
    std::size_t accumulate(std::span<const IqSample> samples);

    // The raw estimate, in FFT order. Multiplied by scale(), a full-scale tone has power 1.
    [[nodiscard]] std::span<const float> power() const noexcept {
        return power_;
    }
    [[nodiscard]] float scale() const noexcept;

    [[nodiscard]] std::size_t segments() const noexcept {
        return segments_;
    }
    [[nodiscard]] std::size_t hop() const noexcept {
        return fft_.size() / 2;
    }

    void reset() noexcept;

  private:
    void remove_offset(std::complex<float> offset) noexcept;

    Fft fft_;
    std::vector<float> window_;
    // The transform of the window, from DC to the last bin that is not zero.
    std::vector<float> window_spectrum_;
    std::vector<float> power_;
    Detector detector_;
    float tone_scale_;
    std::size_t segments_ = 0;
};

} // namespace specan
