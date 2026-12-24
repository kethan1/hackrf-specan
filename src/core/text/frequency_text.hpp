#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace specan {

// Accepts "2.4G", "433.92 MHz", "10k" and plain numbers, which are taken as `default_unit_hz`.
[[nodiscard]] std::optional<double> parse_frequency(std::string_view text, double default_unit_hz);

// Uses the largest unit that keeps the value at 1 or above, without trailing zeros.
[[nodiscard]] std::string format_frequency(double frequency_hz, int decimals = 3);

} // namespace specan
