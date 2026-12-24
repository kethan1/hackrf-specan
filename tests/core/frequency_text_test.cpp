#include "core/text/frequency_text.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace specan;

TEST_CASE("frequencies are read with and without units", "[text]") {
    CHECK(parse_frequency("2400", 1e6) == 2.4e9);
    CHECK(parse_frequency("2.4G", 1e6) == 2.4e9);
    CHECK(parse_frequency(" 433.92 MHz ", 1.0) == 433.92e6);
    CHECK(parse_frequency("10k", 1.0) == 10e3);
    CHECK(parse_frequency("500hz", 1e6) == 500.0);
}

TEST_CASE("anything else is not a frequency", "[text]") {
    for (const char* text : {"", "MHz", "-5", "12 parsecs", "1.2.3", "nan", "inf", "5 mm"}) {
        CHECK_FALSE(parse_frequency(text, 1e6).has_value());
    }
}

TEST_CASE("frequencies are written in a fitting unit", "[text]") {
    CHECK(format_frequency(2.4375e9, 4) == "2.4375 GHz");
    CHECK(format_frequency(100e6) == "100 MHz");
    CHECK(format_frequency(2500) == "2.5 kHz");
    CHECK(format_frequency(0) == "0 Hz");
}
