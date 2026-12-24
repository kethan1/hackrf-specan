#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "core/plan/sweep_config.hpp"
#include "device/gain_settings.hpp"

namespace specan::cli {

struct Options {
    SweepConfig sweep;
    GainSettings gain;
    std::optional<std::uint64_t> sweep_limit;
    std::optional<double> time_limit_seconds;
    bool print_spectrum = true;
    bool simulate = false;
    bool show_help = false;
};

class UsageError : public std::invalid_argument {
  public:
    using std::invalid_argument::invalid_argument;
};

[[nodiscard]] Options parse_options(std::span<const char* const> arguments);
[[nodiscard]] std::string_view usage();

} // namespace specan::cli
