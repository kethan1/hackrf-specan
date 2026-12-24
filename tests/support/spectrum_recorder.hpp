#pragma once

#include <algorithm>
#include <vector>

#include "core/acquisition/spectrum_consumer.hpp"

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

} // namespace specan::test
