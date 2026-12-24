#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/plan/sweep_plan.hpp"
#include "display/viewport.hpp"

namespace specan {

struct BinRange {
    std::size_t first;
    std::size_t last; // exclusive

    [[nodiscard]] std::size_t size() const noexcept {
        return last - first;
    }
};

// Maps the pixel columns of a viewport onto the bins of a sweep.
class ColumnReducer {
  public:
    ColumnReducer() = default;
    ColumnReducer(const SweepPlan& plan, const Viewport& viewport);

    [[nodiscard]] std::size_t columns() const noexcept {
        return columns_;
    }
    // The bins that a column touches, never empty.
    [[nodiscard]] BinRange bins(std::size_t column) const noexcept;
    // The columns that show any of these bins.
    [[nodiscard]] BinRange columns_showing(BinRange bins) const noexcept;

    // Finds the span of values that a line through all bins covers in each column of `range`.
    // Neighbouring columns share the value on their common edge, so the line has no gaps.
    void reduce(std::span<const float> power, BinRange range, std::span<float> minimum,
                std::span<float> maximum) const;

  private:
    [[nodiscard]] double edge(std::size_t column) const noexcept;
    [[nodiscard]] float interpolate(std::span<const float> power, double position) const noexcept;

    std::vector<std::size_t> band_starts_;
    std::size_t bin_count_ = 0;
    std::size_t columns_ = 0;
    double origin_ = 0.0;
    double bins_per_column_ = 0.0;
};

} // namespace specan
