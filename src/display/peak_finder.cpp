#include "display/peak_finder.hpp"

#include <algorithm>

namespace specan {

std::vector<PeakColumn> find_peaks(std::span<const float> levels_db, std::size_t limit,
                                   float excursion_db) {
    std::vector<PeakColumn> peaks;
    if (levels_db.empty()) {
        return peaks;
    }

    PeakColumn candidate{0, levels_db.front()};
    float valley = levels_db.front();
    bool climbing = false;

    for (std::size_t column = 0; column < levels_db.size(); ++column) {
        const float level = levels_db[column];
        if (climbing) {
            if (level > candidate.level_db) {
                candidate = {column, level};
            } else if (level <= candidate.level_db - excursion_db) {
                peaks.push_back(candidate);
                climbing = false;
                valley = level;
            }
        } else if (level < valley) {
            valley = level;
        } else if (level >= valley + excursion_db) {
            climbing = true;
            candidate = {column, level};
        }
    }

    std::ranges::sort(peaks, std::ranges::greater{}, &PeakColumn::level_db);
    peaks.resize(std::min(peaks.size(), limit));
    return peaks;
}

} // namespace specan
