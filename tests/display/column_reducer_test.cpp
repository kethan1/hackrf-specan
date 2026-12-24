#include "display/column_reducer.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <numeric>

#include "support/plans.hpp"

using namespace specan;

namespace {

struct Columns {
    std::vector<float> minimum;
    std::vector<float> maximum;
};

Columns reduce(const ColumnReducer& reducer, const std::vector<float>& power) {
    Columns columns{std::vector<float>(reducer.columns()), std::vector<float>(reducer.columns())};
    reducer.reduce(power, {0, reducer.columns()}, columns.minimum, columns.maximum);
    return columns;
}

} // namespace

TEST_CASE("a single strong bin survives any reduction", "[columns]") {
    const auto plan = test::coarse_plan();
    std::vector<float> power(plan->bin_count, 1.0F);
    power[37] = 100.0F;

    const std::uint32_t columns = GENERATE(7U, 40U, 80U, 333U);
    const ColumnReducer reducer(*plan, {.columns = columns});
    const Columns result = reduce(reducer, power);

    CHECK(*std::ranges::max_element(result.maximum) > (columns > plan->bin_count ? 90.0F : 99.0F));
    CHECK(*std::ranges::min_element(result.minimum) == 1.0F);
}

TEST_CASE("neighbouring columns always touch", "[columns]") {
    const auto plan = test::coarse_plan();
    std::vector<float> power(plan->bin_count);
    for (std::size_t n = 0; n < power.size(); ++n) {
        power[n] = static_cast<float>((n * 7919) % 101);
    }

    const Viewport viewport = GENERATE(Viewport{.columns = 30}, Viewport{.columns = 500},
                                       Viewport{.left = 0.31, .right = 0.37, .columns = 200});
    const Columns result = reduce(ColumnReducer(*plan, viewport), power);
    for (std::size_t n = 1; n < result.minimum.size(); ++n) {
        CHECK(result.minimum[n] <= result.maximum[n - 1]);
        CHECK(result.minimum[n - 1] <= result.maximum[n]);
    }
}

TEST_CASE("nothing is interpolated across a gap", "[columns]") {
    const auto plan = test::coarse_plan({100, 900});
    std::vector<float> power(plan->bin_count, 1.0F);
    std::fill(power.begin() + plan->bands[1].first_bin, power.end(), 9.0F);

    const Columns result =
        reduce(ColumnReducer(*plan, {.left = 0.49, .right = 0.51, .columns = 100}), power);
    const auto is_between = [](float value) { return value > 1.0F && value < 9.0F; };
    CHECK(std::ranges::none_of(result.minimum, is_between));
    CHECK(std::ranges::none_of(result.maximum, is_between));
}

TEST_CASE("a partial update changes the same columns as a full one", "[columns]") {
    const auto plan = test::coarse_plan();
    const Viewport viewport = GENERATE(Viewport{.columns = 30}, Viewport{.columns = 300},
                                       Viewport{.left = 0.2, .right = 0.6, .columns = 55});
    const ColumnReducer reducer(*plan, viewport);

    std::vector<float> power(plan->bin_count, 1.0F);
    Columns partial = reduce(reducer, power);
    std::fill(power.begin() + 20, power.begin() + 40, 5.0F);
    reducer.reduce(power, reducer.columns_showing({20, 40}), partial.minimum, partial.maximum);

    const Columns full = reduce(reducer, power);
    CHECK(partial.minimum == full.minimum);
    CHECK(partial.maximum == full.maximum);
}

TEST_CASE("columns cover every bin once when they coincide", "[columns]") {
    const auto plan = test::coarse_plan();
    const ColumnReducer reducer(*plan, {.columns = plan->bin_count / 4});
    for (std::size_t column = 0; column < reducer.columns(); ++column) {
        CHECK(reducer.bins(column).first == column * 4);
        CHECK(reducer.bins(column).size() == 4);
    }
}
