#include "core/filter/spur_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "core/dsp/kernels.hpp"

namespace specan {
namespace {

constexpr double CLOCK_HZ = 20e6;
// The noise in wider bins hides the harmonics.
constexpr double WIDEST_CLOCK_BIN_HZ = 250e3;
constexpr std::uint32_t GUARD_BINS = 4;

constexpr float SPUR_EXCESS = 4.0F;
// Just enough for a signal that is new to pass after it has been seen once.
constexpr float AVERAGE_WEIGHT = 1.0F / SPUR_EXCESS;

std::vector<std::uint32_t> find_clock_bins(const SpectrumLayout& layout) {
    std::vector<std::uint32_t> bins;
    if (layout.bin_width_hz > WIDEST_CLOCK_BIN_HZ) {
        return bins;
    }
    for (const Band& band : layout.bands) {
        const double stop_hz = band.start_hz + band.bin_count * layout.bin_width_hz;
        for (double n = std::ceil(band.start_hz / CLOCK_HZ); n * CLOCK_HZ < stop_hz; ++n) {
            bins.push_back(layout.bin_at(n * CLOCK_HZ));
        }
    }
    return bins;
}

} // namespace

SpurFilter::SpurFilter(const SpectrumLayout& layout)
    : carrier_half_width_(layout.carrier_half_width), clock_bins_(find_clock_bins(layout)) {
    averages_.fill(std::vector<float>(layout.bin_count, 0.0F));
}

std::span<const float> SpurFilter::apply(std::uint32_t first_bin, std::span<const float> power) {
    result_.assign(power.begin(), power.end());
    remove_moving_peaks(std::span(averages_[1 - placement_]).subspan(first_bin, power.size()));
    remove_clock_harmonics(first_bin);

    kernels::blend(power, AVERAGE_WEIGHT,
                   std::span(averages_[placement_]).subspan(first_bin, power.size()));
    return result_;
}

void SpurFilter::end_sweep() noexcept {
    placement_ = 1 - placement_;
}

void SpurFilter::remove_moving_peaks(std::span<const float> reference) noexcept {
    const std::size_t widest_spur = 2 * std::size_t{carrier_half_width_} + 1;
    const auto stands_out = [&](std::size_t bin) {
        return reference[bin] > 0.0F && result_[bin] > SPUR_EXCESS * reference[bin];
    };

    for (std::size_t bin = 0; bin < result_.size(); ++bin) {
        const std::size_t first = bin;
        while (bin < result_.size() && stands_out(bin)) {
            ++bin;
        }
        if (bin - first <= widest_spur) {
            std::copy(reference.begin() + static_cast<std::ptrdiff_t>(first),
                      reference.begin() + static_cast<std::ptrdiff_t>(bin),
                      result_.begin() + static_cast<std::ptrdiff_t>(first));
        }
    }
}

// Lowers the bins of a harmonic to the level around it. That leaves wider signals as they are.
void SpurFilter::remove_clock_harmonics(std::uint32_t first_bin) noexcept {
    const std::int64_t reach = carrier_half_width_;
    const auto size = static_cast<std::int64_t>(result_.size());
    const auto slice = [&](std::int64_t first, std::int64_t last) {
        first = std::clamp<std::int64_t>(first, 0, size);
        last = std::clamp<std::int64_t>(last, first, size);
        return std::span(result_).subspan(static_cast<std::size_t>(first),
                                          static_cast<std::size_t>(last - first));
    };

    const auto begin = std::ranges::lower_bound(
        clock_bins_, first_bin, {}, [&](std::uint32_t bin) { return bin + carrier_half_width_; });
    for (auto clock_bin = begin; clock_bin != clock_bins_.end(); ++clock_bin) {
        const std::int64_t center = std::int64_t{*clock_bin} - first_bin;
        if (center - reach >= size) {
            return;
        }
        const auto below = slice(center - reach - GUARD_BINS, center - reach);
        const auto above = slice(center + reach + 1, center + reach + 1 + GUARD_BINS);
        const std::size_t count = below.size() + above.size();
        if (count == 0) {
            continue;
        }
        const float sum = std::accumulate(below.begin(), below.end(), 0.0F) +
                          std::accumulate(above.begin(), above.end(), 0.0F);
        const float level = sum / static_cast<float>(count);
        for (float& value : slice(center - reach, center + reach + 1)) {
            value = std::min(value, level);
        }
    }
}

} // namespace specan
