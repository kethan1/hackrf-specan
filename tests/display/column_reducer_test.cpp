#include "display/column_reducer.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <numeric>

#include "support/plans.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;

namespace {

std::vector<float> reduce(const ColumnReducer& reducer, const std::vector<float>& power,
                          Extreme extreme = Extreme::maximum) {
    std::vector<float> columns(reducer.columns());
    reducer.reduce(power, extreme, {0, reducer.columns()}, columns);
    return columns;
}

} // namespace

TEST_CASE("a single outstanding bin survives any reduction", "[columns]") {
    const auto plan = test::coarse_plan();
    std::vector<float> power(plan->bin_count, 10.0F);
    power[37] = 100.0F;
    power[50] = 1.0F;

    const std::uint32_t columns = GENERATE(7U, 40U, 80U);
    const ColumnReducer reducer(*plan, {.columns = columns});
    CHECK(std::ranges::max(reduce(reducer, power)) == 100.0F);
    CHECK(std::ranges::min(reduce(reducer, power, Extreme::minimum)) == 1.0F);
}

TEST_CASE("columns between two bins are interpolated", "[columns]") {
    const auto plan = test::coarse_plan();
    std::vector<float> power(plan->bin_count);
    std::iota(power.begin(), power.end(), 0.0F);

    const auto columns = reduce(ColumnReducer(*plan, {.columns = plan->bin_count * 10}), power);
    CHECK(std::ranges::is_sorted(columns));
    CHECK_THAT(columns[100], WithinAbs(9.55, 0.06));
}

TEST_CASE("nothing is interpolated across a gap", "[columns]") {
    const auto plan = test::coarse_plan({100, 900});
    std::vector<float> power(plan->bin_count, 1.0F);
    std::fill(power.begin() + plan->bands[1].first_bin, power.end(), 9.0F);

    const auto columns =
        reduce(ColumnReducer(*plan, {.left = 0.49, .right = 0.51, .columns = 100}), power);
    CHECK(std::ranges::count(columns, 1.0F) == 50);
    CHECK(std::ranges::count(columns, 9.0F) == 50);
}

TEST_CASE("a partial update changes the same columns as a full one", "[columns]") {
    const auto plan = test::coarse_plan();
    const Viewport viewport = GENERATE(Viewport{.columns = 30}, Viewport{.columns = 300},
                                       Viewport{.left = 0.2, .right = 0.6, .columns = 55});
    const ColumnReducer reducer(*plan, viewport);

    std::vector<float> power(plan->bin_count, 1.0F);
    std::vector<float> partial = reduce(reducer, power);
    std::fill(power.begin() + 20, power.begin() + 40, 5.0F);
    reducer.reduce(power, Extreme::maximum, reducer.columns_showing({20, 40}), partial);

    CHECK(partial == reduce(reducer, power));
}

TEST_CASE("columns cover every bin once when they coincide", "[columns]") {
    const auto plan = test::coarse_plan();
    const ColumnReducer reducer(*plan, {.columns = plan->bin_count / 4});
    for (std::size_t column = 0; column < reducer.columns(); ++column) {
        CHECK(reducer.bins(column).first == column * 4);
        CHECK(reducer.bins(column).size() == 4);
    }
}
