#pragma once

#include <algorithm>
#include <vector>

#include "core/acquisition/spectrum_consumer.hpp"
#include "core/filter/spur_filter.hpp"

namespace specan::test {

class SpectrumRecorder : public SpectrumConsumer {
  public:
    void begin(std::shared_ptr<const SpectrumLayout> /*layout*/) override {}

    void update(std::uint32_t first_bin, std::span<const float> values) override {
        power.resize(std::max(power.size(), first_bin + values.size()));
        std::ranges::copy(values, power.begin() + first_bin);
    }

    void end_sweep(TimePoint /*time*/) override {
        ++sweeps;
    }

    [[nodiscard]] std::size_t strongest_bin() const {
        return static_cast<std::size_t>(std::ranges::max_element(power) - power.begin());
    }

    std::vector<float> power;
    int sweeps = 0;
};

// Records what is left after spur rejection.
class FilteredRecorder final : public SpectrumRecorder {
  public:
    explicit FilteredRecorder(const SpectrumLayout& layout) : filter_(layout) {}

    void update(std::uint32_t first_bin, std::span<const float> values) override {
        SpectrumRecorder::update(first_bin, filter_.apply(first_bin, values));
    }
    void end_sweep(TimePoint time) override {
        filter_.end_sweep();
        SpectrumRecorder::end_sweep(time);
    }

  private:
    SpurFilter filter_;
};

} // namespace specan::test
