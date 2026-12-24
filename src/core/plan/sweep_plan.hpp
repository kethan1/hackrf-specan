#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "core/plan/sweep_config.hpp"
#include "specan/core/spectrum/spectrum_layout.hpp"

namespace specan {

// Where a run of FFT bins belongs in the sweep.
struct BinSlice {
    std::uint32_t fft_bin = 0;
    std::uint32_t first_bin = 0;
    std::uint32_t count = 0;
};

struct Tuning {
    // The frequency the firmware reports in the header of each block.
    std::uint64_t frequency_hz = 0;
    // Empty if the tuner only passes by on its way to the next band.
    std::vector<BinSlice> slices;
    // Whether every band has been covered once more after this tuning.
    bool completes_sweep = false;
};

// The arguments of the firmware's sweep request.
struct HopSequence {
    struct Range {
        std::uint16_t start_mhz;
        std::uint16_t stop_mhz;
    };

    std::vector<Range> ranges;
    std::uint32_t step_width_hz;
    std::uint32_t lo_offset_hz;
    bool interleaved;
};

class PlanError : public std::invalid_argument {
  public:
    using std::invalid_argument::invalid_argument;
};

// Everything needed to receive a spectrum and to give each FFT bin a fixed index in it.
struct SweepPlan : SpectrumLayout {
    std::uint32_t fft_size = 0;
    std::uint32_t dwell_blocks = 1;
    WindowType window = WindowType::hann;
    Detector detector = Detector::average;
    std::vector<Tuning> tunings;

    // Set for a sweep; without it the radio streams at `center_hz`.
    std::optional<HopSequence> hops;
    std::uint64_t center_hz = 0;

    [[nodiscard]] bool is_realtime() const noexcept {
        return !hops.has_value();
    }
    [[nodiscard]] double sweep_seconds() const noexcept;
};

[[nodiscard]] SweepPlan make_sweep_plan(const SweepConfig& config);

} // namespace specan
