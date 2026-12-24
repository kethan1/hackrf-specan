#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <span>

#include "core/plan/spectrum_layout.hpp"

namespace specan {

// Receives a spectrum piece by piece as it is measured or played back. All calls come from one
// thread.
class SpectrumConsumer {
  public:
    using TimePoint = std::chrono::steady_clock::time_point;

    virtual ~SpectrumConsumer() = default;

    // The layout is the same object as before if the stream was only interrupted.
    virtual void begin(std::shared_ptr<const SpectrumLayout> layout) = 0;

    // New values for consecutive bins, as linear power relative to full scale.
    virtual void update(std::uint32_t first_bin, std::span<const float> power) = 0;

    // Every bin has been updated since the last call, except for those lost on the way.
    virtual void end_sweep(TimePoint time) = 0;

    // A batch of updates is complete, or the user interface asked for a new result.
    virtual void flush(TimePoint /*time*/) {}
};

} // namespace specan
