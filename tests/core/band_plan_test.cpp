#include "core/bandplan/band_plan.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "core/plan/radio_timing.hpp"
#include "core/plan/sweep_plan.hpp"

using namespace specan;

namespace {

BandSelection select(std::initializer_list<BandCategory> categories) {
    BandSelection selection{};
    for (const BandCategory category : categories) {
        selection[static_cast<std::size_t>(category)] = true;
    }
    return selection;
}

} // namespace

TEST_CASE("every category can be scanned in every region", "[bands]") {
    const auto region = GENERATE(Region::united_states, Region::europe);
    for (std::size_t n = 0; n < BAND_CATEGORIES; ++n) {
        const auto category = static_cast<BandCategory>(n);
        const auto bands = find_bands(region, select({category}));

        CHECK_FALSE(category_name(category).empty());
        REQUIRE_FALSE(bands.empty());
        CHECK(std::ranges::is_sorted(bands, {}, &ServiceBand::start_mhz));
        for (const ServiceBand& band : bands) {
            CHECK_FALSE(band.name.empty());
            CHECK(band.start_mhz < band.stop_mhz);
            CHECK(band.stop_mhz <= radio::MAX_FREQUENCY_MHZ);
        }

        SweepConfig config;
        config.ranges = to_ranges(bands);
        config.reject_spurs = true;
        CHECK_NOTHROW(make_sweep_plan(config));
    }
}

TEST_CASE("cellular bands of one direction do not overlap", "[bands]") {
    const auto region = GENERATE(Region::united_states, Region::europe);
    const auto category = GENERATE(BandCategory::cellular_downlink, BandCategory::cellular_uplink);

    const auto bands = find_bands(region, select({category}));
    CHECK(std::ranges::adjacent_find(bands, [](const ServiceBand& a, const ServiceBand& b) {
              return a.stop_mhz > b.start_mhz;
          }) == bands.end());
}

TEST_CASE("a cellular scan covers the cellular bands and nothing else", "[bands]") {
    SweepConfig config;
    config.ranges =
        to_ranges(find_bands(Region::united_states, select({BandCategory::cellular_downlink})));
    const SweepPlan plan = make_sweep_plan(config);

    double covered_hz = 0.0;
    for (const ServiceBand& band :
         find_bands(Region::united_states, select({BandCategory::cellular_downlink}))) {
        covered_hz += (band.stop_mhz - band.start_mhz) * 1e6;
    }
    CHECK(plan.bin_count * plan.bin_width_hz == covered_hz);
    CHECK(plan.sweep_seconds() < 0.25);
}

TEST_CASE("several categories are merged in order of frequency", "[bands]") {
    const auto bands =
        find_bands(Region::united_states,
                   select({BandCategory::cellular_downlink, BandCategory::cellular_uplink}));
    CHECK(std::ranges::is_sorted(bands, {}, &ServiceBand::start_mhz));
    CHECK(bands.front().contains(630e6));
    CHECK_FALSE(bands.front().contains(655e6));
}

TEST_CASE("bands that overlap are put into different rows", "[bands]") {
    const std::vector<ServiceBand> bands{{BandCategory::broadcast, "a", 100, 200},
                                         {BandCategory::broadcast, "b", 150, 250},
                                         {BandCategory::broadcast, "c", 200, 300},
                                         {BandCategory::broadcast, "d", 220, 230}};
    CHECK(assign_rows(bands) == std::vector<std::size_t>{0, 1, 0, 2});
}
