#pragma once

#include <vector>

namespace specan {

// The level that a quarter of the columns stay below. Signals can fill most of the screen before
// they are mistaken for noise. Columns without data are left out.
[[nodiscard]] float estimate_noise_floor(std::vector<float> levels_db);

} // namespace specan
