#pragma once

#include <chrono>
#include <cmath>
#include <filesystem>
#include <memory>
#include <vector>

#include "recording/recorder.hpp"

namespace specan::test {

inline const SpectrumConsumer::TimePoint RECORDING_START{std::chrono::hours(5)};

inline std::shared_ptr<const SpectrumLayout> small_layout(double start_hz = 100e6) {
    return std::make_shared<const SpectrumLayout>(
        SpectrumLayout{.bin_width_hz = 1e6,
                       .bin_count = 20,
                       .carrier_half_width = 2,
                       .bands = {{.start_hz = start_hz, .first_bin = 0, .bin_count = 20}}});
}

// Sweep number n, 100 ms after the one before, has a level of -n dB in every bin.
inline void record_sweeps(recording::Recorder& recorder, int first, int count) {
    for (int n = first; n < first + count; ++n) {
        const auto time = RECORDING_START + n * std::chrono::milliseconds(100);
        const std::vector<float> half(10, std::pow(10.0F, static_cast<float>(-n) / 10.0F));
        recorder.update(0, half);
        recorder.update(10, half);
        recorder.end_sweep(time);
        recorder.flush(time);
    }
}

inline void make_recording(const std::filesystem::path& path, int sweeps) {
    recording::Recorder recorder(path);
    recorder.begin(small_layout());
    record_sweeps(recorder, 0, sweeps);
}

} // namespace specan::test
