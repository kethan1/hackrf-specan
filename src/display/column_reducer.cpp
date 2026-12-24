#include "display/column_reducer.hpp"

#include <algorithm>
#include <cmath>

#include "core/dsp/kernels.hpp"

namespace specan {
namespace {

// Keeps rounding errors from adding the bin after the last one to a column.
constexpr double EDGE_TOLERANCE = 1e-6;

} // namespace

ColumnReducer::ColumnReducer(const SpectrumLayout& layout, const Viewport& viewport)
    : bin_count_(layout.bin_count), columns_(viewport.columns),
      origin_(viewport.left * layout.bin_count),
      bins_per_column_((viewport.right - viewport.left) * layout.bin_count / viewport.columns) {
    for (const Band& band : layout.bands) {
        band_starts_.push_back(band.first_bin);
    }
}

double ColumnReducer::edge(double column) const noexcept {
    return origin_ + bins_per_column_ * column;
}

BinRange ColumnReducer::bins(std::size_t column) const noexcept {
    const double last_bin = static_cast<double>(bin_count_ - 1);
    const auto first =
        static_cast<std::size_t>(std::clamp(edge(static_cast<double>(column)), 0.0, last_bin));
    const auto last = static_cast<std::size_t>(
        std::clamp(std::ceil(edge(static_cast<double>(column + 1)) - EDGE_TOLERANCE), 1.0,
                   static_cast<double>(bin_count_)));
    return {first, std::max(last, first + 1)};
}

BinRange ColumnReducer::columns_showing(BinRange bins) const noexcept {
    const auto to_column = [this](double bin) {
        const double column = (bin - origin_) / bins_per_column_;
        return static_cast<std::size_t>(std::clamp(column, 0.0, static_cast<double>(columns_)));
    };
    // Lines to a bin start at the center of the one before it.
    const auto first = static_cast<double>(bins.first) - 1.0;
    const auto last = static_cast<double>(bins.last) + 1.0;
    return {to_column(first), std::min(to_column(last) + 1, columns_)};
}

void ColumnReducer::reduce(std::span<const float> power, Extreme extreme, BinRange range,
                           std::span<float> columns) const {
    for (std::size_t column = range.first; column < range.last; ++column) {
        const auto position = static_cast<double>(column);
        const std::size_t first = first_center_after(edge(position));
        const std::size_t last = first_center_after(edge(position + 1.0));

        if (first < last) {
            const kernels::MinMax values = kernels::min_max(power.subspan(first, last - first));
            columns[column] = extreme == Extreme::maximum ? values.max : values.min;
        } else {
            columns[column] = interpolate(power, edge(position + 0.5));
        }
    }
}

std::size_t ColumnReducer::first_center_after(double position) const noexcept {
    return static_cast<std::size_t>(
        std::clamp(std::ceil(position - 0.5), 0.0, static_cast<double>(bin_count_)));
}

// The value at a position where bin n is centered on n + 0.5.
float ColumnReducer::interpolate(std::span<const float> power, double position) const noexcept {
    const double centered = std::clamp(position - 0.5, 0.0, static_cast<double>(power.size() - 1));
    const auto below = static_cast<std::size_t>(centered);
    const auto fraction = static_cast<float>(centered - static_cast<double>(below));
    if (below + 1 == power.size()) {
        return power[below];
    }
    // The spectrum between two bands is unknown, so there is nothing to interpolate.
    if (std::ranges::binary_search(band_starts_, below + 1)) {
        return fraction < 0.5F ? power[below] : power[below + 1];
    }
    return power[below] + fraction * (power[below + 1] - power[below]);
}

} // namespace specan
