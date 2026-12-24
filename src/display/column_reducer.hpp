#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/plan/spectrum_layout.hpp"
#include "display/viewport.hpp"

namespace specan {

struct BinRange {
    std::size_t first;
    std::size_t last; // exclusive

    [[nodiscard]] std::size_t size() const noexcept {
        return last - first;
    }
};

enum class Extreme {
    maximum,
    minimum,
};

// Maps the pixel columns of a viewport onto the bins of a sweep.
class ColumnReducer {
  public:
    ColumnReducer() = default;
    ColumnReducer(const SpectrumLayout& layout, const Viewport& viewport);

    [[nodiscard]] std::size_t columns() const noexcept {
        return columns_;
    }
    // The bins that a column touches, never empty.
    [[nodiscard]] BinRange bins(std::size_t column) const noexcept;
    // The columns that show any of these bins.
    [[nodiscard]] BinRange columns_showing(BinRange bins) const noexcept;

    // Writes the extreme value of the bins in each column of `range`, so that nothing narrower than
    // a pixel gets lost. Columns between two bins are interpolated.
    void reduce(std::span<const float> power, Extreme extreme, BinRange range,
                std::span<float> columns) const;

  private:
    [[nodiscard]] double edge(double column) const noexcept;
    [[nodiscard]] std::size_t first_center_after(double position) const noexcept;
    [[nodiscard]] float interpolate(std::span<const float> power, double position) const noexcept;

    std::vector<std::size_t> band_starts_;
    std::size_t bin_count_ = 0;
    std::size_t columns_ = 0;
    double origin_ = 0.0;
    double bins_per_column_ = 0.0;
};

} // namespace specan
