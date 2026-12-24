#include "core/plan/sweep_plan.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "core/plan/radio_timing.hpp"
#include "support/firmware_hopper.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;

namespace {

constexpr std::uint64_t MHZ = 1'000'000;

SweepConfig sweep_of(std::vector<FrequencyRange> ranges, SweepStyle style = SweepStyle::clean) {
    SweepConfig config;
    config.ranges = std::move(ranges);
    config.style = style;
    config.prefer_realtime = false;
    return config;
}

double lo_frequency(const SweepPlan& plan, const Tuning& tuning) {
    return static_cast<double>(tuning.frequency_hz) +
           (plan.hops ? static_cast<double>(plan.hops->lo_offset_hz) : 0.0);
}

// The RF frequency an FFT bin of a tuning corresponds to.
double rf_frequency(const SweepPlan& plan, const Tuning& tuning, std::uint32_t fft_bin) {
    const double signed_bin =
        fft_bin < plan.fft_size / 2 ? double(fft_bin) : double(fft_bin) - plan.fft_size;
    return lo_frequency(plan, tuning) + signed_bin * plan.bin_width_hz;
}

void check_bins_are_tiled(const SweepPlan& plan) {
    std::vector<int> writes(plan.bin_count, 0);

    for (const Tuning& tuning : plan.tunings) {
        for (const BinSlice& slice : tuning.slices) {
            REQUIRE(slice.fft_bin + slice.count <= plan.fft_size);
            REQUIRE(slice.first_bin + slice.count <= plan.bin_count);
            for (const std::uint32_t n : {0U, slice.count - 1}) {
                CHECK_THAT(plan.frequency_at(slice.first_bin + n),
                           WithinAbs(rf_frequency(plan, tuning, slice.fft_bin + n), 1.0));
            }
            for (std::uint32_t n = 0; n < slice.count; ++n) {
                ++writes[slice.first_bin + n];
            }
        }
    }
    CHECK(std::ranges::all_of(writes, [](int count) { return count == 1; }));
}

} // namespace

