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

TEST_CASE("a stretch of spectrum is cut to what is visible of it", "[axis]") {
    const SpectrumAxis axis(test::coarse_plan({100, 900}), {.left = 0.25, .right = 1.0});

    const auto across_the_gap = axis.intervals(115e6, 905e6);
    REQUIRE(across_the_gap.size() == 2);
    CHECK_THAT(across_the_gap[0].left, WithinAbs((0.375 - 0.25) / 0.75, 0.01));
    CHECK_THAT(across_the_gap[0].right, WithinAbs((0.5 - 0.25) / 0.75, 0.01));
    CHECK_THAT(across_the_gap[1].right, WithinAbs((0.625 - 0.25) / 0.75, 0.01));

    CHECK(axis.intervals(100e6, 105e6).empty());
    CHECK(axis.intervals(200e6, 300e6).empty());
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

    for (const auto& tick : ticks) {
        CHECK_FALSE(tick.is_range_start);
    }

    REQUIRE(axis.band_limits().size() == 1);
    CHECK_THAT(axis.band_limits()[0], WithinAbs(0.5, 1e-9));
}

TEST_CASE("a range without a round frequency is marked at its start", "[axis]") {
    const SpectrumAxis axis(test::coarse_plan({111, 505, 911}), {});
    const auto ticks = axis.ticks(1);

    REQUIRE(ticks.size() == 3);
    CHECK_THAT(ticks[0].frequency_hz, WithinAbs(111e6, 1.0));
    CHECK(ticks[0].is_range_start);
    CHECK_THAT(ticks[2].frequency_hz, WithinAbs(911e6, 1.0));
    CHECK_THAT(ticks[2].position, WithinAbs(2.0 / 3.0, 0.01));
}
