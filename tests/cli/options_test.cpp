#include "cli/options.hpp"

#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace specan;
using namespace specan::cli;

namespace {

Options parse(std::vector<const char*> arguments) {
    return parse_options(arguments);
}

} // namespace

TEST_CASE("options override the defaults", "[cli]") {
    const Options options =
        parse({"-f", "2400:2500", "--range", "88M:0.108G", "-w", "10k", "-l", "40", "-g", "20",
               "-a", "--window", "flat-top", "--fast", "-n", "3", "--simulate"});

    CHECK(options.sweep.ranges ==
          std::vector<FrequencyRange>{{2'400'000'000, 2'500'000'000}, {88'000'000, 108'000'000}});
    CHECK(options.sweep.bin_width_hz == 10e3);
    CHECK(options.sweep.window == WindowType::flat_top);
    CHECK(options.sweep.style == SweepStyle::fast);
    CHECK(options.gain == GainSettings{.lna_db = 40, .vga_db = 20, .amp = true});
    CHECK(options.sweep_limit == 3);
    CHECK(options.simulate);
}

TEST_CASE("without options the defaults apply", "[cli]") {
    CHECK(parse({}).sweep == SweepConfig{});
}

TEST_CASE("bands are looked up in the chosen region", "[cli]") {
    const auto us = parse({"--bands", "cellular"}).sweep.ranges;
    const auto europe = parse({"--bands", "cellular", "--region", "europe"}).sweep.ranges;
    CHECK(us.front().start_hz == 617'000'000);
    CHECK(europe.front().start_hz == 758'000'000);
    CHECK(parse({"-b", "cellular", "-b", "broadcast", "-f", "1:2"}).sweep.ranges.size() >
          us.size() + 1);
}

TEST_CASE("mistakes are reported", "[cli]") {
    CHECK_THROWS_AS(parse({"--nonsense"}), UsageError);
    CHECK_THROWS_AS(parse({"-f"}), UsageError);
    CHECK_THROWS_AS(parse({"-f", "2400"}), UsageError);
    CHECK_THROWS_AS(parse({"-l", "24dB"}), UsageError);
    CHECK_THROWS_AS(parse({"--window", "square"}), UsageError);
    CHECK_THROWS_AS(parse({"--bands", "x-ray"}), UsageError);
    CHECK_THROWS_AS(parse({"--record", "a", "--play", "b"}), UsageError);
}
