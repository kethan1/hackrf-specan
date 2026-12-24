#include "display/waterfall_history.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>

#include "support/plans.hpp"

using namespace specan;
using namespace std::chrono_literals;

namespace {

constexpr std::uint8_t FULL_SCALE = 255;
const WaterfallHistory::Clock::time_point START{1h};

std::uint8_t level_at(const WaterfallImage& image, std::uint64_t row, std::size_t column) {
    return image.levels[row % WaterfallHistory::HISTORY_ROWS * image.columns + column];
}

} // namespace

TEST_CASE("a row holds the strongest level of its interval", "[waterfall]") {
    const auto plan = test::coarse_plan();
    WaterfallHistory history;
    history.set_interval(100ms);
    history.resize(plan->bin_count);
    history.set_view(ColumnReducer(*plan, {.columns = plan->bin_count}));

    const std::vector<float> quiet(plan->bin_count, 1e-6F);
    history.update(0, quiet);
    history.end_sweep(START);

    history.update(10, std::vector<float>{1.0F});
    history.end_sweep(START + 10ms);
    history.update(0, quiet);
    history.end_sweep(START + 100ms);

    WaterfallImage image;
    history.draw(image);
    REQUIRE(image.row_count == 2);
    CHECK(level_at(image, 0, 10) == FULL_SCALE - 120);
    CHECK(level_at(image, 1, 10) == FULL_SCALE);
    CHECK(level_at(image, 1, 11) == FULL_SCALE - 120);
}

TEST_CASE("an image from earlier only receives the rows it lacks", "[waterfall]") {
    const auto plan = test::coarse_plan();
    WaterfallHistory history;
    history.set_interval(1ms);
    history.resize(plan->bin_count);
    history.set_view(ColumnReducer(*plan, {.columns = 40}));

    WaterfallImage kept_up;
    WaterfallImage fell_behind;
    for (int row = 0; row < 3000; ++row) {
        history.update(0, std::vector<float>(plan->bin_count, 1.0F / static_cast<float>(row + 1)));
        history.end_sweep(START + row * 1ms);
        history.draw(kept_up);
        if (row < 100) {
            history.draw(fell_behind);
        }
    }
    history.draw(fell_behind);

    CHECK(kept_up.row_count == 3000);
    CHECK(kept_up.levels == fell_behind.levels);
}

TEST_CASE("a new view redraws the history", "[waterfall]") {
    const auto plan = test::coarse_plan();
    WaterfallHistory history;
    history.resize(plan->bin_count);
    history.set_view(ColumnReducer(*plan, {.columns = 8}));
    history.update(60, std::vector<float>{1.0F});
    history.end_sweep(START);

    WaterfallImage image;
    history.draw(image);
    CHECK(level_at(image, 0, 6) == FULL_SCALE);

    history.set_view(ColumnReducer(*plan, {.left = 0.5, .right = 1.0, .columns = 40}));
    history.draw(image);
    CHECK(image.columns == 40);
    CHECK(level_at(image, 0, 20) == FULL_SCALE);
}

TEST_CASE("huge sweeps are stored at a reduced resolution without losing peaks", "[waterfall]") {
    SweepConfig config;
    config.ranges = {{0, 6'000'000'000}};
    config.bin_width_hz = 2'500;
    const SweepPlan plan = make_sweep_plan(config);

    WaterfallHistory history;
    history.resize(plan.bin_count);
    history.set_view(ColumnReducer(plan, {.columns = 1000}));
    history.update(1'234'567, std::vector<float>{1.0F});
    history.end_sweep(START);

    WaterfallImage image;
    history.draw(image);
    CHECK(level_at(image, 0, 1'234'567 / 2'400) == FULL_SCALE);
    CHECK(std::ranges::count(std::span(image.levels).first(1000), FULL_SCALE) == 1);
}
