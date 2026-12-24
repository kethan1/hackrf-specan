#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

#include "cli/csv_writer.hpp"
#include "cli/options.hpp"
#include "specan/core/filter/spur_filter.hpp"
#include "specan/core/spectrum/spectrum_consumer.hpp"

namespace specan::cli {

// Prints a spectrum to the standard output until it has seen as many sweeps as were asked for.
class SweepPrinter final : public SpectrumConsumer {
  public:
    explicit SweepPrinter(const Options& options) : options_(options), writer_(stdout) {}

    void begin(std::shared_ptr<const SpectrumLayout> layout) override;
    void update(std::uint32_t first_bin, std::span<const float> power) override;
    void end_sweep(TimePoint time) override;

    // The time to print from now on. Without it, the current time is used.
    void set_time(std::chrono::system_clock::time_point time) noexcept {
        time_ = time;
    }
    [[nodiscard]] bool is_done() const noexcept {
        return options_.sweep_limit && sweeps_ >= *options_.sweep_limit;
    }

  private:
    const Options& options_;
    CsvWriter writer_;
    std::shared_ptr<const SpectrumLayout> layout_;
    std::optional<SpurFilter> spur_filter_;
    std::optional<std::chrono::system_clock::time_point> time_;
    std::atomic<std::uint64_t> sweeps_ = 0;
};

} // namespace specan::cli
