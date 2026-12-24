#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "core/plan/sweep_plan.hpp"
#include "specan/core/dsp/welch.hpp"
#include "specan/core/spectrum/spectrum_consumer.hpp"

namespace specan {

struct AcquisitionStats {
    std::uint64_t sweeps = 0;
    std::uint64_t missed_tunings = 0;
    std::uint64_t invalid_blocks = 0;
    // The largest |I| or |Q| seen, out of 128.
    int peak_magnitude = 0;
};

// Turns the raw transfers of one plan into spectrum updates.
class SpectrumAssembler {
  public:
    SpectrumAssembler(std::shared_ptr<const SweepPlan> plan, SpectrumConsumer& consumer);

    void consume(std::span<const std::byte> transfer, SpectrumConsumer::TimePoint arrival);

    // The counts since the last call.
    [[nodiscard]] AcquisitionStats take_stats() noexcept;

  private:
    void consume_sweep(std::span<const std::byte> transfer);
    void consume_stream(std::span<const IqSample> samples);

    [[nodiscard]] std::optional<std::size_t> find_tuning(std::uint64_t frequency_hz) const;
    void resynchronize(std::size_t tuning);
    void finish_tuning();
    void advance();

    std::shared_ptr<const SweepPlan> plan_;
    SpectrumConsumer& consumer_;
    WelchEstimator welch_;
    std::size_t segments_per_update_;

    SpectrumConsumer::TimePoint arrival_;
    std::size_t tuning_ = 0;
    std::uint32_t blocks_ = 0;
    std::vector<IqSample> pending_;
    std::vector<float> scratch_;
    AcquisitionStats stats_;
};

} // namespace specan
