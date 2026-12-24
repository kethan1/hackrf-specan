#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "core/plan/sweep_config.hpp"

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
    std::array<BinSlice, 2> slices;
    // The sweep bin at the center of the baseband, if it is used.
    std::optional<std::uint32_t> dc_bin;
};

// A contiguous stretch of spectrum. Frequencies refer to bin centers.
struct Band {
    double start_hz;
    std::uint32_t first_bin;
    std::uint32_t bin_count;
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

// Everything needed to run a sweep and to give each FFT bin a fixed index in its result.
struct SweepPlan {
    std::uint32_t fft_size;
    std::uint32_t bin_count;
    double bin_width_hz;
    std::uint32_t dwell_blocks;
    WindowType window;
    Detector detector;
    std::vector<Band> bands;
    std::vector<Tuning> tunings;

    // Set for a sweep; without it the radio streams at `center_hz`.
    std::optional<HopSequence> hops;
    std::uint64_t center_hz = 0;

    [[nodiscard]] bool is_realtime() const noexcept {
        return !hops.has_value();
    }
    [[nodiscard]] double sweep_seconds() const noexcept;
    [[nodiscard]] double frequency_at(double bin) const noexcept;
    // The bin nearest to a frequency, clamped to the closest band.
    [[nodiscard]] std::uint32_t bin_at(double frequency_hz) const noexcept;
    // Whether both plans cover the same spectrum, if only with different bins.
    [[nodiscard]] bool covers_same_bands(const SweepPlan& other) const noexcept;
};

// The width in Hz of the bins that a request for `bin_width_hz` leads to.
[[nodiscard]] double achievable_bin_width(double bin_width_hz, bool realtime);

[[nodiscard]] SweepPlan make_sweep_plan(const SweepConfig& config);

} // namespace specan
