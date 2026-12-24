#include "display/noise_floor.hpp"

#include <algorithm>
#include <cstddef>

namespace specan {
namespace {

constexpr float NO_DATA_DB = -190.0F;

} // namespace

float estimate_noise_floor(std::vector<float> levels_db) {
    std::erase_if(levels_db, [](float level) { return level <= NO_DATA_DB; });
    if (levels_db.empty()) {
        return NO_DATA_DB;
    }
    const auto quarter = levels_db.begin() + static_cast<std::ptrdiff_t>(levels_db.size() / 4);
    std::ranges::nth_element(levels_db, quarter);
    return *quarter;
}

} // namespace specan
