#include "core/dsp/welch.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "support/signals.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;

namespace {

double power_db(const WelchEstimator& welch, std::size_t bin) {
    return test::decibels(static_cast<double>(welch.power()[bin]) * welch.scale());
}

} // namespace

TEST_CASE("a full-scale tone reads 0 dBFS in its own bin", "[welch]") {
    const auto window = GENERATE(WindowType::rectangular, WindowType::hann,
                                 WindowType::blackman_harris, WindowType::flat_top);
    const auto detector = GENERATE(Detector::average, Detector::peak);

    WelchEstimator welch(400, window, detector);
    welch.accumulate(test::tone(8000, 50.0 / 400.0, 127.0));

    CHECK_THAT(power_db(welch, 50), WithinAbs(0.0, 0.1));
    CHECK(std::ranges::max_element(welch.power()) == welch.power().begin() + 50);
}

TEST_CASE("the flat-top window keeps its level between bins", "[welch]") {
    WelchEstimator welch(400, WindowType::flat_top, Detector::average);
    welch.accumulate(test::tone(8000, 50.5 / 400.0, 127.0));

    CHECK_THAT(power_db(welch, 50), WithinAbs(0.0, 0.1));
}

TEST_CASE("negative frequencies land in the upper half", "[welch]") {
    WelchEstimator welch(400, WindowType::hann, Detector::average);
    welch.accumulate(test::tone(8000, -50.0 / 400.0, 127.0));

    CHECK(std::ranges::max_element(welch.power()) == welch.power().begin() + 350);
}

TEST_CASE("averaging a whole block tames the noise", "[welch]") {
    const auto deviation = [](std::size_t sample_count) {
        WelchEstimator welch(400, WindowType::hann, Detector::average);
        welch.accumulate(test::noise(sample_count, 20.0));

        double sum = 0.0;
        double sum_of_squares = 0.0;
        for (std::size_t bin = 0; bin < 400; ++bin) {
            sum += power_db(welch, bin);
            sum_of_squares += power_db(welch, bin) * power_db(welch, bin);
        }
        return std::sqrt(sum_of_squares / 400.0 - (sum / 400.0) * (sum / 400.0));
    };

    CHECK(deviation(400) > 4.5);
    CHECK(deviation(8187) < 1.2);
}

TEST_CASE("a split stream gives the same estimate as a whole one", "[welch]") {
    const auto samples = test::noise(6000, 20.0);

    WelchEstimator whole(400, WindowType::hann, Detector::average);
    whole.accumulate(samples);

    WelchEstimator split(400, WindowType::hann, Detector::average);
    const std::span<const IqSample> view(samples);
    const std::size_t next = split.accumulate(view.first(2500));
    split.accumulate(view.subspan(next));

    REQUIRE(split.segments() == whole.segments());
    CHECK(std::ranges::equal(split.power(), whole.power()));
}
