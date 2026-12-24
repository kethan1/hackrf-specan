#pragma once

#include <QString>

namespace specan::ui {

// With enough decimals to tell apart frequencies that are `resolution_hz` from each other.
[[nodiscard]] QString frequency_text(double frequency_hz, double resolution_hz);
[[nodiscard]] QString level_text(double level_db);
[[nodiscard]] QString duration_text(double seconds);

} // namespace specan::ui
