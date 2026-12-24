#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "core/plan/sweep_plan.hpp"
#include "specan/core/bandplan/band_plan.hpp"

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
        SweepConfig config;
        config.ranges = to_ranges(find_bands(region, select({static_cast<BandCategory>(n)})));
        config.reject_spurs = true;
        CHECK_NOTHROW(make_sweep_plan(config));
    }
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
