#include "display/trace_set.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace specan;
using Catch::Matchers::WithinRel;

namespace {

void sweep(TraceSet& traces, float level) {
    const std::vector<float> power(4, level);
    traces.update(0, power);
    traces.end_sweep();
}

} // namespace

TEST_CASE("each trace follows its own rule", "[traces]") {
    TraceSet traces;
    traces.select({true, true, true, true});
    traces.resize(4);
    for (const float level : {4.0F, 1.0F, 7.0F}) {
        sweep(traces, level);
    }

    CHECK(traces.power(TraceKind::live)[0] == 7.0F);
    CHECK_THAT(traces.power(TraceKind::average)[0], WithinRel(4.0F, 1e-5F));
    CHECK(traces.power(TraceKind::max_hold)[0] == 7.0F);
    CHECK(traces.power(TraceKind::min_hold)[0] == 1.0F);
}

TEST_CASE("a long average forgets exponentially", "[traces]") {
    TraceSet traces;
    traces.select({false, true, false, false});
    traces.set_average_length(2);
    traces.resize(4);
    for (const float level : {8.0F, 4.0F, 2.0F}) {
        sweep(traces, level);
    }
    CHECK_THAT(traces.power(TraceKind::average)[0], WithinRel(4.0F, 1e-5F));
}

TEST_CASE("a restart in the middle of a sweep leaves no trace of the old data", "[traces]") {
    TraceSet traces;
    traces.select({true, true, true, true});
    traces.resize(4);
    sweep(traces, 100.0F);

    const std::vector<float> half(2, 3.0F);
    traces.restart();
    traces.update(2, half);
    traces.end_sweep();
    sweep(traces, 3.0F);

    for (const TraceKind kind : {TraceKind::average, TraceKind::max_hold, TraceKind::min_hold}) {
        for (const float value : traces.power(kind)) {
            CHECK_THAT(value, WithinRel(3.0F, 1e-5F));
        }
    }
}

TEST_CASE("traces that are not selected take no memory", "[traces]") {
    TraceSet traces;
    traces.resize(1000);
    CHECK(traces.power(TraceKind::live).size() == 1000);
    CHECK(traces.power(TraceKind::max_hold).empty());

    traces.select({false, false, true, false});
    CHECK(traces.power(TraceKind::live).empty());
    CHECK(traces.power(TraceKind::max_hold).size() == 1000);
}
