#include "core/filter/spur_filter.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace specan;

namespace {

constexpr float FLOOR = 1e-7F;
constexpr float SIGNAL = 1e-4F;

// 101 to 121 MHz in 50 kHz bins. The clock harmonic at 120 MHz is in bin 380.
SpectrumLayout make_layout() {
    return {.bin_width_hz = 50e3,
            .bin_count = 400,
            .carrier_half_width = 2,
            .bands = {{.start_hz = 101e6, .first_bin = 0, .bin_count = 400}}};
}

std::vector<float> spectrum_with(std::size_t first, std::size_t count) {
    std::vector<float> power(400, FLOOR);
    std::fill_n(power.begin() + static_cast<std::ptrdiff_t>(first), count, SIGNAL);
    return power;
}

std::vector<float> sweep(SpurFilter& filter, const std::vector<float>& power) {
    const auto result = filter.apply(0, power);
    const std::vector<float> copy(result.begin(), result.end());
    filter.end_sweep();
    return copy;
}

} // namespace

TEST_CASE("a peak that moves with the tuner is removed", "[spurs]") {
    SpurFilter filter(make_layout());
    sweep(filter, spectrum_with(100, 3));
    for (int n = 0; n < 5; ++n) {
        CHECK(std::ranges::max(sweep(filter, spectrum_with(260, 3))) < 2 * FLOOR);
        CHECK(std::ranges::max(sweep(filter, spectrum_with(100, 3))) < 2 * FLOOR);
    }
}

TEST_CASE("a carrier that stays is kept, even if it is new", "[spurs]") {
    SpurFilter filter(make_layout());
    for (int n = 0; n < 6; ++n) {
        sweep(filter, spectrum_with(0, 0));
    }
    sweep(filter, spectrum_with(100, 1));
    for (int n = 0; n < 5; ++n) {
        CHECK(sweep(filter, spectrum_with(100, 1))[100] == SIGNAL);
    }
}

TEST_CASE("a burst that is wider than a carrier is kept", "[spurs]") {
    SpurFilter filter(make_layout());
    for (int n = 0; n < 6; ++n) {
        sweep(filter, spectrum_with(0, 0));
    }
    CHECK(std::ranges::count(sweep(filter, spectrum_with(100, 20)), SIGNAL) == 20);
}

TEST_CASE("clock harmonics are removed unless something wider covers them", "[spurs]") {
    SpurFilter filter(make_layout());
    CHECK(std::ranges::max(sweep(filter, spectrum_with(379, 3))) < 2 * FLOOR);
    CHECK(std::ranges::count(sweep(filter, spectrum_with(360, 40)), SIGNAL) == 40);
}

TEST_CASE("a harmonic next to the edge of an update is removed too", "[spurs]") {
    SpurFilter filter(make_layout());
    const auto power = spectrum_with(379, 3);

    const auto below = filter.apply(300, std::span(power).subspan(300, 80));
    CHECK(std::ranges::max(below) < 2 * FLOOR);
    const auto above = filter.apply(380, std::span(power).subspan(380, 20));
    CHECK(std::ranges::max(above) < 2 * FLOOR);
}