TEST_CASE("every bin is written once, at its true frequency", "[plan]") {
    auto config =
        GENERATE(sweep_of({{2400 * MHZ, 2500 * MHZ}}),
                 sweep_of({{2400 * MHZ, 2500 * MHZ}}, SweepStyle::fast),
                 sweep_of({{88 * MHZ, 108 * MHZ}, {5725 * MHZ, 5875 * MHZ}}),
                 sweep_of({{88 * MHZ, 108 * MHZ}, {433 * MHZ, 434 * MHZ}}, SweepStyle::fast));
    config.bin_width_hz = GENERATE(2'500.0, 30'000.0, 50'000.0, 1'000'000.0);

    check_bins_are_tiled(make_sweep_plan(config));
}

TEST_CASE("tunings follow the order of the firmware", "[plan]") {
    const auto style = GENERATE(SweepStyle::clean, SweepStyle::fast);
    const SweepPlan plan = make_sweep_plan(sweep_of(
        {{2400 * MHZ, 2483 * MHZ}, {900 * MHZ, 930 * MHZ}, {100 * MHZ, 101 * MHZ}}, style));

    test::FirmwareHopper firmware(*plan.hops);
    for (int sweep = 0; sweep < 2; ++sweep) {
        for (const Tuning& tuning : plan.tunings) {
            CHECK(firmware.next() == tuning.frequency_hz);
        }
    }
}

TEST_CASE("a sweep shows what was asked for, to the next MHz", "[plan]") {
    const SweepPlan plan = make_sweep_plan(sweep_of({{2'401'500'000, 2'483'500'000}}));

    CHECK_THAT(plan.frequency_at(0), WithinAbs(2'401e6, 1.0));
    CHECK_THAT(plan.frequency_at(plan.bin_count), WithinAbs(2'484e6, 1.0));
    CHECK(plan.hops->ranges.front().start_mhz == 2401);
    CHECK(plan.hops->ranges.front().stop_mhz == 2501);
}

TEST_CASE("bands that share a step are swept together but shown apart", "[plan]") {
    const SweepPlan plan = make_sweep_plan(
        sweep_of({{2430 * MHZ, 2440 * MHZ}, {2400 * MHZ, 2425 * MHZ}, {100 * MHZ, 120 * MHZ}}));

    REQUIRE(plan.hops->ranges.size() == 2);
    CHECK(plan.hops->ranges[1].start_mhz == 2400);
    CHECK(plan.hops->ranges[1].stop_mhz == 2440);

    REQUIRE(plan.bands.size() == 3);
    CHECK(plan.bands[1].start_hz == 2'400e6);
    CHECK(plan.bands[2].start_hz == 2'430e6);
    check_bins_are_tiled(plan);
}

TEST_CASE("bands that overlap or touch are shown as one", "[plan]") {
    const SweepPlan plan = make_sweep_plan(
        sweep_of({{100 * MHZ, 130 * MHZ}, {120 * MHZ, 125 * MHZ}, {130 * MHZ, 140 * MHZ}}));

    REQUIRE(plan.bands.size() == 1);
    CHECK_THAT(plan.frequency_at(plan.bin_count), WithinAbs(140e6, 1.0));
}

TEST_CASE("any number of bands fits into the ranges of the firmware", "[plan]") {
    SweepConfig config = sweep_of({}, GENERATE(SweepStyle::clean, SweepStyle::fast));
    config.reject_spurs = GENERATE(false, true);
    for (std::uint64_t n = 0; n < 24; ++n) {
        const std::uint64_t start = 100 + 3 * n * n + 41 * n;
        config.ranges.push_back({start * MHZ, (start + 3 + n) * MHZ});
    }
    const SweepPlan plan = make_sweep_plan(config);

    CHECK(plan.hops->ranges.size() == radio::SWEEP_RANGE_LIMIT);
    CHECK(plan.bands.size() == 24);

    test::FirmwareHopper firmware(*plan.hops);
    std::vector<int> writes(plan.bin_count, 0);
    int sweeps = 0;
    for (const Tuning& tuning : plan.tunings) {
        CHECK(firmware.next() == tuning.frequency_hz);
        for (const BinSlice& slice : tuning.slices) {
            CHECK_THAT(plan.frequency_at(slice.first_bin),
                       WithinAbs(rf_frequency(plan, tuning, slice.fft_bin), 1.0));
            for (std::uint32_t bin = slice.first_bin; bin < slice.first_bin + slice.count; ++bin) {
                ++writes[bin];
            }
        }
        sweeps += tuning.completes_sweep ? 1 : 0;
    }
    CHECK(std::ranges::all_of(writes, [sweeps](int count) { return count == sweeps; }));
}

TEST_CASE("the tuner stays inside its limits", "[plan]") {
    const SweepPlan plan = make_sweep_plan(sweep_of({{7245 * MHZ, 7250 * MHZ}}));

    CHECK(plan.hops->ranges.front().start_mhz == 7230);
    CHECK(plan.hops->ranges.front().stop_mhz == 7250);
    CHECK_THAT(plan.frequency_at(0), WithinAbs(7'245e6, 1.0));
    check_bins_are_tiled(plan);
}

TEST_CASE("a narrow range is received in real time", "[plan]") {
    SweepConfig config = sweep_of({{100 * MHZ, 112 * MHZ}});
    config.prefer_realtime = true;

    SECTION("around the center frequency if it is wide") {
        const SweepPlan plan = make_sweep_plan(config);
        REQUIRE(plan.is_realtime());
        CHECK(plan.center_hz == 106 * MHZ);
        check_bins_are_tiled(plan);
    }
    SECTION("beside the center frequency if it fits") {
        config.ranges = {{100 * MHZ, 102 * MHZ}};
        const SweepPlan plan = make_sweep_plan(config);
        CHECK(plan.center_hz > 102 * MHZ);
        CHECK_THAT(plan.frequency_at(0), WithinAbs(100e6, plan.bin_width_hz));
        CHECK_THAT(plan.frequency_at(plan.bin_count - 1), WithinAbs(102e6, plan.bin_width_hz));
        check_bins_are_tiled(plan);
    }
    SECTION("but not next to a second range") {
        config.ranges.push_back({900 * MHZ, 902 * MHZ});
        CHECK_FALSE(make_sweep_plan(config).is_realtime());
    }
}

TEST_CASE("sweep times match the firmware's block timing", "[plan]") {
    CHECK_THAT(make_sweep_plan(sweep_of({{0, 6000 * MHZ}})).sweep_seconds(),
               WithinAbs(600 * 1.2288e-3, 1e-9));
    CHECK_THAT(make_sweep_plan(sweep_of({{0, 6000 * MHZ}}, SweepStyle::fast)).sweep_seconds(),
               WithinAbs(400 * 1.2288e-3, 1e-9));
}

TEST_CASE("bins never get wider than requested unless the block is too short", "[plan]") {
    SweepConfig config = sweep_of({{100 * MHZ, 110 * MHZ}});
    const auto bin_width = [&config](double wanted) {
        config.bin_width_hz = wanted;
        return make_sweep_plan(config).bin_width_hz;
    };

    for (const double wanted : {3'000.0, 7'777.0, 50'000.0, 123'456.0, 1'000'000.0}) {
        CHECK(bin_width(wanted) <= wanted);
    }
    CHECK(bin_width(50'000) == 50'000);
    CHECK(bin_width(100) == 2'500);

    config.prefer_realtime = true;
    CHECK(bin_width(100) == 500);
}

TEST_CASE("spur rejection covers every bin again from other tunings", "[plan]") {
    SweepConfig config =
        sweep_of({{4 * MHZ, 60 * MHZ}, {2400 * MHZ, 2483 * MHZ}, {7240 * MHZ, 7250 * MHZ}},
                 GENERATE(SweepStyle::clean, SweepStyle::fast));
    config.reject_spurs = true;
    config.bin_width_hz = GENERATE(2'500.0, 50'000.0, 1'250'000.0);
    const SweepPlan plan = make_sweep_plan(config);

    test::FirmwareHopper firmware(*plan.hops);
    std::vector<double> tuned(plan.bin_count, 0.0);
    int sweeps = 0;
    for (const Tuning& tuning : plan.tunings) {
        CHECK(firmware.next() == tuning.frequency_hz);
        for (const BinSlice& slice : tuning.slices) {
            REQUIRE(slice.fft_bin + slice.count <= plan.fft_size);
            REQUIRE(slice.first_bin + slice.count <= plan.bin_count);
            CHECK_THAT(plan.frequency_at(slice.first_bin),
                       WithinAbs(rf_frequency(plan, tuning, slice.fft_bin), 1.0));
            for (std::uint32_t bin = slice.first_bin; bin < slice.first_bin + slice.count; ++bin) {
                const double lo_hz = lo_frequency(plan, tuning);
                CHECK_FALSE(tuned[bin] == lo_hz);
                tuned[bin] = sweeps == 0 ? lo_hz : 0.0;
            }
        }
        if (tuning.completes_sweep && ++sweeps == 1) {
            CHECK(std::ranges::count(tuned, 0.0) == 0);
        }
    }
    CHECK(sweeps == 2);
    // The tuner cannot start below the first range or go beyond its limit.
    const auto covered_once =
        std::ranges::count_if(tuned, [](double lo_hz) { return lo_hz != 0.0; });
    CHECK(static_cast<double>(covered_once) * plan.bin_width_hz <= 20e6);
}

TEST_CASE("frequencies map back to their bins", "[plan]") {
    const SweepPlan plan =
        make_sweep_plan(sweep_of({{100 * MHZ, 120 * MHZ}, {900 * MHZ, 920 * MHZ}}));

    for (const std::uint32_t bin : {0U, 17U, plan.bands[1].first_bin, plan.bin_count - 1}) {
        CHECK(plan.bin_at(plan.frequency_at(bin)) == bin);
    }
    CHECK(plan.bin_at(0) == 0);
    CHECK(plan.bin_at(1e12) == plan.bin_count - 1);
    CHECK(plan.bin_at(130e6) == plan.bands[1].first_bin - 1);
}

TEST_CASE("plans know whether they cover the same spectrum", "[plan]") {
    SweepConfig config = sweep_of({{100 * MHZ, 120 * MHZ}, {900 * MHZ, 920 * MHZ}});
    const SweepPlan plan = make_sweep_plan(config);

    config.bin_width_hz = 2'500;
    CHECK(plan.covers_same_bands(make_sweep_plan(config)));
    config.ranges[1].stop_hz += 40 * MHZ;
    CHECK_FALSE(plan.covers_same_bands(make_sweep_plan(config)));
    config.ranges.pop_back();
    CHECK_FALSE(plan.covers_same_bands(make_sweep_plan(config)));
}

TEST_CASE("impossible requests are refused", "[plan]") {
    CHECK_THROWS_AS(make_sweep_plan(sweep_of({})), PlanError);
    CHECK_THROWS_AS(make_sweep_plan(sweep_of({{200 * MHZ, 100 * MHZ}})), PlanError);
    CHECK_THROWS_AS(make_sweep_plan(sweep_of({{100 * MHZ, 9000 * MHZ}})), PlanError);
}
