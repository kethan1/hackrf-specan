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

SpectrumAxis::SpectrumAxis(std::shared_ptr<const SpectrumLayout> layout, const Viewport& viewport)
    : layout_(std::move(layout)), viewport_(viewport) {}

double SpectrumAxis::frequency_at(double position) const noexcept {
    const double fraction = viewport_.left + position * (viewport_.right - viewport_.left);
    return layout_->frequency_at(fraction * layout_->bin_count - 0.5);
}

double SpectrumAxis::position_of(double frequency_hz) const noexcept {
    return position_of_bin(layout_->bin_at(frequency_hz) + 0.5);
}

std::vector<SpectrumAxis::Tick> SpectrumAxis::ticks(int count) const {
    const double visible_bins = (viewport_.right - viewport_.left) * layout_->bin_count;
    const double step = tick_step(visible_bins * layout_->bin_width_hz, count);

    std::vector<Tick> ticks;
    for (const Band& band : layout_->bands) {
        const double first_bin =
            std::max(viewport_.left * layout_->bin_count, double(band.first_bin));
        const double last_bin = std::min(viewport_.right * layout_->bin_count,
                                         static_cast<double>(band.first_bin) + band.bin_count);
        if (first_bin >= last_bin) {
            continue;
        }
        const double band_origin = band.start_hz - 0.5 * layout_->bin_width_hz;
        const auto to_frequency = [&](double bin) {
            return band_origin + (bin - band.first_bin) * layout_->bin_width_hz;
        };
        const std::size_t previous_ticks = ticks.size();
        const double first = std::ceil(to_frequency(first_bin) / step);
        const double last = to_frequency(last_bin);
        for (int n = 0; n <= count && (first + n) * step <= last; ++n) {
            const double frequency = (first + n) * step;
            const double bin = band.first_bin + (frequency - band_origin) / layout_->bin_width_hz;
            ticks.push_back({position_of_bin(bin), frequency});
        }
        if (ticks.size() == previous_ticks && first_bin == band.first_bin) {
            ticks.push_back({position_of_bin(first_bin), band.start_hz, true});
        }
    }
    return ticks;
}

std::vector<SpectrumAxis::Interval> SpectrumAxis::intervals(double start_hz, double stop_hz) const {
    std::vector<Interval> intervals;
    for (const Band& band : layout_->bands) {
        const auto to_bin = [&](double hz) {
            const double offset = (hz - band.start_hz) / layout_->bin_width_hz + 0.5;
            return band.first_bin + std::clamp(offset, 0.0, double(band.bin_count));
        };
        const Interval interval{.left = std::max(position_of_bin(to_bin(start_hz)), 0.0),
                                .right = std::min(position_of_bin(to_bin(stop_hz)), 1.0)};
        if (interval.left < interval.right) {
            intervals.push_back(interval);
        }
    }
    return intervals;
}

std::vector<double> SpectrumAxis::band_limits() const {
    std::vector<double> limits;
    for (std::size_t n = 1; n < layout_->bands.size(); ++n) {
        const double position = position_of_bin(layout_->bands[n].first_bin);
        if (position > 0.0 && position < 1.0) {
            limits.push_back(position);
        }
    }
    return limits;
}

double SpectrumAxis::position_of_bin(double bin) const noexcept {
    return (bin / layout_->bin_count - viewport_.left) / (viewport_.right - viewport_.left);
}

} // namespace specan
