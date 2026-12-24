#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>

#include "core/plan/sweep_config.hpp"
#include "device/gain_settings.hpp"
#include "specan/core/bandplan/band_plan.hpp"

namespace specan::cli {

struct Options {
    SweepConfig sweep;
    GainSettings gain;
    std::optional<std::uint64_t> sweep_limit;
    std::optional<double> time_limit_seconds;
    std::filesystem::path record_file;
    // Reads this recording instead of a radio.
    std::filesystem::path play_file;
    bool print_spectrum = true;
    bool list_bands = false;
    Region region = Region::united_states;
    bool simulate = false;
    bool show_help = false;
};

class UsageError : public std::invalid_argument {
  public:
    using std::invalid_argument::invalid_argument;
};

[[nodiscard]] Options parse_options(std::span<const char* const> arguments);
[[nodiscard]] const char* usage();

} // namespace specan::cli
