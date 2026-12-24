#include "core/dsp/kernels.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

#if defined(SPECAN_MULTIARCH)
#define SPECAN_KERNEL __attribute__((target_clones("arch=haswell", "default")))
#else
#define SPECAN_KERNEL
#endif

namespace specan::kernels {
namespace {

// Keeps log10 finite for bins that hold no power at all, such as those of a disconnected input.
constexpr float MIN_POWER = 1e-20F;

} // namespace

SPECAN_KERNEL
void apply_window(std::span<const IqSample> samples, std::span<const float> window,
                  std::span<std::complex<float>> out) {
    assert(window.size() == samples.size() * 2 && out.size() == samples.size());

    const auto* in = reinterpret_cast<const std::int8_t*>(samples.data());
    const float* coefficients = window.data();
    auto* result = reinterpret_cast<float*>(out.data());
    const std::size_t count = window.size();

    for (std::size_t n = 0; n < count; ++n) {
        result[n] = static_cast<float>(in[n]) * coefficients[n];
    }
}

SPECAN_KERNEL
void add_power(std::span<const std::complex<float>> spectrum, std::span<float> power) {
    assert(spectrum.size() == power.size());

    const auto* in = reinterpret_cast<const float*>(spectrum.data());
    float* sum = power.data();
    const std::size_t count = power.size();

    for (std::size_t n = 0; n < count; ++n) {
        sum[n] += in[2 * n] * in[2 * n] + in[2 * n + 1] * in[2 * n + 1];
    }
}

SPECAN_KERNEL
void max_power(std::span<const std::complex<float>> spectrum, std::span<float> power) {
    assert(spectrum.size() == power.size());

    const auto* in = reinterpret_cast<const float*>(spectrum.data());
    float* peak = power.data();
    const std::size_t count = power.size();

    for (std::size_t n = 0; n < count; ++n) {
        const float value = in[2 * n] * in[2 * n] + in[2 * n + 1] * in[2 * n + 1];
        peak[n] = peak[n] > value ? peak[n] : value;
    }
}

SPECAN_KERNEL
void scale(std::span<const float> in, float factor, std::span<float> out) {
    assert(in.size() == out.size());

    const float* source = in.data();
    float* result = out.data();
    const std::size_t count = in.size();

    for (std::size_t n = 0; n < count; ++n) {
        result[n] = source[n] * factor;
    }
}

SPECAN_KERNEL
void raise_to_max(std::span<const float> in, std::span<float> inout) {
    assert(in.size() == inout.size());

    const float* source = in.data();
    float* held = inout.data();
    const std::size_t count = in.size();

    for (std::size_t n = 0; n < count; ++n) {
        held[n] = held[n] > source[n] ? held[n] : source[n];
    }
}

SPECAN_KERNEL
void lower_to_min(std::span<const float> in, std::span<float> inout) {
    assert(in.size() == inout.size());

    const float* source = in.data();
    float* held = inout.data();
    const std::size_t count = in.size();

    for (std::size_t n = 0; n < count; ++n) {
        held[n] = held[n] < source[n] ? held[n] : source[n];
    }
}

SPECAN_KERNEL
void blend(std::span<const float> in, float weight, std::span<float> inout) {
    assert(in.size() == inout.size());

    const float* source = in.data();
    float* average = inout.data();
    const std::size_t count = in.size();

    for (std::size_t n = 0; n < count; ++n) {
        average[n] += weight * (source[n] - average[n]);
    }
}

SPECAN_KERNEL
MinMax min_max(std::span<const float> values) {
    float low = std::numeric_limits<float>::max();
    float high = std::numeric_limits<float>::lowest();

    for (const float value : values) {
        low = low < value ? low : value;
        high = high > value ? high : value;
    }
    return {low, high};
}

SPECAN_KERNEL
int peak_magnitude(std::span<const IqSample> samples) {
    const auto* in = reinterpret_cast<const std::int8_t*>(samples.data());
    const std::size_t count = samples.size() * 2;

    std::int8_t low = 0;
    std::int8_t high = 0;
    for (std::size_t n = 0; n < count; ++n) {
        low = low < in[n] ? low : in[n];
        high = high > in[n] ? high : in[n];
    }
    return std::max(-static_cast<int>(low), static_cast<int>(high));
}

SPECAN_KERNEL
void to_decibels(std::span<const float> power, std::span<float> decibels) {
    assert(power.size() == decibels.size());

    const float* source = power.data();
    float* result = decibels.data();
    const std::size_t count = power.size();

    for (std::size_t n = 0; n < count; ++n) {
        const float value = source[n] > MIN_POWER ? source[n] : MIN_POWER;
        result[n] = 10.0F * std::log10(value);
    }
}

} // namespace specan::kernels
