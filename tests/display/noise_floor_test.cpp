#include "display/noise_floor.hpp"

#include <catch2/catch_test_macros.hpp>

using specan::estimate_noise_floor;

TEST_CASE("signals do not raise the noise floor", "[noise]") {
    std::vector<float> levels(1000, -70.0F);
    std::fill_n(levels.begin() + 100, 600, -20.0F);
    CHECK(estimate_noise_floor(levels) == -70.0F);
}

TEST_CASE("columns without data do not count", "[noise]") {
    std::vector<float> levels(1000, -200.0F);
    std::fill_n(levels.begin(), 10, -65.0F);
    CHECK(estimate_noise_floor(levels) == -65.0F);
    CHECK(estimate_noise_floor({}) < -150.0F);
}
