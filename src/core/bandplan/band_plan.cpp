#include "core/bandplan/band_plan.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace specan {
namespace {

using enum BandCategory;

// Cellular bands follow the 3GPP tables, limited to those in use in each region. The others follow
// the FCC for the United States, and CEPT and the EU for Europe. Satellite signals are as wide as
// the main lobe of their 10.23 MHz code.
constexpr std::array EVERYWHERE{
    ServiceBand{wifi_and_ism, "CB and ISM", 26.957, 27.283},
    ServiceBand{wifi_and_ism, "ISM 40", 40.66, 40.70},
    ServiceBand{wifi_and_ism, "Wi-Fi 2.4", 2400, 2483.5},
    ServiceBand{aviation_and_marine, "VOR and ILS", 108, 117.975},
    ServiceBand{aviation_and_marine, "Airband", 117.975, 137},
    ServiceBand{aviation_and_marine, "Marine", 156, 162.05},
    ServiceBand{aviation_and_marine, "Military airband", 225, 400},
    ServiceBand{aviation_and_marine, "DME", 960, 1215},
    ServiceBand{aviation_and_marine, "ADS-B", 1089, 1091},
    ServiceBand{amateur_radio, "10 m", 28, 29.7},
    ServiceBand{amateur_radio, "23 cm", 1240, 1300},
    ServiceBand{satellite_navigation, "GPS L5", 1166.22, 1186.68},
    ServiceBand{satellite_navigation, "GPS L2", 1217.37, 1237.83},
    ServiceBand{satellite_navigation, "GPS L1", 1565.19, 1585.65},
};

constexpr std::array UNITED_STATES{
    ServiceBand{cellular_downlink, "Band 71", 617, 652},
    ServiceBand{cellular_downlink, "Band 29", 717, 728},
    ServiceBand{cellular_downlink, "Band 12/17", 729, 746},
    ServiceBand{cellular_downlink, "Band 13", 746, 756},
    ServiceBand{cellular_downlink, "Band 14", 758, 768},
    ServiceBand{cellular_downlink, "Band 5/26", 859, 894},
    ServiceBand{cellular_downlink, "Band 2/25", 1930, 1995},
    ServiceBand{cellular_downlink, "Band 4/66", 2110, 2200},
    ServiceBand{cellular_downlink, "Band 30", 2350, 2360},
    ServiceBand{cellular_downlink, "Band 41", 2496, 2690},
    ServiceBand{cellular_downlink, "n77 low", 3450, 3550},
    ServiceBand{cellular_downlink, "Band 48", 3550, 3700},
    ServiceBand{cellular_downlink, "n77", 3700, 3980},
    ServiceBand{cellular_uplink, "Band 71", 663, 698},
    ServiceBand{cellular_uplink, "Band 12/17", 699, 716},
    ServiceBand{cellular_uplink, "Band 13", 777, 787},
    ServiceBand{cellular_uplink, "Band 14", 788, 798},
    ServiceBand{cellular_uplink, "Band 5/26", 814, 849},
    ServiceBand{cellular_uplink, "Band 4/66", 1710, 1780},
    ServiceBand{cellular_uplink, "Band 2/25", 1850, 1915},
    ServiceBand{cellular_uplink, "Band 30", 2305, 2315},
    ServiceBand{wifi_and_ism, "Remotes 315", 314, 316},
    ServiceBand{wifi_and_ism, "Remotes 433", 433.05, 434.79},
    ServiceBand{wifi_and_ism, "ISM 915", 902, 928},
    ServiceBand{wifi_and_ism, "Wi-Fi 5", 5150, 5350},
    ServiceBand{wifi_and_ism, "Wi-Fi 5", 5470, 5895},
    ServiceBand{wifi_and_ism, "Wi-Fi 6", 5925, 7125},
    ServiceBand{broadcast, "TV", 54, 72},
    ServiceBand{broadcast, "TV", 76, 88},
    ServiceBand{broadcast, "FM", 88, 108},
    ServiceBand{broadcast, "Weather", 162.3875, 162.5625},
    ServiceBand{broadcast, "TV", 174, 216},
    ServiceBand{broadcast, "TV", 470, 608},
    ServiceBand{aviation_and_marine, "UAT", 977, 979},
    ServiceBand{two_way_radio, "FRS/GMRS", 462.54, 462.735},
    ServiceBand{two_way_radio, "FRS/GMRS", 467.54, 467.735},
    ServiceBand{two_way_radio, "Public safety", 769, 775},
    ServiceBand{two_way_radio, "Public safety", 799, 805},
    ServiceBand{two_way_radio, "Paging", 929, 930},
    ServiceBand{two_way_radio, "Paging", 931, 932},
    ServiceBand{two_way_radio, "DECT", 1920, 1930},
    ServiceBand{amateur_radio, "6 m", 50, 54},
    ServiceBand{amateur_radio, "2 m", 144, 148},
    ServiceBand{amateur_radio, "1.25 m", 222, 225},
    ServiceBand{amateur_radio, "70 cm", 420, 450},
    ServiceBand{amateur_radio, "33 cm", 902, 928},
    ServiceBand{amateur_radio, "13 cm", 2300, 2310},
    ServiceBand{amateur_radio, "13 cm", 2390, 2450},
    ServiceBand{amateur_radio, "9 cm", 3300, 3450},
    ServiceBand{amateur_radio, "5 cm", 5650, 5925},
};

constexpr std::array EUROPE{
    ServiceBand{cellular_downlink, "Band 28", 758, 788},
    ServiceBand{cellular_downlink, "Band 20", 791, 821},
    ServiceBand{cellular_downlink, "Band 8", 925, 960},
    ServiceBand{cellular_downlink, "Band 32", 1452, 1496},
    ServiceBand{cellular_downlink, "Band 3", 1805, 1880},
    ServiceBand{cellular_downlink, "Band 1", 2110, 2170},
    ServiceBand{cellular_downlink, "Band 40", 2300, 2400},
    ServiceBand{cellular_downlink, "Band 38", 2570, 2620},
    ServiceBand{cellular_downlink, "Band 7", 2620, 2690},
    ServiceBand{cellular_downlink, "n78", 3400, 3800},
    ServiceBand{cellular_uplink, "Band 28", 703, 733},
    ServiceBand{cellular_uplink, "Band 20", 832, 862},
    ServiceBand{cellular_uplink, "Band 8", 880, 915},
    ServiceBand{cellular_uplink, "Band 3", 1710, 1785},
    ServiceBand{cellular_uplink, "Band 1", 1920, 1980},
    ServiceBand{cellular_uplink, "Band 7", 2500, 2570},
    ServiceBand{wifi_and_ism, "ISM 433", 433.05, 434.79},
    ServiceBand{wifi_and_ism, "SRD 868", 863, 870},
    ServiceBand{wifi_and_ism, "Wi-Fi 5", 5150, 5350},
    ServiceBand{wifi_and_ism, "Wi-Fi 5", 5470, 5725},
    ServiceBand{wifi_and_ism, "ISM 5.8", 5725, 5875},
    ServiceBand{wifi_and_ism, "Wi-Fi 6", 5945, 6425},
    ServiceBand{broadcast, "FM", 87.5, 108},
    ServiceBand{broadcast, "DAB", 174, 240},
    ServiceBand{broadcast, "TV", 470, 694},
    ServiceBand{two_way_radio, "TETRA", 380, 400},
    ServiceBand{two_way_radio, "TETRA", 410, 430},
    ServiceBand{two_way_radio, "PMR446", 446, 446.2},
    ServiceBand{two_way_radio, "DECT", 1880, 1900},
    ServiceBand{amateur_radio, "6 m", 50, 52},
    ServiceBand{amateur_radio, "2 m", 144, 146},
    ServiceBand{amateur_radio, "70 cm", 430, 440},
    ServiceBand{amateur_radio, "13 cm", 2300, 2450},
    ServiceBand{amateur_radio, "5 cm", 5650, 5850},
};

std::span<const ServiceBand> regional_bands(Region region) {
    return region == Region::europe ? std::span<const ServiceBand>(EUROPE)
                                    : std::span<const ServiceBand>(UNITED_STATES);
}

} // namespace

