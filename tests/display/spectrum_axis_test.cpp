#include "display/spectrum_axis.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "support/plans.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE("tick steps are round numbers", "[axis]") {
    CHECK_THAT(tick_step(100.0, 10), WithinRel(10.0));
    CHECK_THAT(tick_step(700e6, 10), WithinRel(100e6));
    CHECK_THAT(tick_step(130.0, 8), WithinRel(20.0));
    CHECK_THAT(tick_step(0.03, 10), WithinRel(0.005));
}

TEST_CASE("positions and frequencies are inverse", "[axis]") {
    const auto plan = test::coarse_plan({100, 900});
    const SpectrumAxis axis(plan, {.left = 0.25, .right = 0.75});

    for (const double frequency : {112e6, 119.75e6, 900e6, 907e6}) {
        CHECK_THAT(axis.frequency_at(axis.position_of(frequency)), WithinAbs(frequency, 1.0));
    }
}

TEST_CASE("each visible range has its own ticks", "[axis]") {
    const SpectrumAxis axis(test::coarse_plan({100, 900}), {});
    const auto ticks = axis.ticks(8);

    REQUIRE(ticks.size() == 8);
    CHECK_THAT(ticks[0].frequency_hz, WithinAbs(100e6, 1.0));
    CHECK_THAT(ticks[3].frequency_hz, WithinAbs(115e6, 1.0));
    CHECK_THAT(ticks[4].frequency_hz, WithinAbs(900e6, 1.0));
    for (const auto& tick : ticks) {
        CHECK_THAT(axis.position_of(tick.frequency_hz), WithinAbs(tick.position, 0.004));
    }

    REQUIRE(axis.band_limits().size() == 1);
    CHECK_THAT(axis.band_limits()[0], WithinAbs(0.5, 1e-9));
}
