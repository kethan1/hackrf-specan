#pragma once

#include <cmath>
#include <cstddef>
#include <numbers>
#include <random>
#include <vector>

#include "core/dsp/iq_sample.hpp"

namespace specan::test {

// `cycles_per_sample` is the frequency as a fraction of the sample rate.
inline std::vector<IqSample> tone(std::size_t count, double cycles_per_sample, double amplitude) {
    std::vector<IqSample> samples(count);
    for (std::size_t n = 0; n < count; ++n) {
        const double phase = 2.0 * std::numbers::pi * cycles_per_sample * static_cast<double>(n);
        samples[n] = {static_cast<std::int8_t>(std::lround(amplitude * std::cos(phase))),
                      static_cast<std::int8_t>(std::lround(amplitude * std::sin(phase)))};
    }
    return samples;
}

inline std::vector<IqSample> noise(std::size_t count, double deviation, unsigned seed = 1) {
    std::mt19937 engine(seed);
    std::normal_distribution<double> distribution(0.0, deviation);

    std::vector<IqSample> samples(count);
    for (IqSample& sample : samples) {
        sample = {static_cast<std::int8_t>(std::lround(distribution(engine))),
                  static_cast<std::int8_t>(std::lround(distribution(engine)))};
    }
    return samples;
}

inline double decibels(double power) {
    return 10.0 * std::log10(power);
}

} // namespace specan::test
