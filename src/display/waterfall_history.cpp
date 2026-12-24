#include "display/waterfall_history.hpp"

#include <algorithm>

#include "core/dsp/kernels.hpp"

namespace specan {
namespace {

constexpr std::size_t MAX_HISTORY_BYTES = 64 << 20;

} // namespace

void WaterfallHistory::resize(std::size_t bin_count) {
    constexpr std::size_t MAX_CELLS = MAX_HISTORY_BYTES / HISTORY_ROWS;

    bins_per_cell_ = (bin_count + MAX_CELLS - 1) / MAX_CELLS;
    cells_ = (bin_count + bins_per_cell_ - 1) / bins_per_cell_;
    peaks_.assign(bin_count, 0.0F);
    peak_levels_.resize(bin_count);
    history_.assign(cells_ * HISTORY_ROWS, 0);

    row_start_ = {};
    image_.row_count = 0;
    ++image_.generation;
}

void WaterfallHistory::update(std::size_t first_bin, std::span<const float> power) {
    kernels::raise_to_max(power, std::span(peaks_).subspan(first_bin, power.size()));
}

void WaterfallHistory::end_sweep(Clock::time_point now) {
    if (now - row_start_ < interval_) {
        return;
    }
    // Keeps the pace on average, but does not try to make up for a pause.
    row_start_ = now - row_start_ < 2 * interval_ ? row_start_ + interval_ : now;

    add_row();
    std::ranges::fill(peaks_, 0.0F);
}

void WaterfallHistory::set_view(const ColumnReducer& view) {
    view_ = view;
    image_.columns = static_cast<std::uint32_t>(view.columns());
    image_.levels.assign(view.columns() * HISTORY_ROWS, 0);
    ++image_.generation;

    const std::uint64_t kept = std::min<std::uint64_t>(image_.row_count, HISTORY_ROWS);
    for (std::uint64_t row = image_.row_count - kept; row < image_.row_count; ++row) {
        draw_row(row);
    }
}

void WaterfallHistory::draw(WaterfallImage& image) const {
    const std::uint64_t missing = image_.row_count - image.row_count;
    if (image.generation != image_.generation || missing >= HISTORY_ROWS) {
        image = image_;
        return;
    }

    for (; image.row_count < image_.row_count; ++image.row_count) {
        const std::size_t offset = image.row_count % HISTORY_ROWS * image_.columns;
        std::copy_n(image_.levels.begin() + static_cast<std::ptrdiff_t>(offset), image_.columns,
                    image.levels.begin() + static_cast<std::ptrdiff_t>(offset));
    }
}

std::span<std::uint8_t> WaterfallHistory::stored_row(std::uint64_t row) noexcept {
    return std::span(history_).subspan(row % HISTORY_ROWS * cells_, cells_);
}

void WaterfallHistory::add_row() {
    const std::uint64_t row = image_.row_count++;
    const std::span<std::uint8_t> cells = stored_row(row);

    kernels::to_levels(peaks_, peak_levels_);
    if (bins_per_cell_ == 1) {
        std::ranges::copy(peak_levels_, cells.begin());
    } else {
        for (std::size_t cell = 0; cell < cells_; ++cell) {
            const std::size_t first = cell * bins_per_cell_;
            const std::size_t count = std::min(bins_per_cell_, peak_levels_.size() - first);
            cells[cell] = kernels::max_level(std::span(peak_levels_).subspan(first, count));
        }
    }
    draw_row(row);
}

void WaterfallHistory::draw_row(std::uint64_t row) {
    const std::span<const std::uint8_t> cells = stored_row(row);
    const std::span<std::uint8_t> pixels =
        std::span(image_.levels).subspan(row % HISTORY_ROWS * image_.columns, image_.columns);

    for (std::size_t column = 0; column < pixels.size(); ++column) {
        const BinRange bins = view_.bins(column);
        const std::size_t first = bins.first / bins_per_cell_;
        const std::size_t last = (bins.last - 1) / bins_per_cell_ + 1;
        pixels[column] = kernels::max_level(cells.subspan(first, last - first));
    }
}

} // namespace specan
