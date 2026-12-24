#pragma once

#include <cstdint>
#include <vector>

#include "core/dsp/welch.hpp"
#include "core/dsp/window.hpp"

namespace specan {

struct FrequencyRange {
    std::uint64_t start_hz;
    std::uint64_t stop_hz;

    friend bool operator==(const FrequencyRange&, const FrequencyRange&) = default;
};

enum class SweepStyle {
    // Skips the center of the baseband with its flicker noise, at 10 MHz per tuning.
    clean,
    // Uses the whole filter passband, at 15 MHz per tuning.
    fast,
};

struct SweepConfig {
    std::vector<FrequencyRange> ranges{{2'000'000'000, 2'700'000'000}};
    double bin_width_hz = 50'000;
    std::uint32_t dwell_blocks = 1;
    WindowType window = WindowType::hann;
    Detector detector = Detector::average;
    SweepStyle style = SweepStyle::clean;
    // Stays on one frequency, without gaps in time, when a single range fits in the passband.
    bool prefer_realtime = true;
    // Places the tuner differently in every other sweep, which is what a SpurFilter relies on.
    bool reject_spurs = false;

    friend bool operator==(const SweepConfig&, const SweepConfig&) = default;
};

} // namespace specan
