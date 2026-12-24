#pragma once

#include <memory>
#include <vector>

#include "core/plan/spectrum_layout.hpp"
#include "display/viewport.hpp"

namespace specan {

// The smallest of 1, 2 and 5 times a power of ten that splits `span` into at most `parts`.
[[nodiscard]] double tick_step(double span, int parts);

// Converts between frequencies and positions in a viewport, where 0 is the left edge and 1 the
// right. The gaps between separate ranges take no space.
class SpectrumAxis {
  public:
    struct Tick {
        double position;
        double frequency_hz;
        // Whether it marks the start of a range that is too narrow for a round frequency.
        bool is_range_start = false;
    };
    struct Interval {
        double left;
        double right;
    };

    SpectrumAxis(std::shared_ptr<const SpectrumLayout> layout, const Viewport& viewport);

    [[nodiscard]] double frequency_at(double position) const noexcept;
    [[nodiscard]] double position_of(double frequency_hz) const noexcept;

    // Round frequencies, about `count` of them, and at least one for each visible range.
    [[nodiscard]] std::vector<Tick> ticks(int count) const;
    // The visible parts of a stretch of spectrum, one for each range that it reaches into.
    [[nodiscard]] std::vector<Interval> intervals(double start_hz, double stop_hz) const;
    // Where one range ends and the next one starts.
    [[nodiscard]] std::vector<double> band_limits() const;

  private:
    [[nodiscard]] double position_of_bin(double bin) const noexcept;

    std::shared_ptr<const SpectrumLayout> layout_;
    Viewport viewport_;
};

} // namespace specan
