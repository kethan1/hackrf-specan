#pragma once

#include <complex>
#include <cstddef>
#include <cstdint>
#include <span>

#include "core/dsp/iq_sample.hpp"

// The inner loops of the signal path. They live in one translation unit so that they alone are
// built with relaxed floating-point rules and dispatched to the best instruction set at run time.
namespace specan::kernels {

struct MinMax {
    float min;
    float max;
};

// `window` holds one coefficient per component, i.e. each value twice.
void apply_window(std::span<const IqSample> samples, std::span<const float> window,
                  std::span<std::complex<float>> out);

[[nodiscard]] std::complex<float> mean(std::span<const IqSample> samples);

void add_power(std::span<const std::complex<float>> spectrum, std::span<float> power);
void max_power(std::span<const std::complex<float>> spectrum, std::span<float> power);

void scale(std::span<const float> in, float factor, std::span<float> out);

// These accumulate powers. An accumulator of exactly zero counts as empty.
void raise_to_max(std::span<const float> in, std::span<float> inout);
void lower_to_min(std::span<const float> in, std::span<float> inout);
void blend(std::span<const float> in, float weight, std::span<float> inout);

[[nodiscard]] MinMax min_max(std::span<const float> values);
[[nodiscard]] std::uint8_t max_level(std::span<const std::uint8_t> levels);
[[nodiscard]] int peak_magnitude(std::span<const IqSample> samples);

void to_decibels(std::span<const float> power, std::span<float> decibels);

// Packs decibels into a byte: 255 is 0 dB, and each step below is half a decibel.
void to_levels(std::span<const float> power, std::span<std::uint8_t> levels);

} // namespace specan::kernels
