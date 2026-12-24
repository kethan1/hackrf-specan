#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "core/plan/sweep_plan.hpp"

namespace specan::test {

// A plan with 80 bins of 250 kHz for every 20 MHz.
inline std::shared_ptr<const SweepPlan> coarse_plan(std::vector<std::uint64_t> range_starts_mhz = {
                                                        100}) {
    SweepConfig config;
    config.bin_width_hz = 250e3;
    config.prefer_realtime = false;
    config.ranges.clear();
    for (const std::uint64_t start : range_starts_mhz) {
        config.ranges.push_back({start * 1'000'000, (start + 20) * 1'000'000});
    }
    return std::make_shared<const SweepPlan>(make_sweep_plan(config));
}

} // namespace specan::test
