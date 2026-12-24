#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "core/plan/sweep_config.hpp"

namespace specan {

enum class Region {
    united_states,
    europe,
};

enum class BandCategory {
    // What the towers send, and the bands that towers and phones share.
    cellular_downlink,
    cellular_uplink,
    wifi_and_ism,
    broadcast,
    aviation_and_marine,
    two_way_radio,
    amateur_radio,
    satellite_navigation,
};
inline constexpr std::size_t BAND_CATEGORIES = 8;

using BandSelection = std::array<bool, BAND_CATEGORIES>;

struct ServiceBand {
    BandCategory category;
    std::string_view name;
    double start_mhz;
    double stop_mhz;

    [[nodiscard]] bool contains(double frequency_hz) const noexcept {
        return frequency_hz >= start_mhz * 1e6 && frequency_hz <= stop_mhz * 1e6;
    }
};

[[nodiscard]] std::string_view category_name(BandCategory category);

// The bands of the selected categories, sorted by frequency.
[[nodiscard]] std::vector<ServiceBand> find_bands(Region region, const BandSelection& selection);

[[nodiscard]] std::vector<FrequencyRange> to_ranges(std::span<const ServiceBand> bands);

// Gives each band of a sorted list the lowest row in which it does not overlap another one.
[[nodiscard]] std::vector<std::size_t> assign_rows(std::span<const ServiceBand> bands);

} // namespace specan
