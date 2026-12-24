#include "display/peak_finder.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace specan;

TEST_CASE("peaks are listed by strength", "[peaks]") {
    const std::vector<float> levels{-90, -70, -90, -40, -45, -90, -60, -90};
    const auto peaks = find_peaks(levels, 10, 6.0F);

    REQUIRE(peaks.size() == 3);
    CHECK(peaks[0].column == 3);
    CHECK(peaks[1].column == 6);
    CHECK(peaks[2].column == 1);
    CHECK(find_peaks(levels, 2, 6.0F).size() == 2);
}

TEST_CASE("ripple does not count as a peak", "[peaks]") {
    CHECK(find_peaks(std::vector<float>{-90, -87, -90, -86, -89}, 10, 6.0F).empty());
    CHECK(find_peaks(std::vector<float>{-90, -50, -53, -51, -90}, 10, 6.0F).size() == 1);
    CHECK(find_peaks({}, 10, 6.0F).empty());
}
