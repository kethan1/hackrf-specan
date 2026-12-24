#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "display/column_reducer.hpp"

namespace specan {

// Rows of levels in a ring. Row number n is stored at index n % HISTORY_ROWS.
struct WaterfallImage {
    std::uint32_t columns = 0;
    // The number of rows ever added. The newest one is row_count - 1.
    std::uint64_t row_count = 0;
    // Changes whenever rows that were there before have been redrawn.
    std::uint64_t generation = 0;
    std::vector<std::uint8_t> levels;
};

// Records the strongest level of each bin over regular intervals and draws it for a viewport.
class WaterfallHistory {
  public:
    using Clock = std::chrono::steady_clock;

    static constexpr std::size_t HISTORY_ROWS = 1024;

    void resize(std::size_t bin_count);
    void set_interval(Clock::duration interval) noexcept {
        interval_ = interval;
    }

    void update(std::size_t first_bin, std::span<const float> power);
    // Completes a row if the current one has lasted long enough.
    void end_sweep(Clock::time_point now);

    void set_view(const ColumnReducer& view);
    // Brings an image, possibly one from several rows ago, up to date.
    void draw(WaterfallImage& image) const;

  private:
    [[nodiscard]] std::span<std::uint8_t> stored_row(std::uint64_t row) noexcept;
    void add_row();
    void draw_row(std::uint64_t row);

    std::size_t bins_per_cell_ = 1;
    std::size_t cells_ = 0;
    std::vector<float> peaks_;
    std::vector<std::uint8_t> peak_levels_;
    std::vector<std::uint8_t> history_;

    Clock::duration interval_ = std::chrono::milliseconds(33);
    Clock::time_point row_start_;

    ColumnReducer view_;
    WaterfallImage image_;
};

} // namespace specan
