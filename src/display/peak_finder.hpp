#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace specan {

struct PeakColumn {
    std::size_t column;
    float level_db;
};

// Finds up to `limit` peaks, strongest first. A peak counts if the level drops by at least
// `excursion_db` on both sides before it rises above the peak again.
[[nodiscard]] std::vector<PeakColumn> find_peaks(std::span<const float> levels_db,
                                                 std::size_t limit, float excursion_db);

} // namespace specan
