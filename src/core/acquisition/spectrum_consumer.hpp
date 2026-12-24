#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include "core/plan/sweep_plan.hpp"

namespace specan {

// Receives a spectrum piece by piece as it is measured. All calls come from one thread.
class SpectrumConsumer {
  public:
    virtual ~SpectrumConsumer() = default;

    // The plan is the same as before if the stream was only interrupted.
    virtual void begin(std::shared_ptr<const SweepPlan> plan) = 0;

    // New values for consecutive bins, as linear power relative to full scale.
    virtual void update(std::uint32_t first_bin, std::span<const float> power) = 0;

    // Every bin has been updated since the last call, except for those lost on the way.
    virtual void end_sweep() = 0;

    // A batch of updates is complete, or the user interface asked for a new result.
    virtual void flush() {}
};

} // namespace specan