std::string_view category_name(BandCategory category) {
    switch (category) {
    case cellular_downlink:
        return "Cellular downlink";
    case cellular_uplink:
        return "Cellular uplink";
    case wifi_and_ism:
        return "Wi-Fi and ISM";
    case broadcast:
        return "Broadcast";
    case aviation_and_marine:
        return "Aviation and marine";
    case two_way_radio:
        return "Two-way radio";
    case amateur_radio:
        return "Amateur radio";
    case satellite_navigation:
        return "Satellite navigation";
    }
    return {};
}

std::vector<ServiceBand> find_bands(Region region, const BandSelection& selection) {
    std::vector<ServiceBand> bands;
    for (const std::span<const ServiceBand> source :
         {std::span<const ServiceBand>(EVERYWHERE), regional_bands(region)}) {
        std::ranges::copy_if(source, std::back_inserter(bands), [&](const ServiceBand& band) {
            return selection[static_cast<std::size_t>(band.category)];
        });
    }
    std::ranges::stable_sort(bands, {}, &ServiceBand::start_mhz);
    return bands;
}

std::vector<FrequencyRange> to_ranges(std::span<const ServiceBand> bands) {
    std::vector<FrequencyRange> ranges;
    for (const ServiceBand& band : bands) {
        ranges.push_back({static_cast<std::uint64_t>(std::llround(band.start_mhz * 1e6)),
                          static_cast<std::uint64_t>(std::llround(band.stop_mhz * 1e6))});
    }
    return ranges;
}

std::vector<std::size_t> assign_rows(std::span<const ServiceBand> bands) {
    std::vector<std::size_t> rows;
    std::vector<double> row_ends;
    for (const ServiceBand& band : bands) {
        const auto free_row = std::ranges::find_if(
            row_ends, [&](double end_mhz) { return end_mhz <= band.start_mhz; });
        rows.push_back(static_cast<std::size_t>(free_row - row_ends.begin()));
        if (free_row == row_ends.end()) {
            row_ends.push_back(band.stop_mhz);
        } else {
            *free_row = band.stop_mhz;
        }
    }
    return rows;
}

} // namespace specan
