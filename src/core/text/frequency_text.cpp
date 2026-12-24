#include "core/text/frequency_text.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>

namespace specan {
namespace {

struct Unit {
    char prefix;
    double scale;
};

constexpr std::array UNITS{Unit{'g', 1e9}, Unit{'m', 1e6}, Unit{'k', 1e3}};

std::string normalise(std::string_view text) {
    std::string result;
    for (const char character : text) {
        const auto byte = static_cast<unsigned char>(character);
        if (std::isspace(byte) == 0) {
            result.push_back(static_cast<char>(std::tolower(byte)));
        }
    }
    return result;
}

} // namespace

std::optional<double> parse_frequency(std::string_view text, double default_unit_hz) {
    const std::string input = normalise(text);

    double value = 0.0;
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), value);
    if (error != std::errc() || !std::isfinite(value) || value < 0) {
        return std::nullopt;
    }

    const std::string_view suffix(end, input.data() + input.size());
    if (suffix.empty()) {
        return value * default_unit_hz;
    }
    if (suffix == "hz") {
        return value;
    }
    for (const Unit& unit : UNITS) {
        if (suffix.front() == unit.prefix && (suffix.size() == 1 || suffix.substr(1) == "hz")) {
            return value * unit.scale;
        }
    }
    return std::nullopt;
}

std::string format_frequency(double frequency_hz, int decimals) {
    const auto* const unit = std::ranges::find_if(
        UNITS, [&](const Unit& candidate) { return std::abs(frequency_hz) >= candidate.scale; });
    const double scale = unit == UNITS.end() ? 1.0 : unit->scale;

    std::array<char, 64> digits{};
    const auto [end, error] =
        std::to_chars(digits.data(), digits.data() + digits.size(), frequency_hz / scale,
                      std::chars_format::fixed, decimals);
    std::string result(digits.data(), end);
    if (result.find('.') != std::string::npos) {
        result.erase(result.find_last_not_of('0') + 1);
        if (result.back() == '.') {
            result.pop_back();
        }
    }

    result += ' ';
    if (unit != UNITS.end()) {
        result += unit->prefix == 'k' ? 'k' : static_cast<char>(std::toupper(unit->prefix));
    }
    return result + "Hz";
}

} // namespace specan
