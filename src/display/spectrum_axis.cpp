#include "display/spectrum_axis.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace specan {

double tick_step(double span, int parts) {
    const double ideal = span / parts;
    const double magnitude = std::pow(10.0, std::floor(std::log10(ideal)));
    for (const double factor : {1.0, 2.0, 5.0}) {
        if (magnitude * factor >= ideal * 0.999) {
            return magnitude * factor;
        }
    }
    return magnitude * 10.0;
}

SpectrumAxis::SpectrumAxis(std::shared_ptr<const SweepPlan> plan, const Viewport& viewport)
    : plan_(std::move(plan)), viewport_(viewport) {}

double SpectrumAxis::frequency_at(double position) const noexcept {
    const double fraction = viewport_.left + position * (viewport_.right - viewport_.left);
    return plan_->frequency_at(fraction * plan_->bin_count - 0.5);
}

double SpectrumAxis::position_of(double frequency_hz) const noexcept {
    return position_of_bin(plan_->bin_at(frequency_hz) + 0.5);
}

std::vector<SpectrumAxis::Tick> SpectrumAxis::ticks(int count) const {
    const double visible_bins = (viewport_.right - viewport_.left) * plan_->bin_count;
    const double step = tick_step(visible_bins * plan_->bin_width_hz, count);

    std::vector<Tick> ticks;
    for (const Band& band : plan_->bands) {
        const double first_bin =
            std::max(viewport_.left * plan_->bin_count, double(band.first_bin));
        const double last_bin = std::min(viewport_.right * plan_->bin_count,
                                         static_cast<double>(band.first_bin) + band.bin_count);
        if (first_bin >= last_bin) {
            continue;
        }
        const double band_origin = band.start_hz - 0.5 * plan_->bin_width_hz;
        const auto to_frequency = [&](double bin) {
            return band_origin + (bin - band.first_bin) * plan_->bin_width_hz;
        };
        const double last = to_frequency(last_bin);
        for (double n = std::ceil(to_frequency(first_bin) / step); n * step <= last; ++n) {
            const double bin = band.first_bin + (n * step - band_origin) / plan_->bin_width_hz;
            ticks.push_back({position_of_bin(bin), n * step});
        }
    }
    return ticks;
}

std::vector<double> SpectrumAxis::band_limits() const {
    std::vector<double> limits;
    for (std::size_t n = 1; n < plan_->bands.size(); ++n) {
        const double position = position_of_bin(plan_->bands[n].first_bin);
        if (position > 0.0 && position < 1.0) {
            limits.push_back(position);
        }
    }
    return limits;
}

double SpectrumAxis::position_of_bin(double bin) const noexcept {
    return (bin / plan_->bin_count - viewport_.left) / (viewport_.right - viewport_.left);
}

} // namespace specan
