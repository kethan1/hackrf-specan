#include "core/dsp/window.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace specan;
using Catch::Matchers::WithinAbs;

TEST_CASE("windows have their published noise bandwidth", "[window]") {
    CHECK_THAT(noise_bandwidth(make_window(WindowType::rectangular, 1000)), WithinAbs(1.0, 1e-9));
    CHECK_THAT(noise_bandwidth(make_window(WindowType::hann, 1000)), WithinAbs(1.5, 1e-9));
    CHECK_THAT(noise_bandwidth(make_window(WindowType::blackman_harris, 1000)),
               WithinAbs(2.004, 1e-3));
    CHECK_THAT(noise_bandwidth(make_window(WindowType::flat_top, 1000)), WithinAbs(3.770, 1e-3));
}
