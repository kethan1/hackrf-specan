#include "core/dsp/welch.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "support/signals.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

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

TEST_CASE("the estimate continues where the last call stopped", "[welch]") {
    const auto samples = test::noise(6000, 20.0);

    WelchEstimator whole(400, WindowType::hann, Detector::average);
    whole.accumulate(samples);

    WelchEstimator split(400, WindowType::hann, Detector::average);
    const std::span<const IqSample> view(samples);
    const std::size_t next = split.accumulate(view.first(2500));
    split.accumulate(view.subspan(next));

    REQUIRE(split.segments() == whole.segments());
    // The bins around DC depend on the offset, which is measured separately for each call.
    for (std::size_t bin = 2; bin < 399; ++bin) {
        CHECK_THAT(split.power()[bin], WithinRel(whole.power()[bin], 1e-3F));
    }
}

TEST_CASE("a DC offset leaves no spike", "[welch]") {
    auto samples = test::noise(8187, 3.0);
    for (IqSample& sample : samples) {
        sample.i = static_cast<std::int8_t>(sample.i + 20);
        sample.q = static_cast<std::int8_t>(sample.q - 7);
    }

    const auto window = GENERATE(WindowType::rectangular, WindowType::hann,
                                 WindowType::blackman_harris, WindowType::flat_top);
    WelchEstimator welch(400, window, Detector::average);
    welch.accumulate(samples);
    for (const std::size_t bin : {0U, 1U, 2U, 4U, 396U, 399U}) {
        CHECK(power_db(welch, bin) < power_db(welch, 100) + 3.0);
    }
}
